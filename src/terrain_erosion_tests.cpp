#include "terrain_erosion.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

static void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

static void requireNear(double actual, double expected, double tolerance, const char* message)
{
    if (!std::isfinite(actual) || std::abs(actual - expected) > tolerance)
        throw std::runtime_error(message);
}

template <typename Function>
static void requireThrows(Function&& function, const char* message)
{
    try {
        function();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error(message);
}

class TemporaryPgm {
public:
    explicit TemporaryPgm(std::string_view bytes)
    {
        static uint32_t counter = 0;
        const auto stamp = std::chrono::high_resolution_clock::now().time_since_epoch().count();
        _path = std::filesystem::temp_directory_path()
            / ("hydraulic_erosion_pgm_" + std::to_string(stamp) + "_"
                + std::to_string(counter++) + ".pgm");
        std::ofstream output(_path, std::ios::binary);
        output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!output) throw std::runtime_error("could not create temporary PGM test file");
    }

    TemporaryPgm(const TemporaryPgm&) = delete;
    TemporaryPgm& operator=(const TemporaryPgm&) = delete;

    ~TemporaryPgm()
    {
        std::error_code ignored;
        std::filesystem::remove(_path, ignored);
    }

    const std::filesystem::path& path() const { return _path; }

private:
    std::filesystem::path _path;
};

static HeightField makeSlope(uint32_t width, uint32_t height)
{
    HeightField terrain(width, height);
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x)
            terrain.at(x, y) = 40.0f - 0.25f * static_cast<float>(x)
                - 0.10f * static_cast<float>(y);
    }
    return terrain;
}

static double accountedMass(const HeightField& terrain, const RealtimeErosionSimulator& simulator)
{
    return terrain.totalHeight() + simulator.carriedSediment() + simulator.totalOutflow();
}

static void requireFiniteState(const HeightField& terrain, const RealtimeErosionSimulator& simulator)
{
    for (const float height : terrain.values())
        require(std::isfinite(height) && height >= 0.0f,
            "terrain contains a non-finite or negative height");

    require(std::isfinite(simulator.totalEroded()) && simulator.totalEroded() >= 0.0,
        "total eroded is invalid");
    require(std::isfinite(simulator.totalDeposited()) && simulator.totalDeposited() >= 0.0,
        "total deposited is invalid");
    require(std::isfinite(simulator.totalOutflow()) && simulator.totalOutflow() >= 0.0,
        "total outflow is invalid");
    require(std::isfinite(simulator.carriedSediment()) && simulator.carriedSediment() >= 0.0,
        "carried sediment is invalid");

    for (const DropletState& drop : simulator.droplets()) {
        require(std::isfinite(drop.x) && std::isfinite(drop.y)
                && std::isfinite(drop.directionX) && std::isfinite(drop.directionY)
                && std::isfinite(drop.speed) && std::isfinite(drop.water)
                && std::isfinite(drop.sediment),
            "droplet contains a non-finite value");
        require(drop.x >= 0.0f && drop.y >= 0.0f
                && drop.x < static_cast<float>(terrain.width() - 1)
                && drop.y < static_cast<float>(terrain.height() - 1),
            "active droplet is outside the sampleable terrain region");
        require(drop.speed >= 0.0f && drop.water >= 0.0f && drop.sediment >= 0.0f,
            "droplet contains a negative physical quantity");
        require(drop.alive, "inactive droplet was retained");
    }
}

static void requireEquivalent(const HeightField& firstTerrain,
    const RealtimeErosionSimulator& firstSimulator,
    const HeightField& secondTerrain,
    const RealtimeErosionSimulator& secondSimulator,
    const char* message)
{
    if (firstTerrain.values() != secondTerrain.values()
        || firstSimulator.totalSpawned() != secondSimulator.totalSpawned()
        || firstSimulator.totalSteps() != secondSimulator.totalSteps()
        || firstSimulator.totalEroded() != secondSimulator.totalEroded()
        || firstSimulator.totalDeposited() != secondSimulator.totalDeposited()
        || firstSimulator.totalOutflow() != secondSimulator.totalOutflow()
        || firstSimulator.droplets().size() != secondSimulator.droplets().size())
        throw std::runtime_error(message);

    for (size_t i = 0; i < firstSimulator.droplets().size(); ++i) {
        const DropletState& first = firstSimulator.droplets()[i];
        const DropletState& second = secondSimulator.droplets()[i];
        if (first.x != second.x || first.y != second.y
            || first.directionX != second.directionX || first.directionY != second.directionY
            || first.speed != second.speed || first.water != second.water
            || first.sediment != second.sediment || first.age != second.age
            || first.alive != second.alive)
            throw std::runtime_error(message);
    }
}

static void testSamplingAndProceduralTerrain()
{
    HeightField plane(8, 8);
    for (uint32_t y = 0; y < plane.height(); ++y)
        for (uint32_t x = 0; x < plane.width(); ++x)
            plane.at(x, y) = 2.0f * static_cast<float>(x) + 3.0f * static_cast<float>(y);
    const TerrainSample sample = plane.sample(2.25f, 4.5f);
    requireNear(sample.height, 18.0, 1e-5, "bilinear height sampling failed");
    requireNear(sample.gradientX, 2.0, 1e-5, "gradient X sampling failed");
    requireNear(sample.gradientY, 3.0, 1e-5, "gradient Y sampling failed");

    HeightField first = HeightField::procedural(64, 64, 42);
    HeightField second = HeightField::procedural(64, 64, 42);
    require(first.values() == second.values(),
        "fixed-seed terrain generation is not deterministic");
    const float edgeAverage = (first.at(0, 0) + first.at(63, 0)
        + first.at(0, 63) + first.at(63, 63)) * 0.25f;
    require(first.at(32, 32) > edgeAverage + 8.0f,
        "procedural terrain does not contain a clear central mountain peak");
}

static void testPgmLoading()
{
    const TemporaryPgm ascii("P2\n# comments are valid between header tokens\n2 2\n15\n0 5\n10 15\n");
    const HeightField p2 = HeightField::loadPgm(ascii.path(), 30.0f);
    require(p2.width() == 2 && p2.height() == 2, "P2 dimensions were parsed incorrectly");
    requireNear(p2.at(0, 0), 0.0, 1e-6, "P2 sample 0 was decoded incorrectly");
    requireNear(p2.at(1, 0), 10.0, 1e-6, "P2 sample 1 was decoded incorrectly");
    requireNear(p2.at(0, 1), 20.0, 1e-6, "P2 sample 2 was decoded incorrectly");
    requireNear(p2.at(1, 1), 30.0, 1e-6, "P2 sample 3 was decoded incorrectly");

    const TemporaryPgm ascii16("P2\n2 2\n1023\n0 1 256 1023\n");
    const HeightField p2SixteenBit = HeightField::loadPgm(ascii16.path(), 1023.0f);
    requireNear(p2SixteenBit.at(1, 0), 1.0, 1e-5,
        "high-range P2 sample 1 was decoded incorrectly");
    requireNear(p2SixteenBit.at(0, 1), 256.0, 1e-5,
        "high-range P2 sample 2 was decoded incorrectly");
    requireNear(p2SixteenBit.at(1, 1), 1023.0, 1e-5,
        "high-range P2 sample 3 was decoded incorrectly");

    std::string binary8 = "P5\r\n2 2\r\n255\r\n";
    // The first sample is itself a whitespace byte. A binary parser must not
    // consume it while handling the CRLF after the PGM header.
    for (const unsigned int sample : {10u, 0u, 128u, 255u})
        binary8.push_back(static_cast<char>(sample));
    const TemporaryPgm raw8(binary8);
    const HeightField p5EightBit = HeightField::loadPgm(raw8.path(), 255.0f);
    requireNear(p5EightBit.at(0, 0), 10.0, 1e-6, "8-bit P5 sample 0 was decoded incorrectly");
    requireNear(p5EightBit.at(1, 0), 0.0, 1e-6, "8-bit P5 sample 1 was decoded incorrectly");
    requireNear(p5EightBit.at(0, 1), 128.0, 1e-6, "8-bit P5 sample 2 was decoded incorrectly");
    requireNear(p5EightBit.at(1, 1), 255.0, 1e-6, "8-bit P5 sample 3 was decoded incorrectly");

    std::string binary16 = "P5\n2 2\n1023\n";
    for (const unsigned int sample : {0u, 1u, 256u, 1023u}) {
        binary16.push_back(static_cast<char>((sample >> 8u) & 0xffu));
        binary16.push_back(static_cast<char>(sample & 0xffu));
    }
    const TemporaryPgm raw16(binary16);
    const HeightField p5SixteenBit = HeightField::loadPgm(raw16.path(), 1023.0f);
    requireNear(p5SixteenBit.at(0, 0), 0.0, 1e-5, "16-bit P5 sample 0 was decoded incorrectly");
    requireNear(p5SixteenBit.at(1, 0), 1.0, 1e-5, "16-bit P5 sample 1 was decoded incorrectly");
    requireNear(p5SixteenBit.at(0, 1), 256.0, 1e-5, "16-bit P5 sample 2 was decoded incorrectly");
    requireNear(p5SixteenBit.at(1, 1), 1023.0, 1e-5, "16-bit P5 sample 3 was decoded incorrectly");

    const TemporaryPgm truncatedP2("P2\n2 2\n255\n0 1 2\n");
    requireThrows([&] { HeightField::loadPgm(truncatedP2.path()); },
        "truncated P2 data was accepted");

    std::string truncatedBytes = "P5\r\n2 2\r\n255\r\n";
    truncatedBytes.append("\0\1\2", 3);
    const TemporaryPgm truncatedP5(truncatedBytes);
    requireThrows([&] { HeightField::loadPgm(truncatedP5.path()); },
        "truncated P5 data was accepted");

    const TemporaryPgm invalidSample("P2\n2 2\n15\n0 5 10 16\n");
    requireThrows([&] { HeightField::loadPgm(invalidSample.path()); },
        "out-of-range PGM sample was accepted");
    const TemporaryPgm invalidHeader("P2\n999999999999999999999 2\n15\n0 0 0 0\n");
    requireThrows([&] { HeightField::loadPgm(invalidHeader.path()); },
        "overflowing PGM dimension was accepted");
    requireThrows([&] {
        HeightField::loadPgm(ascii.path(), std::numeric_limits<float>::infinity());
    }, "non-finite height scale was accepted");
    requireThrows([&] { HeightField::loadPgm(ascii.path(), -1.0f); },
        "negative height scale was accepted");
}

static void testParameterValidation()
{
    ErosionParameters outsideBounds;
    outsideBounds.capacityFactor = -4.0f;
    outsideBounds.erosionRate = 2.0f;
    outsideBounds.depositionRate = -1.0f;
    outsideBounds.evaporationRate = 4.0f;
    outsideBounds.erosionRadius = 0.0f;
    RealtimeErosionSimulator bounded(outsideBounds, 8, -20.0f, 9);
    const ErosionParameters& normalized = bounded.erosionParameters();
    require(normalized.capacityFactor == 0.0f && normalized.erosionRate == 1.0f
            && normalized.depositionRate == 0.0f && normalized.evaporationRate == 0.99f
            && normalized.erosionRadius == 0.1f,
        "constructor and setter parameter normalization are inconsistent");
    require(bounded.spawnRate() == 0.0f, "constructor did not normalize spawn rate");

    bounded.setSpawnRate(20000.0f);
    require(bounded.spawnRate() == 10000.0f, "spawn rate upper bound was not enforced");
    bounded.setMaxDroplets(0);
    require(bounded.maxDroplets() == 1, "droplet lower bound was not enforced");
    bounded.setMaxDroplets(100);
    require(bounded.maxDroplets() == 8, "droplet capacity upper bound was not enforced");

    ErosionParameters invalid;
    invalid.capacityFactor = std::numeric_limits<float>::quiet_NaN();
    requireThrows([&] { RealtimeErosionSimulator simulator(invalid, 8, 1.0f, 1); },
        "NaN erosion parameter was accepted by the constructor");
    requireThrows([&] {
        RealtimeErosionSimulator simulator(ErosionParameters {}, 8,
            std::numeric_limits<float>::quiet_NaN(), 1);
    }, "NaN spawn rate was accepted by the constructor");
    requireThrows([&] { bounded.setSpawnRate(std::numeric_limits<float>::infinity()); },
        "infinite spawn rate was accepted");
    requireThrows([&] {
        ErosionParameters parameters;
        parameters.evaporationRate = std::numeric_limits<float>::infinity();
        bounded.setErosionParameters(parameters);
    }, "infinite erosion parameter was accepted");
    requireThrows([&] { RealtimeErosionSimulator simulator(ErosionParameters {}, 0, 1.0f, 1); },
        "zero droplet capacity was accepted");
    requireThrows([&] {
        HeightField invalidHeight(2, 2, std::numeric_limits<float>::quiet_NaN());
    }, "NaN initial terrain height was accepted");

    HeightField terrain(2, 2, 1.0f);
    requireThrows([&] { bounded.update(terrain, std::numeric_limits<float>::quiet_NaN()); },
        "NaN delta time was accepted");
    requireThrows([&] { bounded.update(terrain, std::numeric_limits<float>::infinity()); },
        "infinite delta time was accepted");
}

static void testFixedTickChunkingAndReset()
{
    ErosionParameters parameters;
    parameters.evaporationRate = 0.02f;
    HeightField oneChunkTerrain = makeSlope(40, 40);
    HeightField manyChunksTerrain = oneChunkTerrain;
    RealtimeErosionSimulator oneChunk(parameters, 128, 45.0f, 1234);
    RealtimeErosionSimulator manyChunks(parameters, 128, 45.0f, 1234);

    oneChunk.update(oneChunkTerrain, 1.0f);
    for (int frame = 0; frame < 100; ++frame) manyChunks.update(manyChunksTerrain, 0.01f);
    requireEquivalent(oneChunkTerrain, oneChunk, manyChunksTerrain, manyChunks,
        "fixed-tick result depends on frame partitioning");

    const HeightField initialTerrain = makeSlope(40, 40);
    HeightField resetTerrain = initialTerrain;
    RealtimeErosionSimulator resettable(parameters, 128, 45.0f, 5678);
    for (const float delta : {0.37f, 0.41f, 0.22f}) resettable.update(resetTerrain, delta);
    const HeightField expectedTerrain = resetTerrain;
    const RealtimeErosionSimulator expectedSimulator = resettable;

    resettable.reset();
    resetTerrain = initialTerrain;
    for (const float delta : {0.37f, 0.41f, 0.22f}) resettable.update(resetTerrain, delta);
    requireEquivalent(resetTerrain, resettable, expectedTerrain, expectedSimulator,
        "reset did not restore the original random sequence and simulation state");
}

static void testDynamicCapMassConservation()
{
    HeightField terrain = makeSlope(64, 64);
    const double initialMass = terrain.totalHeight();
    ErosionParameters parameters;
    parameters.evaporationRate = 0.01f;
    RealtimeErosionSimulator simulator(parameters, 64, 120.0f, 77);
    simulator.update(terrain, 0.5f);
    require(simulator.droplets().size() > 4,
        "dynamic cap test did not create enough active droplets");

    simulator.setSpawnRate(0.0f);
    const size_t activeBeforeCap = simulator.droplets().size();
    const double massBeforeCap = accountedMass(terrain, simulator);
    simulator.setMaxDroplets(1);
    require(simulator.droplets().size() == activeBeforeCap,
        "lowering the cap discarded active droplets");
    requireNear(accountedMass(terrain, simulator), massBeforeCap, 1e-8,
        "lowering the cap discarded carried sediment");

    for (int tick = 0; tick < 600; ++tick) simulator.update(terrain, 1.0f / 60.0f);
    require(simulator.droplets().empty(), "existing droplets did not drain after lowering the cap");
    requireNear(accountedMass(terrain, simulator), initialMass, 0.05,
        "mass was not conserved after lowering the active droplet cap");
    requireFiniteState(terrain, simulator);
}

static void testMinimumTerrainAndOutflow()
{
    HeightField minimumTerrain(2, 2);
    minimumTerrain.at(0, 0) = 4.0f;
    minimumTerrain.at(1, 0) = 3.0f;
    minimumTerrain.at(0, 1) = 3.0f;
    minimumTerrain.at(1, 1) = 2.0f;
    RealtimeErosionSimulator minimumSimulator(ErosionParameters {}, 4, 60.0f, 5);
    minimumSimulator.update(minimumTerrain, 1.0f);
    require(minimumSimulator.totalSpawned() > 0,
        "minimum-size terrain did not safely spawn droplets");
    requireFiniteState(minimumTerrain, minimumSimulator);

    HeightField outflowTerrain(8, 8);
    for (uint32_t y = 0; y < outflowTerrain.height(); ++y)
        for (uint32_t x = 0; x < outflowTerrain.width(); ++x)
            outflowTerrain.at(x, y) = 10.0f - 0.5f * static_cast<float>(x);
    const double initialMass = outflowTerrain.totalHeight();
    ErosionParameters outflowParameters;
    outflowParameters.erosionRate = 1.0f;
    outflowParameters.depositionRate = 0.0f;
    outflowParameters.evaporationRate = 0.0f;
    RealtimeErosionSimulator outflow(outflowParameters, 1, 60.0f, 19);
    outflow.update(outflowTerrain, 2.0f);
    require(outflow.totalOutflow() > 0.0,
        "sediment leaving the terrain was not tracked as outflow");
    requireNear(accountedMass(outflowTerrain, outflow), initialMass, 0.01,
        "outflow was not included in mass conservation");
    requireFiniteState(outflowTerrain, outflow);
}

static void testRealtimeRegression()
{
    HeightField realtimeTerrain = makeSlope(32, 32);
    ErosionParameters parameters;
    parameters.evaporationRate = 0.03f;
    RealtimeErosionSimulator realtime(parameters, 32, 30.0f, 77);
    const std::vector<float> beforeRealtime = realtimeTerrain.values();
    const double initialMass = realtimeTerrain.totalHeight();
    realtime.update(realtimeTerrain, 0.1f);
    require(!realtime.droplets().empty(), "realtime simulator did not spawn droplets");
    require(realtime.totalSteps() > 0, "realtime simulator did not advance physics");
    realtime.setSpawnRate(0.0f);
    for (int frame = 0; frame < 300; ++frame)
        realtime.update(realtimeTerrain, 1.0f / 60.0f);
    require(realtimeTerrain.values() != beforeRealtime,
        "visible realtime droplets did not modify terrain");
    require(realtime.totalEroded() > 0.0, "realtime erosion amount was not recorded");
    require(realtime.totalDeposited() > 0.0, "remaining sediment was not deposited");
    require(realtime.droplets().empty(), "evaporated droplets remained active too long");
    requireNear(accountedMass(realtimeTerrain, realtime), initialMass, 0.05,
        "realtime terrain/sediment mass is not conserved");
    requireFiniteState(realtimeTerrain, realtime);

    HeightField flatTerrain(16, 16, 2.0f);
    const std::vector<float> flatBefore = flatTerrain.values();
    RealtimeErosionSimulator flatDrops(parameters, 1, 20.0f, 5);
    flatDrops.update(flatTerrain, 0.1f);
    require(flatDrops.droplets().empty(), "a droplet remained active on flat ground");
    require(flatTerrain.values() == flatBefore, "a stopped droplet modified flat ground");

    std::cout << "steps=" << realtime.totalSteps()
              << " eroded=" << realtime.totalEroded()
              << " deposited=" << realtime.totalDeposited()
              << " massError=" << accountedMass(realtimeTerrain, realtime) - initialMass << '\n';
}

int main()
{
    try {
        testSamplingAndProceduralTerrain();
        testPgmLoading();
        testParameterValidation();
        testFixedTickChunkingAndReset();
        testDynamicCapMassConservation();
        testMinimumTerrainAndOutflow();
        testRealtimeRegression();
        std::cout << "terrain erosion tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "terrain erosion tests failed: " << error.what() << '\n';
        return 1;
    }
}

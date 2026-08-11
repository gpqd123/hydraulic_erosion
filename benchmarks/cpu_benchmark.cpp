#include "terrain_erosion.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <numeric>
#include <optional>
#include <sstream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#ifndef EROSION_PROJECT_VERSION
#define EROSION_PROJECT_VERSION "unknown"
#endif

namespace {

struct Options {
    uint32_t width = 128;
    uint32_t height = 128;
    uint32_t terrainSeed = 2026;
    uint32_t simulationSeed = 7391;
    uint32_t updateSteps = 600;
    uint32_t maxDroplets = 1024;
    uint32_t warmupRuns = 1;
    uint32_t repetitions = 10;
    float fixedDeltaSeconds = 1.0f / 60.0f;
    float spawnRate = 200.0f;
    ErosionParameters erosion;
    std::filesystem::path output = "cpu_benchmark.csv";
    bool append = false;
    bool showHelp = false;
};

struct RunMetrics {
    double elapsedMilliseconds{};
    uint64_t dropletSteps{};
    uint64_t totalSpawned{};
    double totalEroded{};
    double totalDeposited{};
    double totalOutflow{};
    double carriedSediment{};
    double initialMass{};
    double finalTerrainMass{};
    double massError{};
    double minimumHeight{};
    double maximumHeight{};
    double meanHeight{};
    double standardDeviation{};
    uint64_t terrainHash{};
};

uint64_t hashTerrain(std::span<const float> values)
{
    // FNV-1a over an explicitly little-endian sequence of IEEE-754 bit patterns,
    // so the recorded identifier is independent of host byte order.
    uint64_t hash = 14695981039346656037ull;
    for (const float value : values) {
        const uint32_t bits = std::bit_cast<uint32_t>(value);
        for (unsigned int shift = 0; shift < 32; shift += 8) {
            hash ^= static_cast<uint8_t>(bits >> shift);
            hash *= 1099511628211ull;
        }
    }
    return hash;
}

std::string hashString(uint64_t value)
{
    std::ostringstream text;
    text << std::hex << std::setfill('0') << std::setw(16) << value;
    return text.str();
}

std::string usage()
{
    return
        "Headless deterministic CPU erosion benchmark\n"
        "\n"
        "Usage: erosion_cpu_benchmark [options]\n"
        "  --size N                  Set square terrain dimensions\n"
        "  --width N                 Terrain width (minimum 4)\n"
        "  --height N                Terrain height (minimum 4)\n"
        "  --steps N                 Fixed-delta update calls per run\n"
        "  --dt SECONDS              Fixed delta time, in (0, 0.1]\n"
        "  --terrain-seed N          Procedural terrain seed\n"
        "  --simulation-seed N       Droplet RNG seed\n"
        "  --max-droplets N          Maximum active droplets\n"
        "  --spawn-rate N            Droplets spawned per simulated second\n"
        "  --capacity-factor N       Sediment capacity factor\n"
        "  --erosion-rate N          Erosion rate\n"
        "  --deposition-rate N       Deposition rate\n"
        "  --evaporation-rate N      Evaporation rate\n"
        "  --erosion-radius N        Erosion brush radius\n"
        "  --warmup N                Untimed runs before measurement\n"
        "  --repetitions N           Timed repetitions written to CSV\n"
        "  --output PATH             CSV path, or - for standard output\n"
        "  --append                  Append rows instead of replacing PATH\n"
        "  --help                    Show this help text\n";
}

const std::string& requireValue(int& index, int argc, char* argv[], const std::string& option)
{
    if (index + 1 >= argc) throw std::invalid_argument("Missing value for " + option);
    static std::string value;
    value = argv[++index];
    return value;
}

uint32_t parseUnsigned(const std::string& text, const std::string& option)
{
    size_t consumed = 0;
    const unsigned long long value = std::stoull(text, &consumed);
    if (consumed != text.size() || value > std::numeric_limits<uint32_t>::max())
        throw std::invalid_argument("Invalid value for " + option + ": " + text);
    return static_cast<uint32_t>(value);
}

float parseFloat(const std::string& text, const std::string& option)
{
    size_t consumed = 0;
    const float value = std::stof(text, &consumed);
    if (consumed != text.size() || !std::isfinite(value))
        throw std::invalid_argument("Invalid value for " + option + ": " + text);
    return value;
}

Options parseOptions(int argc, char* argv[])
{
    Options options;
    for (int index = 1; index < argc; ++index) {
        const std::string option = argv[index];
        if (option == "--help" || option == "-h") {
            options.showHelp = true;
        } else if (option == "--append") {
            options.append = true;
        } else if (option == "--size") {
            const uint32_t size = parseUnsigned(requireValue(index, argc, argv, option), option);
            options.width = size;
            options.height = size;
        } else if (option == "--width") {
            options.width = parseUnsigned(requireValue(index, argc, argv, option), option);
        } else if (option == "--height") {
            options.height = parseUnsigned(requireValue(index, argc, argv, option), option);
        } else if (option == "--steps") {
            options.updateSteps = parseUnsigned(requireValue(index, argc, argv, option), option);
        } else if (option == "--dt") {
            options.fixedDeltaSeconds = parseFloat(requireValue(index, argc, argv, option), option);
        } else if (option == "--terrain-seed") {
            options.terrainSeed = parseUnsigned(requireValue(index, argc, argv, option), option);
        } else if (option == "--simulation-seed") {
            options.simulationSeed = parseUnsigned(requireValue(index, argc, argv, option), option);
        } else if (option == "--max-droplets") {
            options.maxDroplets = parseUnsigned(requireValue(index, argc, argv, option), option);
        } else if (option == "--spawn-rate") {
            options.spawnRate = parseFloat(requireValue(index, argc, argv, option), option);
        } else if (option == "--capacity-factor") {
            options.erosion.capacityFactor = parseFloat(requireValue(index, argc, argv, option), option);
        } else if (option == "--erosion-rate") {
            options.erosion.erosionRate = parseFloat(requireValue(index, argc, argv, option), option);
        } else if (option == "--deposition-rate") {
            options.erosion.depositionRate = parseFloat(requireValue(index, argc, argv, option), option);
        } else if (option == "--evaporation-rate") {
            options.erosion.evaporationRate = parseFloat(requireValue(index, argc, argv, option), option);
        } else if (option == "--erosion-radius") {
            options.erosion.erosionRadius = parseFloat(requireValue(index, argc, argv, option), option);
        } else if (option == "--warmup") {
            options.warmupRuns = parseUnsigned(requireValue(index, argc, argv, option), option);
        } else if (option == "--repetitions") {
            options.repetitions = parseUnsigned(requireValue(index, argc, argv, option), option);
        } else if (option == "--output") {
            options.output = requireValue(index, argc, argv, option);
        } else {
            throw std::invalid_argument("Unknown option: " + option);
        }
    }

    if (options.width < 4 || options.height < 4)
        throw std::invalid_argument("Terrain dimensions must both be at least 4");
    if (options.updateSteps == 0) throw std::invalid_argument("--steps must be greater than zero");
    if (options.repetitions == 0) throw std::invalid_argument("--repetitions must be greater than zero");
    if (options.maxDroplets == 0) throw std::invalid_argument("--max-droplets must be greater than zero");
    if (options.fixedDeltaSeconds <= 0.0f || options.fixedDeltaSeconds > 0.1f)
        throw std::invalid_argument("--dt must be in the range (0, 0.1]");
    if (options.spawnRate < 0.0f) throw std::invalid_argument("--spawn-rate cannot be negative");
    if (options.erosion.capacityFactor < 0.0f || options.erosion.erosionRadius <= 0.0f)
        throw std::invalid_argument("Capacity and erosion radius must be positive");
    if (options.erosion.erosionRate < 0.0f || options.erosion.erosionRate > 1.0f
        || options.erosion.depositionRate < 0.0f || options.erosion.depositionRate > 1.0f
        || options.erosion.evaporationRate < 0.0f || options.erosion.evaporationRate >= 1.0f)
        throw std::invalid_argument("Rate parameters are outside their physical ranges");
    return options;
}

std::string buildType()
{
#ifdef NDEBUG
    return "Release";
#else
    return "Debug";
#endif
}

std::string compilerDescription()
{
#if defined(_MSC_VER)
    return "MSVC " + std::to_string(_MSC_VER);
#elif defined(__clang__)
    return "Clang " + std::to_string(__clang_major__) + "."
        + std::to_string(__clang_minor__) + "." + std::to_string(__clang_patchlevel__);
#elif defined(__GNUC__)
    return "GCC " + std::to_string(__GNUC__) + "."
        + std::to_string(__GNUC_MINOR__) + "." + std::to_string(__GNUC_PATCHLEVEL__);
#else
    return "unknown";
#endif
}

std::string operatingSystem()
{
#if defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#elif defined(__linux__)
    return "Linux";
#else
    return "unknown";
#endif
}

std::string cpuDescription()
{
    if (const char* value = std::getenv("PROCESSOR_IDENTIFIER")) return value;
    return "not reported";
}

std::string utcTimestamp()
{
    const std::time_t now = std::time(nullptr);
    std::tm utc{};
#if defined(_WIN32)
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif
    std::ostringstream text;
    text << std::put_time(&utc, "%Y-%m-%dT%H:%M:%SZ");
    return text.str();
}

std::string csvString(std::string_view value)
{
    std::string escaped;
    escaped.reserve(value.size() + 2);
    escaped.push_back('"');
    for (const char character : value) {
        if (character == '"') escaped.push_back('"');
        escaped.push_back(character);
    }
    escaped.push_back('"');
    return escaped;
}

RunMetrics runOnce(const Options& options)
{
    HeightField terrain = HeightField::procedural(options.width, options.height, options.terrainSeed);
    const double initialMass = terrain.totalHeight();
    RealtimeErosionSimulator simulator(
        options.erosion, options.maxDroplets, options.spawnRate, options.simulationSeed);

    const auto start = std::chrono::steady_clock::now();
    for (uint32_t step = 0; step < options.updateSteps; ++step)
        simulator.update(terrain, options.fixedDeltaSeconds);
    const auto end = std::chrono::steady_clock::now();

    RunMetrics metrics;
    metrics.elapsedMilliseconds = std::chrono::duration<double, std::milli>(end - start).count();
    metrics.dropletSteps = simulator.totalSteps();
    metrics.totalSpawned = simulator.totalSpawned();
    metrics.totalEroded = simulator.totalEroded();
    metrics.totalDeposited = simulator.totalDeposited();
    metrics.totalOutflow = simulator.totalOutflow();
    metrics.carriedSediment = simulator.carriedSediment();
    metrics.initialMass = initialMass;
    metrics.finalTerrainMass = terrain.totalHeight();
    metrics.massError = metrics.finalTerrainMass + metrics.carriedSediment
        + metrics.totalOutflow - metrics.initialMass;

    const auto [minimum, maximum] = std::minmax_element(terrain.values().begin(), terrain.values().end());
    metrics.minimumHeight = *minimum;
    metrics.maximumHeight = *maximum;
    metrics.meanHeight = metrics.finalTerrainMass / static_cast<double>(terrain.values().size());
    double squaredDifferenceSum = 0.0;
    for (const float height : terrain.values()) {
        const double difference = static_cast<double>(height) - metrics.meanHeight;
        squaredDifferenceSum += difference * difference;
    }
    metrics.standardDeviation = std::sqrt(squaredDifferenceSum / terrain.values().size());
    metrics.terrainHash = hashTerrain(terrain.values());

    if (!std::isfinite(metrics.elapsedMilliseconds) || !std::isfinite(metrics.massError)
        || !std::isfinite(metrics.standardDeviation))
        throw std::runtime_error("The simulation produced a non-finite benchmark metric");
    return metrics;
}

void writeHeader(std::ostream& output)
{
    output
        << "run_utc,project_version,backend,build_type,compiler,operating_system,cpu_description,"
        << "hardware_threads,width,height,terrain_seed,simulation_seed,update_steps,fixed_dt_seconds,"
        << "max_droplets,spawn_rate,capacity_factor,erosion_rate,deposition_rate,evaporation_rate,"
        << "erosion_radius,repetition,elapsed_ms,updates_per_second,droplet_steps,droplet_steps_per_second,"
        << "total_spawned,total_eroded,total_deposited,total_outflow,carried_sediment,initial_mass,"
        << "final_terrain_mass,mass_error,minimum_height,maximum_height,mean_height,height_stddev,"
        << "terrain_hash_fnv1a64\n";
}

void writeRow(std::ostream& output, const Options& options, const RunMetrics& metrics,
    uint32_t repetition, const std::string& timestamp)
{
    const double seconds = metrics.elapsedMilliseconds / 1000.0;
    const double updatesPerSecond = seconds > 0.0 ? options.updateSteps / seconds : 0.0;
    const double dropletStepsPerSecond = seconds > 0.0 ? metrics.dropletSteps / seconds : 0.0;

    output << csvString(timestamp) << ','
           << csvString(EROSION_PROJECT_VERSION) << ','
           << csvString("cpu") << ','
           << csvString(buildType()) << ','
           << csvString(compilerDescription()) << ','
           << csvString(operatingSystem()) << ','
           << csvString(cpuDescription()) << ','
           << std::thread::hardware_concurrency() << ','
           << options.width << ',' << options.height << ','
           << options.terrainSeed << ',' << options.simulationSeed << ','
           << options.updateSteps << ',' << options.fixedDeltaSeconds << ','
           << options.maxDroplets << ',' << options.spawnRate << ','
           << options.erosion.capacityFactor << ',' << options.erosion.erosionRate << ','
           << options.erosion.depositionRate << ',' << options.erosion.evaporationRate << ','
           << options.erosion.erosionRadius << ',' << repetition << ','
           << metrics.elapsedMilliseconds << ',' << updatesPerSecond << ','
           << metrics.dropletSteps << ',' << dropletStepsPerSecond << ','
           << metrics.totalSpawned << ',' << metrics.totalEroded << ','
           << metrics.totalDeposited << ',' << metrics.totalOutflow << ','
           << metrics.carriedSediment << ',' << metrics.initialMass << ','
           << metrics.finalTerrainMass << ',' << metrics.massError << ','
           << metrics.minimumHeight << ',' << metrics.maximumHeight << ','
           << metrics.meanHeight << ',' << metrics.standardDeviation << ','
           << hashString(metrics.terrainHash) << '\n';
}

} // namespace

int main(int argc, char* argv[])
{
    try {
        std::locale::global(std::locale::classic());
        const Options options = parseOptions(argc, argv);
        if (options.showHelp) {
            std::cout << usage();
            return 0;
        }

        for (uint32_t warmup = 0; warmup < options.warmupRuns; ++warmup)
            static_cast<void>(runOnce(options));

        const std::string timestamp = utcTimestamp();
        std::ofstream outputFile;
        std::ostream* csvOutput = &std::cout;
        bool needsHeader = true;

        if (options.output != "-") {
            if (options.output.has_parent_path())
                std::filesystem::create_directories(options.output.parent_path());
            const bool existingContent = options.append && std::filesystem::exists(options.output)
                && std::filesystem::file_size(options.output) > 0;
            const auto mode = std::ios::out | (options.append ? std::ios::app : std::ios::trunc);
            outputFile.open(options.output, mode);
            if (!outputFile) throw std::runtime_error("Could not open CSV output: " + options.output.string());
            csvOutput = &outputFile;
            needsHeader = !existingContent;
        }

        *csvOutput << std::setprecision(10);
        if (needsHeader) writeHeader(*csvOutput);

        std::vector<double> timings;
        timings.reserve(options.repetitions);
        std::optional<uint64_t> expectedTerrainHash;
        for (uint32_t repetition = 1; repetition <= options.repetitions; ++repetition) {
            const RunMetrics metrics = runOnce(options);
            if (expectedTerrainHash && metrics.terrainHash != *expectedTerrainHash)
                throw std::runtime_error("Repeated runs produced different final terrain hashes");
            expectedTerrainHash = metrics.terrainHash;
            timings.push_back(metrics.elapsedMilliseconds);
            writeRow(*csvOutput, options, metrics, repetition, timestamp);
        }
        csvOutput->flush();

        const double meanMilliseconds = std::accumulate(timings.begin(), timings.end(), 0.0)
            / static_cast<double>(timings.size());
        std::ostream& summary = options.output == "-" ? std::cerr : std::cout;
        summary << "benchmark complete: " << options.repetitions << " measured run(s), mean "
                << std::fixed << std::setprecision(3) << meanMilliseconds << " ms";
        if (options.output != "-") summary << ", CSV " << options.output.string();
        summary << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "erosion_cpu_benchmark: " << error.what() << "\n\n" << usage();
        return 1;
    }
}

#include "terrain_erosion.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct BenchmarkCase {
    std::string_view experiment;
    uint32_t terrainSize;
    uint32_t maxDroplets;
    float spawnRate;
};

struct Result {
    BenchmarkCase test;
    uint32_t repetition;
    uint32_t frames;
    double simulatedSeconds;
    double wallMilliseconds;
    uint64_t totalSteps;
    uint64_t totalSpawned;
    double eroded;
    double deposited;
    double massError;
};

Result runCase(const BenchmarkCase& test, uint32_t frames, uint32_t repetition)
{
    HeightField terrain = HeightField::procedural(test.terrainSize, test.terrainSize, 2026);
    const double initialMass = terrain.totalHeight();
    RealtimeErosionSimulator simulator({}, test.maxDroplets, test.spawnRate, 7391);

    constexpr float fixedFrame = 1.0f / 60.0f;
    for (uint32_t frame = 0; frame < 30; ++frame) simulator.update(terrain, fixedFrame);

    const uint64_t initialSteps = simulator.totalSteps();
    const uint64_t initialSpawned = simulator.totalSpawned();
    const double initialEroded = simulator.totalEroded();
    const double initialDeposited = simulator.totalDeposited();
    const auto start = std::chrono::steady_clock::now();
    for (uint32_t frame = 0; frame < frames; ++frame) simulator.update(terrain, fixedFrame);
    const auto end = std::chrono::steady_clock::now();

    const double wallMilliseconds = std::chrono::duration<double, std::milli>(end - start).count();
    const double massError = terrain.totalHeight() + simulator.carriedSediment()
        + simulator.totalOutflow() - initialMass;
    return {test, repetition, frames, frames * static_cast<double>(fixedFrame), wallMilliseconds,
        simulator.totalSteps() - initialSteps, simulator.totalSpawned() - initialSpawned,
        simulator.totalEroded() - initialEroded, simulator.totalDeposited() - initialDeposited,
        massError};
}

void writeHeader(std::ostream& output)
{
    output << "backend,experiment,terrain_size,max_droplets,spawn_rate,repetition,frames,simulated_seconds,"
              "wall_ms,update_us,steps_per_second,total_steps,total_spawned,eroded,deposited,mass_error\n";
}

void writeResult(std::ostream& output, const Result& result)
{
    const double updateMicroseconds = result.wallMilliseconds * 1000.0 / result.frames;
    const double stepsPerSecond = result.wallMilliseconds > 0.0
        ? result.totalSteps * 1000.0 / result.wallMilliseconds
        : 0.0;
    output << std::fixed << std::setprecision(6)
           << "cpu," << result.test.experiment << ',' << result.test.terrainSize << ','
           << result.test.maxDroplets << ',' << result.test.spawnRate << ',' << result.repetition << ','
           << result.frames << ',' << result.simulatedSeconds << ','
           << result.wallMilliseconds << ',' << updateMicroseconds << ',' << stepsPerSecond << ','
           << result.totalSteps << ',' << result.totalSpawned << ',' << result.eroded << ','
           << result.deposited << ',' << result.massError << '\n';
}

double percentile(std::vector<double> values, double fraction)
{
    std::sort(values.begin(), values.end());
    const double position = fraction * static_cast<double>(values.size() - 1);
    const size_t lower = static_cast<size_t>(position);
    const size_t upper = std::min(lower + 1, values.size() - 1);
    const double weight = position - static_cast<double>(lower);
    return values[lower] * (1.0 - weight) + values[upper] * weight;
}

void writeSummary(const BenchmarkCase& test, const std::vector<Result>& results)
{
    std::vector<double> times;
    for (const Result& result : results) {
        if (result.test.experiment == test.experiment
            && result.test.terrainSize == test.terrainSize
            && result.test.maxDroplets == test.maxDroplets) {
            times.push_back(result.wallMilliseconds);
        }
    }
    const double mean = std::accumulate(times.begin(), times.end(), 0.0) / times.size();
    double squaredDifference = 0.0;
    for (double time : times) squaredDifference += (time - mean) * (time - mean);
    const double standardDeviation = std::sqrt(squaredDifference / times.size());
    const double iqr = percentile(times, 0.75) - percentile(times, 0.25);
    std::cout << test.experiment << ": size=" << test.terrainSize
              << ", droplets=" << test.maxDroplets
              << ", median=" << percentile(times, 0.5)
              << " ms, stddev=" << standardDeviation
              << " ms, IQR=" << iqr << " ms\n";
}

uint32_t parsePositiveInteger(std::string_view value, std::string_view option)
{
    size_t consumed = 0;
    const unsigned long parsed = std::stoul(std::string(value), &consumed);
    if (consumed != value.size() || parsed == 0 || parsed > 1000000)
        throw std::invalid_argument("Invalid value for " + std::string(option));
    return static_cast<uint32_t>(parsed);
}

}

int main(int argc, char** argv)
{
    try {
        uint32_t frames = 600;
        uint32_t warmup = 1;
        uint32_t repetitions = 5;
        std::filesystem::path csvPath;
        for (int index = 1; index < argc; ++index) {
            const std::string_view argument = argv[index];
            if (argument == "--frames" && index + 1 < argc) {
                frames = parsePositiveInteger(argv[++index], "--frames");
            } else if (argument == "--warmup" && index + 1 < argc) {
                warmup = parsePositiveInteger(argv[++index], "--warmup");
            } else if (argument == "--repetitions" && index + 1 < argc) {
                repetitions = parsePositiveInteger(argv[++index], "--repetitions");
            } else if (argument == "--csv" && index + 1 < argc) {
                csvPath = argv[++index];
            } else if (argument == "--help") {
                std::cout << "Usage: terrain_erosion_benchmark [--frames N] [--warmup N] "
                             "[--repetitions N] [--csv PATH]\n";
                return 0;
            } else {
                throw std::invalid_argument("Unknown or incomplete option: " + std::string(argument));
            }
        }

        const std::vector<BenchmarkCase> cases {
            {"terrain_size", 64, 1024, 1200.0f},
            {"terrain_size", 128, 1024, 1200.0f},
            {"terrain_size", 256, 1024, 1200.0f},
            {"terrain_size", 512, 1024, 1200.0f},
            {"droplet_cap", 256, 64, 12000.0f},
            {"droplet_cap", 256, 256, 12000.0f},
            {"droplet_cap", 256, 1024, 12000.0f},
            {"droplet_cap", 256, 4096, 12000.0f},
        };
        std::vector<Result> results;
        results.reserve(cases.size() * repetitions);
        for (const BenchmarkCase& test : cases) {
            for (uint32_t run = 0; run < warmup; ++run) (void)runCase(test, frames, 0);
            for (uint32_t repetition = 1; repetition <= repetitions; ++repetition)
                results.push_back(runCase(test, frames, repetition));
        }

        writeHeader(std::cout);
        for (const Result& result : results) writeResult(std::cout, result);
        std::cout << '\n';
        for (const BenchmarkCase& test : cases) writeSummary(test, results);

        if (!csvPath.empty()) {
            if (csvPath.has_parent_path()) std::filesystem::create_directories(csvPath.parent_path());
            std::ofstream csv(csvPath);
            if (!csv) throw std::runtime_error("Could not open CSV output: " + csvPath.string());
            writeHeader(csv);
            for (const Result& result : results) writeResult(csv, result);
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "terrain erosion benchmark failed: " << error.what() << '\n';
        return 1;
    }
}

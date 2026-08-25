#include "terrain_erosion.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct Options {
    uint32_t size = 128;
    uint32_t steps = 600;
    uint32_t maxDroplets = 1024;
    uint32_t warmup = 1;
    uint32_t repetitions = 5;
    float spawnRate = 200.0f;
    std::filesystem::path csv = "cpu_benchmark.csv";
};

struct Result {
    double milliseconds{};
    uint64_t dropletSteps{};
};

double percentile(std::vector<double> values, double fraction)
{
    std::sort(values.begin(), values.end());
    const double position = fraction * static_cast<double>(values.size() - 1);
    const size_t lower = static_cast<size_t>(position);
    const size_t upper = std::min(lower + 1, values.size() - 1);
    const double weight = position - static_cast<double>(lower);
    return values[lower] * (1.0 - weight) + values[upper] * weight;
}

uint32_t number(const char* text, bool allowZero = false)
{                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     
    const unsigned long value = std::stoul(text);
    if (!allowZero && value == 0)
        throw std::invalid_argument("value must be greater than zero");
    return static_cast<uint32_t>(value);
}

Options parseOptions(int argc, char** argv)
{
    Options options;
    const auto valueAfter = [&](int& index, const char* option) {
        if (++index >= argc) throw std::invalid_argument(std::string("missing value for ") + option);
        return argv[index];
    };

    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--size")
            options.size = number(valueAfter(index, "--size"));
        else if (argument == "--steps")
            options.steps = number(valueAfter(index, "--steps"));
        else if (argument == "--max-droplets")
            options.maxDroplets = number(valueAfter(index, "--max-droplets"));
        else if (argument == "--spawn-rate")
            options.spawnRate = std::stof(valueAfter(index, "--spawn-rate"));
        else if (argument == "--warmup")
            options.warmup = number(valueAfter(index, "--warmup"), true);
        else if (argument == "--repetitions")
            options.repetitions = number(valueAfter(index, "--repetitions"));
        else if (argument == "--output")
            options.csv = valueAfter(index, "--output");
        else if (argument == "--help") {
            std::cout
                << "CPU erosion benchmark\n"
                << "  --size N          terrain width and height\n"
                << "  --steps N         simulation updates\n"
                << "  --max-droplets N  active droplet limit\n"
                << "  --spawn-rate N    droplets per simulated second\n"
                << "  --warmup N        discarded runs\n"
                << "  --repetitions N   measured runs\n"
                << "  --output PATH     CSV output\n";
            std::exit(0);
        } else {
            throw std::invalid_argument("unknown option: " + argument);
        }
    }

    if (options.size < 4) throw std::invalid_argument("--size must be at least 4");
    if (options.spawnRate < 0.0f) throw std::invalid_argument("--spawn-rate cannot be negative");
    return options;
}

Result run(const Options& options)
{
    HeightField terrain = HeightField::procedural(options.size, options.size, 2026);
    RealtimeErosionSimulator simulation({}, options.maxDroplets, options.spawnRate, 7391);

    const auto start = std::chrono::steady_clock::now();
    for (uint32_t step = 0; step < options.steps; ++step)
        simulation.update(terrain, 1.0f / 60.0f);
    const auto end = std::chrono::steady_clock::now();

    return {
        std::chrono::duration<double, std::milli>(end - start).count(),
        simulation.totalSteps(),
    };
}

}

int main(int argc, char** argv)
{
    try {
        const Options options = parseOptions(argc, argv);

        for (uint32_t index = 0; index < options.warmup; ++index)
            (void)run(options);

        std::vector<Result> results;
        for (uint32_t index = 0; index < options.repetitions; ++index)
            results.push_back(run(options));

        if (options.csv.has_parent_path())
            std::filesystem::create_directories(options.csv.parent_path());
        std::ofstream csv(options.csv);
        if (!csv) throw std::runtime_error("could not open " + options.csv.string());
        csv << "backend,size,steps,max_droplets,repetition,time_ms,droplet_steps_per_second\n"
            << std::setprecision(10);

        std::vector<double> times;
        times.reserve(results.size());
        for (size_t index = 0; index < results.size(); ++index) {
            const Result& result = results[index];
            const double throughput = result.dropletSteps / (result.milliseconds / 1000.0);
            times.push_back(result.milliseconds);
            csv << "cpu," << options.size << ',' << options.steps << ',' << options.maxDroplets
                << ',' << index + 1 << ',' << result.milliseconds << ',' << throughput << '\n';
        }

        const double mean = std::accumulate(times.begin(), times.end(), 0.0) / times.size();
        double squaredDifference = 0.0;
        for (double time : times) squaredDifference += (time - mean) * (time - mean);
        const double standardDeviation = std::sqrt(squaredDifference / times.size());
        const double median = percentile(times, 0.5);
        const double iqr = percentile(times, 0.75) - percentile(times, 0.25);

        std::cout << std::fixed << std::setprecision(3)
                  << "CPU median: " << median << " ms\n"
                  << "CPU mean: " << mean << " ms\n"
                  << "CPU standard deviation: " << standardDeviation << " ms\n"
                  << "CPU IQR: " << iqr << " ms\n"
                  << "CSV: " << std::filesystem::absolute(options.csv).string() << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "CPU benchmark failed: " << error.what() << '\n';
        return 1;
    }
}

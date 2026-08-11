#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>

namespace gpu_erosion {

// This backend deliberately uses a globally ordered update: every fixed tick is
// one compute invocation and droplets are advanced in ascending work-item order.
// It is a deterministic, race-free GPU reference path.  A future parallel path
// should be checked against this semantic baseline rather than changing the
// in-place update order silently.
struct Parameters {
    float capacityFactor = 6.0f;
    float erosionRate = 0.55f;
    float depositionRate = 0.08f;
    float evaporationRate = 0.01f;
    float erosionRadius = 0.75f;

    float directionInertia = 0.08f;
    float gravity = 4.0f;
    float movementScale = 0.12f;
    float maximumStep = 0.15f;
    float minimumDownhillDrop = 0.0002f;
    float minimumSedimentCapacity = 0.001f;
    float initialWater = 1.0f;
    float initialSpeed = 1.0f;
    uint32_t maximumLifetime = 480;
};

// Spawn positions and spawn ticks are generated before either implementation
// runs, so CPU/GPU comparisons consume exactly the same workload.
struct alignas(8) DropletWork {
    float x{};
    float y{};
    uint32_t spawnStep{};
    uint32_t reserved{};
};

struct alignas(8) DropletResult {
    float x{};
    float y{};
    float directionX{};
    float directionY{};
    float speed{};
    float water{};
    float sediment{};
    float outflow{};
    uint32_t age{};
    uint32_t alive{};
    uint32_t started{};
    uint32_t reserved{};
};

struct Diagnostics {
    float totalEroded{};
    float totalDeposited{};
    float totalOutflow{};
    uint32_t totalSteps{};
    uint32_t totalActivated{};
};

struct RunResult {
    std::vector<float> heights;
    std::vector<DropletResult> droplets;
    Diagnostics diagnostics;
    double solidMassError{};
    double cpuComputeMilliseconds{};
    double gpuComputeMilliseconds{};
    double wallMilliseconds{};
    bool gpuTimingValid{};
};

std::vector<DropletWork> makeUniformDropletWork(
    uint32_t width,
    uint32_t height,
    uint32_t count,
    double dropletsPerSecond,
    double fixedStepSeconds,
    uint32_t seed);

// Implements the same tick ordering and equations as the compute shader.  It is
// independent of RealtimeErosionSimulator because that class cannot accept a
// pre-generated spawn stream.
RunResult runDeterministicCpuReference(
    uint32_t width,
    uint32_t height,
    std::span<const float> initialHeights,
    std::span<const DropletWork> work,
    const Parameters& parameters,
    uint32_t stepCount);

class DeterministicGpuErosionRunner {
public:
    struct Context {
        // Handles are borrowed. The runner must be destroyed before VkDevice,
        // and the caller must externally synchronize other uses of computeQueue.
        VkPhysicalDevice physicalDevice{VK_NULL_HANDLE};
        VkDevice device{VK_NULL_HANDLE};
        VkQueue computeQueue{VK_NULL_HANDLE};
        uint32_t computeQueueFamily{};
    };

    DeterministicGpuErosionRunner(
        Context context,
        const std::filesystem::path& computeShaderSpirv);
    ~DeterministicGpuErosionRunner();

    DeterministicGpuErosionRunner(const DeterministicGpuErosionRunner&) = delete;
    DeterministicGpuErosionRunner& operator=(const DeterministicGpuErosionRunner&) = delete;
    DeterministicGpuErosionRunner(DeterministicGpuErosionRunner&&) noexcept;
    DeterministicGpuErosionRunner& operator=(DeterministicGpuErosionRunner&&) noexcept;

    // Synchronous by design: uploads, compute dispatches, timestamp collection,
    // and readback have completed when this function returns. GPU timing covers
    // only the ordered compute ticks and their inter-tick barriers; wall timing
    // additionally includes allocation, transfer, submission, and readback.
    RunResult run(
        uint32_t width,
        uint32_t height,
        std::span<const float> initialHeights,
        std::span<const DropletWork> work,
        const Parameters& parameters,
        uint32_t stepCount);

    bool timestampTimingAvailable() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> _impl;
};

static_assert(sizeof(DropletWork) == 16);
static_assert(sizeof(DropletResult) == 48);

} // namespace gpu_erosion

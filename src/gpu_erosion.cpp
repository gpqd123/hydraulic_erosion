#include "gpu_erosion.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <fstream>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>

namespace gpu_erosion {
namespace {

constexpr float kMinimumWater = 0.01f;
constexpr float kMinimumDirectionLength = 1.0e-6f;
constexpr float kMaximumSupportedErosionRadius = 4.0f;

struct alignas(16) PushConstants {
    uint32_t width{};
    uint32_t height{};
    uint32_t dropletCount{};
    uint32_t tick{};

    uint32_t maximumLifetime{};
    float capacityFactor{};
    float erosionRate{};
    float depositionRate{};

    float evaporationRate{};
    float erosionRadius{};
    float directionInertia{};
    float gravity{};

    float movementScale{};
    float maximumStep{};
    float minimumDownhillDrop{};
    float minimumSedimentCapacity{};

    float initialWater{};
    float initialSpeed{};
    uint32_t reserved0{};
    uint32_t reserved1{};
};

struct alignas(16) GpuDiagnostics {
    float totalEroded{};
    float totalDeposited{};
    float totalOutflow{};
    uint32_t totalSteps{};
    uint32_t totalActivated{};
    uint32_t reserved0{};
    uint32_t reserved1{};
    uint32_t reserved2{};
};

static_assert(sizeof(PushConstants) == 80);
static_assert(sizeof(GpuDiagnostics) == 32);

[[noreturn]] void throwVulkanError(VkResult result, const char* operation)
{
    throw std::runtime_error(std::string(operation) + " failed with VkResult "
        + std::to_string(static_cast<int>(result)));
}

void checkVulkan(VkResult result, const char* operation)
{
    if (result != VK_SUCCESS) {
        throwVulkanError(result, operation);
    }
}

std::vector<uint32_t> readSpirv(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        throw std::runtime_error("Could not open compute shader: " + path.string());
    }
    const std::streamsize byteCount = input.tellg();
    if (byteCount <= 0 || byteCount % 4 != 0) {
        throw std::runtime_error("Compute shader is not valid SPIR-V: " + path.string());
    }
    input.seekg(0, std::ios::beg);
    std::vector<uint32_t> words(static_cast<size_t>(byteCount) / sizeof(uint32_t));
    if (!input.read(reinterpret_cast<char*>(words.data()), byteCount)) {
        throw std::runtime_error("Could not read compute shader: " + path.string());
    }
    if (words.empty() || words.front() != 0x07230203u) {
        throw std::runtime_error("Compute shader has an invalid SPIR-V header: " + path.string());
    }
    return words;
}

bool finite(float value)
{
    return std::isfinite(value);
}

void validateParameters(const Parameters& parameters)
{
    const std::array<float, 13> scalars {
        parameters.capacityFactor,
        parameters.erosionRate,
        parameters.depositionRate,
        parameters.evaporationRate,
        parameters.erosionRadius,
        parameters.directionInertia,
        parameters.gravity,
        parameters.movementScale,
        parameters.maximumStep,
        parameters.minimumDownhillDrop,
        parameters.minimumSedimentCapacity,
        parameters.initialWater,
        parameters.initialSpeed,
    };
    if (!std::all_of(scalars.begin(), scalars.end(), finite)) {
        throw std::invalid_argument("GPU erosion parameters must all be finite");
    }
    if (parameters.capacityFactor < 0.0f
        || parameters.erosionRate < 0.0f || parameters.erosionRate > 1.0f
        || parameters.depositionRate < 0.0f || parameters.depositionRate > 1.0f
        || parameters.evaporationRate < 0.0f || parameters.evaporationRate >= 1.0f
        || parameters.erosionRadius < 0.1f
        || parameters.erosionRadius > kMaximumSupportedErosionRadius
        || parameters.directionInertia < 0.0f || parameters.directionInertia > 1.0f
        || parameters.gravity < 0.0f
        || parameters.movementScale <= 0.0f
        || parameters.maximumStep <= 0.0f
        || parameters.minimumDownhillDrop < 0.0f
        || parameters.minimumSedimentCapacity < 0.0f
        || parameters.initialWater < 0.0f
        || parameters.initialSpeed < 0.0f
        || parameters.maximumLifetime == 0) {
        throw std::invalid_argument("GPU erosion parameters are outside supported ranges");
    }
}

size_t checkedCellCount(uint32_t width, uint32_t height)
{
    if (width < 2 || height < 2) {
        throw std::invalid_argument("GPU erosion terrain must be at least 2x2");
    }
    const uint64_t count = static_cast<uint64_t>(width) * height;
    if (count > std::numeric_limits<size_t>::max()) {
        throw std::overflow_error("GPU erosion terrain dimensions overflow size_t");
    }
    return static_cast<size_t>(count);
}

void validateInputs(
    uint32_t width,
    uint32_t height,
    std::span<const float> heights,
    std::span<const DropletWork> work,
    const Parameters& parameters,
    uint32_t stepCount)
{
    const size_t expectedCells = checkedCellCount(width, height);
    if (heights.size() != expectedCells) {
        throw std::invalid_argument("Initial height count does not match width * height");
    }
    if (work.size() > std::numeric_limits<uint32_t>::max()) {
        throw std::invalid_argument("Too many GPU erosion work items");
    }
    if (stepCount == 0) {
        throw std::invalid_argument("GPU erosion requires at least one fixed step");
    }
    validateParameters(parameters);

    for (float heightValue : heights) {
        if (!finite(heightValue) || heightValue < 0.0f) {
            throw std::invalid_argument("Initial heights must be finite and non-negative");
        }
    }
    for (const DropletWork& item : work) {
        if (!finite(item.x) || !finite(item.y)
            || item.x < 0.0f || item.y < 0.0f
            || item.x >= static_cast<float>(width - 1)
            || item.y >= static_cast<float>(height - 1)) {
            throw std::invalid_argument("Droplet work position is outside the sampleable terrain interior");
        }
    }
}

Diagnostics publicDiagnostics(const GpuDiagnostics& value)
{
    return Diagnostics {
        value.totalEroded,
        value.totalDeposited,
        value.totalOutflow,
        value.totalSteps,
        value.totalActivated,
    };
}

double calculateMassError(
    std::span<const float> initialHeights,
    std::span<const float> finalHeights,
    std::span<const DropletResult> droplets)
{
    const double initialMass = std::accumulate(initialHeights.begin(), initialHeights.end(), 0.0);
    double finalMass = std::accumulate(finalHeights.begin(), finalHeights.end(), 0.0);
    for (const DropletResult& drop : droplets) {
        finalMass += static_cast<double>(drop.sediment) + drop.outflow;
    }
    return finalMass - initialMass;
}

void validateOutputs(const RunResult& result)
{
    for (float height : result.heights) {
        if (!finite(height)) {
            throw std::runtime_error("GPU erosion produced a non-finite terrain height");
        }
    }
    for (const DropletResult& drop : result.droplets) {
        const std::array<float, 8> values {
            drop.x, drop.y, drop.directionX, drop.directionY,
            drop.speed, drop.water, drop.sediment, drop.outflow,
        };
        if (!std::all_of(values.begin(), values.end(), finite)) {
            throw std::runtime_error("GPU erosion produced a non-finite droplet state");
        }
    }
    const Diagnostics& diagnostics = result.diagnostics;
    if (!finite(diagnostics.totalEroded)
        || !finite(diagnostics.totalDeposited)
        || !finite(diagnostics.totalOutflow)
        || !std::isfinite(result.solidMassError)) {
        throw std::runtime_error("GPU erosion produced non-finite diagnostics");
    }
}

struct CpuSample {
    float height{};
    float gradientX{};
    float gradientY{};
};

CpuSample sampleCpu(
    std::span<const float> heights,
    uint32_t width,
    uint32_t height,
    float x,
    float y)
{
    x = std::clamp(x, 0.0f, static_cast<float>(width - 1));
    y = std::clamp(y, 0.0f, static_cast<float>(height - 1));
    const uint32_t x0 = std::min(static_cast<uint32_t>(x), width - 2);
    const uint32_t y0 = std::min(static_cast<uint32_t>(y), height - 2);
    const float tx = x - static_cast<float>(x0);
    const float ty = y - static_cast<float>(y0);
    const auto at = [&](uint32_t px, uint32_t py) {
        return heights[static_cast<size_t>(py) * width + px];
    };
    const float h00 = at(x0, y0);
    const float h10 = at(x0 + 1, y0);
    const float h01 = at(x0, y0 + 1);
    const float h11 = at(x0 + 1, y0 + 1);
    return CpuSample {
        h00 * (1.0f - tx) * (1.0f - ty) + h10 * tx * (1.0f - ty)
            + h01 * (1.0f - tx) * ty + h11 * tx * ty,
        (h10 - h00) * (1.0f - ty) + (h11 - h01) * ty,
        (h01 - h00) * (1.0f - tx) + (h11 - h10) * tx,
    };
}

void depositCpu(
    std::span<float> heights,
    uint32_t width,
    float x,
    float y,
    float amount,
    GpuDiagnostics& diagnostics)
{
    const uint32_t x0 = static_cast<uint32_t>(x);
    const uint32_t y0 = static_cast<uint32_t>(y);
    const float tx = x - static_cast<float>(x0);
    const float ty = y - static_cast<float>(y0);
    const auto index = [width](uint32_t px, uint32_t py) {
        return static_cast<size_t>(py) * width + px;
    };
    heights[index(x0, y0)] += amount * (1.0f - tx) * (1.0f - ty);
    heights[index(x0 + 1, y0)] += amount * tx * (1.0f - ty);
    heights[index(x0, y0 + 1)] += amount * (1.0f - tx) * ty;
    heights[index(x0 + 1, y0 + 1)] += amount * tx * ty;
    diagnostics.totalDeposited += amount;
}

float erodeCpu(
    std::span<float> heights,
    uint32_t width,
    uint32_t height,
    float x,
    float y,
    float amount,
    float erosionRadius,
    GpuDiagnostics& diagnostics)
{
    const int baseX = static_cast<int>(x);
    const int baseY = static_cast<int>(y);
    float totalWeight = 0.0f;
    for (int offsetY = -4; offsetY <= 4; ++offsetY) {
        for (int offsetX = -4; offsetX <= 4; ++offsetX) {
            const int pixelX = baseX + offsetX;
            const int pixelY = baseY + offsetY;
            if (pixelX < 0 || pixelY < 0
                || pixelX >= static_cast<int>(width) || pixelY >= static_cast<int>(height)) {
                continue;
            }
            const float distance = std::hypot(static_cast<float>(pixelX) - x, static_cast<float>(pixelY) - y);
            totalWeight += std::max(0.0f, erosionRadius - distance);
        }
    }

    if (totalWeight <= 0.0f) {
        const uint32_t pixelX = std::min(static_cast<uint32_t>(std::floor(x + 0.5f)), width - 1);
        const uint32_t pixelY = std::min(static_cast<uint32_t>(std::floor(y + 0.5f)), height - 1);
        const size_t index = static_cast<size_t>(pixelY) * width + pixelX;
        const float removed = std::min(amount, std::max(heights[index], 0.0f));
        heights[index] -= removed;
        diagnostics.totalEroded += removed;
        return removed;
    }

    float removed = 0.0f;
    for (int offsetY = -4; offsetY <= 4; ++offsetY) {
        for (int offsetX = -4; offsetX <= 4; ++offsetX) {
            const int pixelX = baseX + offsetX;
            const int pixelY = baseY + offsetY;
            if (pixelX < 0 || pixelY < 0
                || pixelX >= static_cast<int>(width) || pixelY >= static_cast<int>(height)) {
                continue;
            }
            const float distance = std::hypot(static_cast<float>(pixelX) - x, static_cast<float>(pixelY) - y);
            const float weight = std::max(0.0f, erosionRadius - distance);
            if (weight <= 0.0f) {
                continue;
            }
            const size_t index = static_cast<size_t>(pixelY) * width + static_cast<uint32_t>(pixelX);
            const float taken = std::min(amount * weight / totalWeight, std::max(heights[index], 0.0f));
            heights[index] -= taken;
            removed += taken;
        }
    }
    diagnostics.totalEroded += removed;
    return removed;
}

void finishCpu(
    std::span<float> heights,
    uint32_t width,
    DropletResult& drop,
    bool leftTerrain,
    GpuDiagnostics& diagnostics)
{
    if (leftTerrain) {
        diagnostics.totalOutflow += drop.sediment;
        drop.outflow += drop.sediment;
    } else if (drop.sediment > 0.0f) {
        depositCpu(heights, width, drop.x, drop.y, drop.sediment, diagnostics);
    }
    drop.sediment = 0.0f;
    drop.water = 0.0f;
    drop.alive = 0;
}

void advanceCpu(
    std::span<float> heights,
    uint32_t width,
    uint32_t height,
    DropletResult& drop,
    const Parameters& parameters,
    GpuDiagnostics& diagnostics)
{
    const CpuSample oldSample = sampleCpu(heights, width, height, drop.x, drop.y);
    drop.directionX = drop.directionX * parameters.directionInertia
        - oldSample.gradientX * (1.0f - parameters.directionInertia);
    drop.directionY = drop.directionY * parameters.directionInertia
        - oldSample.gradientY * (1.0f - parameters.directionInertia);
    const float directionLength = std::hypot(drop.directionX, drop.directionY);
    if (directionLength < kMinimumDirectionLength) {
        finishCpu(heights, width, drop, false, diagnostics);
        return;
    }
    drop.directionX /= directionLength;
    drop.directionY /= directionLength;

    const float distance = std::min(drop.speed * parameters.movementScale, parameters.maximumStep);
    const float nextX = drop.x + drop.directionX * distance;
    const float nextY = drop.y + drop.directionY * distance;
    if (nextX < 0.0f || nextY < 0.0f
        || nextX >= static_cast<float>(width - 1)
        || nextY >= static_cast<float>(height - 1)) {
        finishCpu(heights, width, drop, true, diagnostics);
        return;
    }

    const float nextHeight = sampleCpu(heights, width, height, nextX, nextY).height;
    const float deltaHeight = nextHeight - oldSample.height;
    if (deltaHeight >= -parameters.minimumDownhillDrop) {
        finishCpu(heights, width, drop, false, diagnostics);
        return;
    }

    const float capacity = std::max(
        -deltaHeight * drop.speed * drop.water * parameters.capacityFactor,
        parameters.minimumSedimentCapacity);
    if (drop.sediment > capacity) {
        const float amount = (drop.sediment - capacity) * parameters.depositionRate;
        depositCpu(heights, width, drop.x, drop.y, amount, diagnostics);
        drop.sediment -= amount;
    } else {
        const float amount = std::min(
            (capacity - drop.sediment) * parameters.erosionRate,
            -deltaHeight);
        drop.sediment += erodeCpu(
            heights, width, height, drop.x, drop.y, amount,
            parameters.erosionRadius, diagnostics);
    }

    drop.speed = std::sqrt(std::max(0.0f,
        drop.speed * drop.speed - deltaHeight * parameters.gravity));
    drop.water *= 1.0f - parameters.evaporationRate;
    drop.x = nextX;
    drop.y = nextY;
    ++drop.age;
    ++diagnostics.totalSteps;
    if (drop.age >= parameters.maximumLifetime || drop.water < kMinimumWater) {
        finishCpu(heights, width, drop, false, diagnostics);
    }
}

VkDeviceSize alignUp(VkDeviceSize value, VkDeviceSize alignment)
{
    return (value + alignment - 1) & ~(alignment - 1);
}

VkDeviceSize checkedBytes(size_t count, size_t elementSize)
{
    if (count > std::numeric_limits<VkDeviceSize>::max() / elementSize) {
        throw std::overflow_error("GPU erosion buffer size overflow");
    }
    return static_cast<VkDeviceSize>(count) * elementSize;
}

uint32_t findMemoryType(
    const VkPhysicalDeviceMemoryProperties& memoryProperties,
    uint32_t allowedTypes,
    VkMemoryPropertyFlags required,
    VkMemoryPropertyFlags preferred)
{
    for (uint32_t index = 0; index < memoryProperties.memoryTypeCount; ++index) {
        const VkMemoryPropertyFlags flags = memoryProperties.memoryTypes[index].propertyFlags;
        if ((allowedTypes & (1u << index)) != 0
            && (flags & required) == required
            && (flags & preferred) == preferred) {
            return index;
        }
    }
    for (uint32_t index = 0; index < memoryProperties.memoryTypeCount; ++index) {
        const VkMemoryPropertyFlags flags = memoryProperties.memoryTypes[index].propertyFlags;
        if ((allowedTypes & (1u << index)) != 0 && (flags & required) == required) {
            return index;
        }
    }
    throw std::runtime_error("No compatible Vulkan memory type for GPU erosion buffer");
}

struct OwnedBuffer {
    VkDevice device{VK_NULL_HANDLE};
    VkBuffer buffer{VK_NULL_HANDLE};
    VkDeviceMemory memory{VK_NULL_HANDLE};
    VkDeviceSize size{};
    void* mapped{};
    VkMemoryPropertyFlags memoryFlags{};

    OwnedBuffer() = default;
    OwnedBuffer(const OwnedBuffer&) = delete;
    OwnedBuffer& operator=(const OwnedBuffer&) = delete;

    OwnedBuffer(OwnedBuffer&& other) noexcept
    {
        *this = std::move(other);
    }

    OwnedBuffer& operator=(OwnedBuffer&& other) noexcept
    {
        if (this == &other) {
            return *this;
        }
        destroy();
        device = std::exchange(other.device, VK_NULL_HANDLE);
        buffer = std::exchange(other.buffer, VK_NULL_HANDLE);
        memory = std::exchange(other.memory, VK_NULL_HANDLE);
        size = std::exchange(other.size, 0);
        mapped = std::exchange(other.mapped, nullptr);
        memoryFlags = std::exchange(other.memoryFlags, 0);
        return *this;
    }

    ~OwnedBuffer()
    {
        destroy();
    }

    void destroy() noexcept
    {
        if (device == VK_NULL_HANDLE) {
            return;
        }
        if (mapped != nullptr) {
            vkUnmapMemory(device, memory);
            mapped = nullptr;
        }
        if (buffer != VK_NULL_HANDLE) {
            vkDestroyBuffer(device, buffer, nullptr);
            buffer = VK_NULL_HANDLE;
        }
        if (memory != VK_NULL_HANDLE) {
            vkFreeMemory(device, memory, nullptr);
            memory = VK_NULL_HANDLE;
        }
        device = VK_NULL_HANDLE;
    }
};

OwnedBuffer createBuffer(
    VkDevice device,
    const VkPhysicalDeviceMemoryProperties& memoryProperties,
    VkDeviceSize size,
    VkBufferUsageFlags usage,
    VkMemoryPropertyFlags requiredMemory,
    VkMemoryPropertyFlags preferredMemory,
    bool map)
{
    OwnedBuffer result;
    result.device = device;
    result.size = size;

    VkBufferCreateInfo bufferInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    checkVulkan(vkCreateBuffer(device, &bufferInfo, nullptr, &result.buffer), "vkCreateBuffer");

    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(device, result.buffer, &requirements);
    const uint32_t memoryType = findMemoryType(
        memoryProperties, requirements.memoryTypeBits, requiredMemory, preferredMemory);
    result.memoryFlags = memoryProperties.memoryTypes[memoryType].propertyFlags;

    VkMemoryAllocateInfo allocationInfo{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocationInfo.allocationSize = requirements.size;
    allocationInfo.memoryTypeIndex = memoryType;
    checkVulkan(vkAllocateMemory(device, &allocationInfo, nullptr, &result.memory), "vkAllocateMemory");
    checkVulkan(vkBindBufferMemory(device, result.buffer, result.memory, 0), "vkBindBufferMemory");
    if (map) {
        checkVulkan(vkMapMemory(device, result.memory, 0, VK_WHOLE_SIZE, 0, &result.mapped), "vkMapMemory");
    }
    return result;
}

void flushMapped(const OwnedBuffer& buffer)
{
    if ((buffer.memoryFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0) {
        return;
    }
    VkMappedMemoryRange range{VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE};
    range.memory = buffer.memory;
    range.offset = 0;
    range.size = VK_WHOLE_SIZE;
    checkVulkan(vkFlushMappedMemoryRanges(buffer.device, 1, &range), "vkFlushMappedMemoryRanges");
}

void invalidateMapped(const OwnedBuffer& buffer)
{
    if ((buffer.memoryFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0) {
        return;
    }
    VkMappedMemoryRange range{VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE};
    range.memory = buffer.memory;
    range.offset = 0;
    range.size = VK_WHOLE_SIZE;
    checkVulkan(vkInvalidateMappedMemoryRanges(buffer.device, 1, &range), "vkInvalidateMappedMemoryRanges");
}

PushConstants makePushConstants(
    uint32_t width,
    uint32_t height,
    uint32_t dropletCount,
    const Parameters& parameters)
{
    PushConstants constants{};
    constants.width = width;
    constants.height = height;
    constants.dropletCount = dropletCount;
    constants.maximumLifetime = parameters.maximumLifetime;
    constants.capacityFactor = parameters.capacityFactor;
    constants.erosionRate = parameters.erosionRate;
    constants.depositionRate = parameters.depositionRate;
    constants.evaporationRate = parameters.evaporationRate;
    constants.erosionRadius = parameters.erosionRadius;
    constants.directionInertia = parameters.directionInertia;
    constants.gravity = parameters.gravity;
    constants.movementScale = parameters.movementScale;
    constants.maximumStep = parameters.maximumStep;
    constants.minimumDownhillDrop = parameters.minimumDownhillDrop;
    constants.minimumSedimentCapacity = parameters.minimumSedimentCapacity;
    constants.initialWater = parameters.initialWater;
    constants.initialSpeed = parameters.initialSpeed;
    return constants;
}

} // namespace

std::vector<DropletWork> makeUniformDropletWork(
    uint32_t width,
    uint32_t height,
    uint32_t count,
    double dropletsPerSecond,
    double fixedStepSeconds,
    uint32_t seed)
{
    if (width < 4 || height < 4) {
        throw std::invalid_argument("Uniform droplet generation requires terrain of at least 4x4");
    }
    if (!std::isfinite(dropletsPerSecond) || dropletsPerSecond <= 0.0
        || !std::isfinite(fixedStepSeconds) || fixedStepSeconds <= 0.0) {
        throw std::invalid_argument("Droplet rate and fixed step must be finite and positive");
    }

    std::vector<DropletWork> result(count);
    std::mt19937 random(seed);
    const auto unitFloat = [&]() {
        // Fixed 24-bit conversion avoids implementation-defined
        // std::uniform_real_distribution mappings across standard libraries.
        return static_cast<float>(random() >> 8u) * (1.0f / 16777216.0f);
    };
    const float minimum = 1.0f;
    const float maximumX = static_cast<float>(width) - 2.001f;
    const float maximumY = static_cast<float>(height) - 2.001f;
    const long double dropletsPerTick = static_cast<long double>(dropletsPerSecond)
        * static_cast<long double>(fixedStepSeconds);

    for (uint32_t index = 0; index < count; ++index) {
        const long double activation = std::ceil(
            static_cast<long double>(static_cast<uint64_t>(index) + 1u) / dropletsPerTick) - 1.0L;
        if (activation > std::numeric_limits<uint32_t>::max()) {
            throw std::overflow_error("Droplet spawn schedule exceeds uint32_t tick range");
        }
        DropletWork& item = result[index];
        item.x = minimum + unitFloat() * (maximumX - minimum);
        item.y = minimum + unitFloat() * (maximumY - minimum);
        item.spawnStep = static_cast<uint32_t>(std::max(activation, 0.0L));
    }
    return result;
}

RunResult runDeterministicCpuReference(
    uint32_t width,
    uint32_t height,
    std::span<const float> initialHeights,
    std::span<const DropletWork> work,
    const Parameters& parameters,
    uint32_t stepCount)
{
    validateInputs(width, height, initialHeights, work, parameters, stepCount);
    const auto start = std::chrono::steady_clock::now();

    RunResult result;
    result.heights.assign(initialHeights.begin(), initialHeights.end());
    result.droplets.resize(work.size());
    GpuDiagnostics diagnostics{};

    const auto computeStart = std::chrono::steady_clock::now();
    for (uint32_t tick = 0; tick < stepCount; ++tick) {
        for (size_t index = 0; index < work.size(); ++index) {
            DropletResult& drop = result.droplets[index];
            if (drop.started == 0 && tick >= work[index].spawnStep) {
                drop.x = work[index].x;
                drop.y = work[index].y;
                drop.speed = parameters.initialSpeed;
                drop.water = parameters.initialWater;
                drop.alive = 1;
                drop.started = 1;
                ++diagnostics.totalActivated;
            }
            if (drop.alive != 0) {
                advanceCpu(result.heights, width, height, drop, parameters, diagnostics);
            }
        }
    }
    result.cpuComputeMilliseconds = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - computeStart).count();

    result.diagnostics = publicDiagnostics(diagnostics);
    result.solidMassError = calculateMassError(initialHeights, result.heights, result.droplets);
    result.wallMilliseconds = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();
    validateOutputs(result);
    return result;
}

struct DeterministicGpuErosionRunner::Impl {
    explicit Impl(Context suppliedContext, const std::filesystem::path& shaderPath)
        : context(suppliedContext)
    {
        if (context.physicalDevice == VK_NULL_HANDLE
            || context.device == VK_NULL_HANDLE
            || context.computeQueue == VK_NULL_HANDLE) {
            throw std::invalid_argument("GPU erosion context contains null Vulkan handles");
        }

        try {
            vkGetPhysicalDeviceMemoryProperties(context.physicalDevice, &memoryProperties);
            vkGetPhysicalDeviceProperties(context.physicalDevice, &physicalProperties);
            if (physicalProperties.limits.maxPushConstantsSize < sizeof(PushConstants)) {
                throw std::runtime_error("Vulkan device does not provide enough push-constant storage");
            }

            uint32_t queueFamilyCount = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(context.physicalDevice, &queueFamilyCount, nullptr);
            std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
            vkGetPhysicalDeviceQueueFamilyProperties(
                context.physicalDevice, &queueFamilyCount, queueFamilies.data());
            if (context.computeQueueFamily >= queueFamilyCount
                || (queueFamilies[context.computeQueueFamily].queueFlags & VK_QUEUE_COMPUTE_BIT) == 0) {
                throw std::invalid_argument("GPU erosion queue family is not compute-capable");
            }
            timestampValidBits = queueFamilies[context.computeQueueFamily].timestampValidBits;

            createDescriptors();
            createPipeline(shaderPath);
            createCommands();
            createTimingResources();
        } catch (...) {
            destroy();
            throw;
        }
    }

    ~Impl()
    {
        destroy();
    }

    void createDescriptors()
    {
        std::array<VkDescriptorSetLayoutBinding, 4> bindings{};
        for (uint32_t bindingIndex = 0; bindingIndex < bindings.size(); ++bindingIndex) {
            bindings[bindingIndex].binding = bindingIndex;
            bindings[bindingIndex].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            bindings[bindingIndex].descriptorCount = 1;
            bindings[bindingIndex].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
        }
        VkDescriptorSetLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
        layoutInfo.pBindings = bindings.data();
        checkVulkan(vkCreateDescriptorSetLayout(
            context.device, &layoutInfo, nullptr, &descriptorSetLayout),
            "vkCreateDescriptorSetLayout");

        VkDescriptorPoolSize poolSize{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 4};
        VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        poolInfo.maxSets = 1;
        poolInfo.poolSizeCount = 1;
        poolInfo.pPoolSizes = &poolSize;
        checkVulkan(vkCreateDescriptorPool(
            context.device, &poolInfo, nullptr, &descriptorPool),
            "vkCreateDescriptorPool");

        VkDescriptorSetAllocateInfo allocationInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocationInfo.descriptorPool = descriptorPool;
        allocationInfo.descriptorSetCount = 1;
        allocationInfo.pSetLayouts = &descriptorSetLayout;
        checkVulkan(vkAllocateDescriptorSets(
            context.device, &allocationInfo, &descriptorSet),
            "vkAllocateDescriptorSets");
    }

    void createPipeline(const std::filesystem::path& shaderPath)
    {
        VkPushConstantRange pushRange{};
        pushRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
        pushRange.offset = 0;
        pushRange.size = sizeof(PushConstants);

        VkPipelineLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        layoutInfo.setLayoutCount = 1;
        layoutInfo.pSetLayouts = &descriptorSetLayout;
        layoutInfo.pushConstantRangeCount = 1;
        layoutInfo.pPushConstantRanges = &pushRange;
        checkVulkan(vkCreatePipelineLayout(
            context.device, &layoutInfo, nullptr, &pipelineLayout),
            "vkCreatePipelineLayout");

        const std::vector<uint32_t> spirv = readSpirv(shaderPath);
        VkShaderModuleCreateInfo shaderInfo{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        shaderInfo.codeSize = spirv.size() * sizeof(uint32_t);
        shaderInfo.pCode = spirv.data();
        VkShaderModule shaderModule = VK_NULL_HANDLE;
        checkVulkan(vkCreateShaderModule(
            context.device, &shaderInfo, nullptr, &shaderModule),
            "vkCreateShaderModule");
        try {
            VkPipelineShaderStageCreateInfo stageInfo{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
            stageInfo.stage = VK_SHADER_STAGE_COMPUTE_BIT;
            stageInfo.module = shaderModule;
            stageInfo.pName = "main";

            VkComputePipelineCreateInfo pipelineInfo{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
            pipelineInfo.stage = stageInfo;
            pipelineInfo.layout = pipelineLayout;
            checkVulkan(vkCreateComputePipelines(
                context.device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline),
                "vkCreateComputePipelines");
        } catch (...) {
            vkDestroyShaderModule(context.device, shaderModule, nullptr);
            throw;
        }
        vkDestroyShaderModule(context.device, shaderModule, nullptr);
    }

    void createCommands()
    {
        VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        poolInfo.queueFamilyIndex = context.computeQueueFamily;
        checkVulkan(vkCreateCommandPool(
            context.device, &poolInfo, nullptr, &commandPool),
            "vkCreateCommandPool");

        VkCommandBufferAllocateInfo allocationInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        allocationInfo.commandPool = commandPool;
        allocationInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocationInfo.commandBufferCount = 1;
        checkVulkan(vkAllocateCommandBuffers(
            context.device, &allocationInfo, &commandBuffer),
            "vkAllocateCommandBuffers");

        VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        checkVulkan(vkCreateFence(context.device, &fenceInfo, nullptr, &fence), "vkCreateFence");
    }

    void createTimingResources()
    {
        timingAvailable = timestampValidBits != 0 && physicalProperties.limits.timestampPeriod > 0.0f;
        if (!timingAvailable) {
            return;
        }
        VkQueryPoolCreateInfo queryInfo{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        queryInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
        queryInfo.queryCount = 2;
        const VkResult result = vkCreateQueryPool(context.device, &queryInfo, nullptr, &queryPool);
        if (result != VK_SUCCESS) {
            queryPool = VK_NULL_HANDLE;
            timingAvailable = false;
        }
    }

    void destroy() noexcept
    {
        if (context.device == VK_NULL_HANDLE) {
            return;
        }
        if (queryPool != VK_NULL_HANDLE) {
            vkDestroyQueryPool(context.device, queryPool, nullptr);
        }
        if (fence != VK_NULL_HANDLE) {
            vkDestroyFence(context.device, fence, nullptr);
        }
        if (commandPool != VK_NULL_HANDLE) {
            vkDestroyCommandPool(context.device, commandPool, nullptr);
        }
        if (pipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(context.device, pipeline, nullptr);
        }
        if (pipelineLayout != VK_NULL_HANDLE) {
            vkDestroyPipelineLayout(context.device, pipelineLayout, nullptr);
        }
        if (descriptorPool != VK_NULL_HANDLE) {
            vkDestroyDescriptorPool(context.device, descriptorPool, nullptr);
        }
        if (descriptorSetLayout != VK_NULL_HANDLE) {
            vkDestroyDescriptorSetLayout(context.device, descriptorSetLayout, nullptr);
        }
        queryPool = VK_NULL_HANDLE;
        fence = VK_NULL_HANDLE;
        commandPool = VK_NULL_HANDLE;
        commandBuffer = VK_NULL_HANDLE;
        pipeline = VK_NULL_HANDLE;
        pipelineLayout = VK_NULL_HANDLE;
        descriptorPool = VK_NULL_HANDLE;
        descriptorSet = VK_NULL_HANDLE;
        descriptorSetLayout = VK_NULL_HANDLE;
        context.device = VK_NULL_HANDLE;
    }

    Context context;
    VkPhysicalDeviceMemoryProperties memoryProperties{};
    VkPhysicalDeviceProperties physicalProperties{};
    VkDescriptorSetLayout descriptorSetLayout{VK_NULL_HANDLE};
    VkDescriptorPool descriptorPool{VK_NULL_HANDLE};
    VkDescriptorSet descriptorSet{VK_NULL_HANDLE};
    VkPipelineLayout pipelineLayout{VK_NULL_HANDLE};
    VkPipeline pipeline{VK_NULL_HANDLE};
    VkCommandPool commandPool{VK_NULL_HANDLE};
    VkCommandBuffer commandBuffer{VK_NULL_HANDLE};
    VkFence fence{VK_NULL_HANDLE};
    VkQueryPool queryPool{VK_NULL_HANDLE};
    uint32_t timestampValidBits{};
    bool timingAvailable{};
    bool running{};
};

DeterministicGpuErosionRunner::DeterministicGpuErosionRunner(
    Context context,
    const std::filesystem::path& computeShaderSpirv)
    : _impl(std::make_unique<Impl>(context, computeShaderSpirv))
{
}

DeterministicGpuErosionRunner::~DeterministicGpuErosionRunner() = default;
DeterministicGpuErosionRunner::DeterministicGpuErosionRunner(
    DeterministicGpuErosionRunner&&) noexcept = default;
DeterministicGpuErosionRunner& DeterministicGpuErosionRunner::operator=(
    DeterministicGpuErosionRunner&&) noexcept = default;

bool DeterministicGpuErosionRunner::timestampTimingAvailable() const noexcept
{
    return _impl && _impl->timingAvailable;
}

RunResult DeterministicGpuErosionRunner::run(
    uint32_t width,
    uint32_t height,
    std::span<const float> initialHeights,
    std::span<const DropletWork> work,
    const Parameters& parameters,
    uint32_t stepCount)
{
    if (!_impl) {
        throw std::logic_error("GPU erosion runner has been moved from");
    }
    if (_impl->running) {
        throw std::logic_error("GPU erosion runner does not support concurrent run calls");
    }
    struct RunningGuard {
        bool& running;
        explicit RunningGuard(bool& value) : running(value) { running = true; }
        ~RunningGuard() { running = false; }
    } runningGuard(_impl->running);

    validateInputs(width, height, initialHeights, work, parameters, stepCount);
    const auto wallStart = std::chrono::steady_clock::now();
    const size_t cellCount = initialHeights.size();
    const size_t storageWorkCount = std::max<size_t>(work.size(), 1);

    const VkDeviceSize heightBytes = checkedBytes(cellCount, sizeof(float));
    const VkDeviceSize workBytes = checkedBytes(storageWorkCount, sizeof(DropletWork));
    const VkDeviceSize stateBytes = checkedBytes(storageWorkCount, sizeof(DropletResult));
    const VkDeviceSize diagnosticsBytes = sizeof(GpuDiagnostics);
    const VkDeviceSize maximumStorageRange = _impl->physicalProperties.limits.maxStorageBufferRange;
    if (heightBytes > maximumStorageRange || workBytes > maximumStorageRange
        || stateBytes > maximumStorageRange || diagnosticsBytes > maximumStorageRange) {
        throw std::invalid_argument("GPU erosion workload exceeds maxStorageBufferRange");
    }

    const VkBufferUsageFlags storageUsage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT
        | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    OwnedBuffer heightBuffer = createBuffer(
        _impl->context.device, _impl->memoryProperties, heightBytes, storageUsage,
        0, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, false);
    OwnedBuffer workBuffer = createBuffer(
        _impl->context.device, _impl->memoryProperties, workBytes, storageUsage,
        0, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, false);
    OwnedBuffer stateBuffer = createBuffer(
        _impl->context.device, _impl->memoryProperties, stateBytes, storageUsage,
        0, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, false);
    OwnedBuffer diagnosticsBuffer = createBuffer(
        _impl->context.device, _impl->memoryProperties, diagnosticsBytes, storageUsage,
        0, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, false);

    const VkDeviceSize uploadHeightOffset = 0;
    const VkDeviceSize uploadWorkOffset = alignUp(uploadHeightOffset + heightBytes, 16);
    const VkDeviceSize uploadStateOffset = alignUp(uploadWorkOffset + workBytes, 16);
    const VkDeviceSize uploadDiagnosticsOffset = alignUp(uploadStateOffset + stateBytes, 16);
    const VkDeviceSize uploadBytes = uploadDiagnosticsOffset + diagnosticsBytes;

    const VkDeviceSize readbackHeightOffset = 0;
    const VkDeviceSize readbackStateOffset = alignUp(readbackHeightOffset + heightBytes, 16);
    const VkDeviceSize readbackDiagnosticsOffset = alignUp(readbackStateOffset + stateBytes, 16);
    const VkDeviceSize readbackBytes = readbackDiagnosticsOffset + diagnosticsBytes;

    OwnedBuffer uploadBuffer = createBuffer(
        _impl->context.device, _impl->memoryProperties, uploadBytes,
        VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, true);
    OwnedBuffer readbackBuffer = createBuffer(
        _impl->context.device, _impl->memoryProperties, readbackBytes,
        VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, true);

    std::memset(uploadBuffer.mapped, 0, static_cast<size_t>(uploadBytes));
    std::memcpy(static_cast<std::byte*>(uploadBuffer.mapped) + uploadHeightOffset,
        initialHeights.data(), static_cast<size_t>(heightBytes));
    if (!work.empty()) {
        std::memcpy(static_cast<std::byte*>(uploadBuffer.mapped) + uploadWorkOffset,
            work.data(), work.size_bytes());
    }
    flushMapped(uploadBuffer);

    const std::array<VkDescriptorBufferInfo, 4> bufferInfos {{
        {heightBuffer.buffer, 0, heightBytes},
        {workBuffer.buffer, 0, workBytes},
        {stateBuffer.buffer, 0, stateBytes},
        {diagnosticsBuffer.buffer, 0, diagnosticsBytes},
    }};
    std::array<VkWriteDescriptorSet, 4> writes{};
    for (uint32_t index = 0; index < writes.size(); ++index) {
        writes[index].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[index].dstSet = _impl->descriptorSet;
        writes[index].dstBinding = index;
        writes[index].descriptorCount = 1;
        writes[index].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        writes[index].pBufferInfo = &bufferInfos[index];
    }
    vkUpdateDescriptorSets(
        _impl->context.device, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);

    checkVulkan(vkResetFences(_impl->context.device, 1, &_impl->fence), "vkResetFences");
    checkVulkan(vkResetCommandBuffer(_impl->commandBuffer, 0), "vkResetCommandBuffer");
    VkCommandBufferBeginInfo beginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    checkVulkan(vkBeginCommandBuffer(_impl->commandBuffer, &beginInfo), "vkBeginCommandBuffer");

    const std::array<VkBufferCopy, 4> uploadCopies {{
        {uploadHeightOffset, 0, heightBytes},
        {uploadWorkOffset, 0, workBytes},
        {uploadStateOffset, 0, stateBytes},
        {uploadDiagnosticsOffset, 0, diagnosticsBytes},
    }};
    const std::array<VkBuffer, 4> deviceBuffers {{
        heightBuffer.buffer, workBuffer.buffer, stateBuffer.buffer, diagnosticsBuffer.buffer,
    }};
    for (size_t index = 0; index < uploadCopies.size(); ++index) {
        vkCmdCopyBuffer(
            _impl->commandBuffer, uploadBuffer.buffer, deviceBuffers[index], 1, &uploadCopies[index]);
    }

    std::array<VkBufferMemoryBarrier, 4> transferToCompute{};
    for (size_t index = 0; index < transferToCompute.size(); ++index) {
        VkBufferMemoryBarrier& barrier = transferToCompute[index];
        barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.buffer = deviceBuffers[index];
        barrier.offset = 0;
        barrier.size = VK_WHOLE_SIZE;
    }
    vkCmdPipelineBarrier(
        _impl->commandBuffer,
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
        0, 0, nullptr,
        static_cast<uint32_t>(transferToCompute.size()), transferToCompute.data(),
        0, nullptr);

    if (_impl->timingAvailable) {
        vkCmdResetQueryPool(_impl->commandBuffer, _impl->queryPool, 0, 2);
        vkCmdWriteTimestamp(
            _impl->commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, _impl->queryPool, 0);
    }

    vkCmdBindPipeline(_impl->commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, _impl->pipeline);
    vkCmdBindDescriptorSets(
        _impl->commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, _impl->pipelineLayout,
        0, 1, &_impl->descriptorSet, 0, nullptr);

    PushConstants constants = makePushConstants(
        width, height, static_cast<uint32_t>(work.size()), parameters);
    VkMemoryBarrier interTickBarrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    interTickBarrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    interTickBarrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
    for (uint32_t tick = 0; tick < stepCount; ++tick) {
        constants.tick = tick;
        vkCmdPushConstants(
            _impl->commandBuffer, _impl->pipelineLayout, VK_SHADER_STAGE_COMPUTE_BIT,
            0, sizeof(constants), &constants);
        vkCmdDispatch(_impl->commandBuffer, 1, 1, 1);
        if (tick + 1 < stepCount) {
            vkCmdPipelineBarrier(
                _impl->commandBuffer,
                VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                0, 1, &interTickBarrier, 0, nullptr, 0, nullptr);
        }
    }

    if (_impl->timingAvailable) {
        vkCmdWriteTimestamp(
            _impl->commandBuffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, _impl->queryPool, 1);
    }

    std::array<VkBufferMemoryBarrier, 3> computeToTransfer{};
    const std::array<VkBuffer, 3> readableBuffers {{
        heightBuffer.buffer, stateBuffer.buffer, diagnosticsBuffer.buffer,
    }};
    for (size_t index = 0; index < computeToTransfer.size(); ++index) {
        VkBufferMemoryBarrier& barrier = computeToTransfer[index];
        barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
        barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.buffer = readableBuffers[index];
        barrier.offset = 0;
        barrier.size = VK_WHOLE_SIZE;
    }
    vkCmdPipelineBarrier(
        _impl->commandBuffer,
        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        0, 0, nullptr,
        static_cast<uint32_t>(computeToTransfer.size()), computeToTransfer.data(),
        0, nullptr);

    const std::array<VkBufferCopy, 3> readbackCopies {{
        {0, readbackHeightOffset, heightBytes},
        {0, readbackStateOffset, stateBytes},
        {0, readbackDiagnosticsOffset, diagnosticsBytes},
    }};
    for (size_t index = 0; index < readbackCopies.size(); ++index) {
        vkCmdCopyBuffer(
            _impl->commandBuffer, readableBuffers[index], readbackBuffer.buffer,
            1, &readbackCopies[index]);
    }
    checkVulkan(vkEndCommandBuffer(_impl->commandBuffer), "vkEndCommandBuffer");

    VkSubmitInfo submitInfo{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &_impl->commandBuffer;
    checkVulkan(vkQueueSubmit(
        _impl->context.computeQueue, 1, &submitInfo, _impl->fence),
        "vkQueueSubmit");
    checkVulkan(vkWaitForFences(
        _impl->context.device, 1, &_impl->fence, VK_TRUE,
        std::numeric_limits<uint64_t>::max()),
        "vkWaitForFences");

    double gpuMilliseconds = 0.0;
    bool timingValid = false;
    if (_impl->timingAvailable) {
        std::array<uint64_t, 2> timestamps{};
        const VkResult queryResult = vkGetQueryPoolResults(
            _impl->context.device, _impl->queryPool, 0, 2,
            sizeof(timestamps), timestamps.data(), sizeof(uint64_t),
            VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);
        if (queryResult == VK_SUCCESS) {
            uint64_t delta = timestamps[1] - timestamps[0];
            if (_impl->timestampValidBits < 64) {
                delta &= (uint64_t{1} << _impl->timestampValidBits) - 1u;
            }
            gpuMilliseconds = static_cast<double>(delta)
                * _impl->physicalProperties.limits.timestampPeriod / 1.0e6;
            timingValid = true;
        }
    }

    invalidateMapped(readbackBuffer);
    RunResult result;
    result.heights.resize(cellCount);
    result.droplets.resize(work.size());
    std::memcpy(result.heights.data(),
        static_cast<const std::byte*>(readbackBuffer.mapped) + readbackHeightOffset,
        static_cast<size_t>(heightBytes));
    if (!work.empty()) {
        std::memcpy(result.droplets.data(),
            static_cast<const std::byte*>(readbackBuffer.mapped) + readbackStateOffset,
            work.size() * sizeof(DropletResult));
    }
    GpuDiagnostics diagnostics{};
    std::memcpy(&diagnostics,
        static_cast<const std::byte*>(readbackBuffer.mapped) + readbackDiagnosticsOffset,
        sizeof(diagnostics));
    result.diagnostics = publicDiagnostics(diagnostics);
    result.solidMassError = calculateMassError(initialHeights, result.heights, result.droplets);
    result.gpuComputeMilliseconds = gpuMilliseconds;
    result.gpuTimingValid = timingValid;
    result.wallMilliseconds = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - wallStart).count();
    validateOutputs(result);
    return result;
}

} // namespace gpu_erosion

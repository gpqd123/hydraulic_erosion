#include "gpu_erosion.h"

#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <mutex>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct Options {
    uint32_t width = 64;
    uint32_t height = 64;
    uint32_t droplets = 64;
    uint32_t steps = 120;
    uint32_t repetitions = 5;
    uint32_t warmup = 1;
    uint32_t seed = 1;
    std::filesystem::path csvPath;
    std::filesystem::path fieldCsvPath;
    std::filesystem::path shaderPath;
    bool verify{};
    bool validation{};
};

struct ValidationMessages {
    std::atomic_uint32_t errors{};
    std::atomic_uint32_t warnings{};
    std::mutex outputMutex;
};

struct VulkanContext {
    VkInstance instance{VK_NULL_HANDLE};
    VkDebugUtilsMessengerEXT debugMessenger{VK_NULL_HANDLE};
    VkPhysicalDevice physicalDevice{VK_NULL_HANDLE};
    VkDevice device{VK_NULL_HANDLE};
    VkQueue queue{VK_NULL_HANDLE};
    uint32_t queueFamily{};
    std::string deviceName;

    VulkanContext() = default;
    VulkanContext(const VulkanContext&) = delete;
    VulkanContext& operator=(const VulkanContext&) = delete;

    ~VulkanContext()
    {
        if (device != VK_NULL_HANDLE) {
            vkDeviceWaitIdle(device);
            vkDestroyDevice(device, nullptr);
        }
        if (debugMessenger != VK_NULL_HANDLE && instance != VK_NULL_HANDLE) {
            const auto destroyDebugMessenger = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
                vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));
            if (destroyDebugMessenger != nullptr) {
                destroyDebugMessenger(instance, debugMessenger, nullptr);
            }
        }
        if (instance != VK_NULL_HANDLE) {
            vkDestroyInstance(instance, nullptr);
        }
    }
};

struct Comparison {
    double heightRmse{};
    double heightMaximumDifference{};
    double maximumGpuTerrainChange{};
};

struct Measurement {
    double cpuKernelMilliseconds{};
    double cpuEndToEndMilliseconds{};
    double gpuKernelMilliseconds{};
    double gpuEndToEndMilliseconds{};
    double kernelSpeedup{};
    double endToEndSpeedup{};
    double heightRmse{};
    double heightMaximumDifference{};
    double cpuMassError{};
    double gpuMassError{};
    uint64_t cpuHeightHash{};
    uint64_t cpuDropletHash{};
    uint64_t gpuHeightHash{};
    uint64_t gpuDropletHash{};
    bool gpuTimingValid{};
};

struct OutputHashes {
    uint64_t heights{};
    uint64_t droplets{};

    bool operator==(const OutputHashes&) const = default;
};

const char* validationSeverityName(VkDebugUtilsMessageSeverityFlagBitsEXT severity)
{
    if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0) return "error";
    if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0) return "warning";
    if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT) != 0) return "info";
    return "verbose";
}

std::string validationTypeName(VkDebugUtilsMessageTypeFlagsEXT types)
{
    std::string result;
    const auto append = [&](std::string_view name) {
        if (!result.empty()) result += '|';
        result += name;
    };
    if ((types & VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT) != 0) append("general");
    if ((types & VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT) != 0) append("validation");
    if ((types & VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT) != 0) append("performance");
    return result.empty() ? "unknown" : result;
}

VKAPI_ATTR VkBool32 VKAPI_CALL validationCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT types,
    const VkDebugUtilsMessengerCallbackDataEXT* callbackData,
    void* userData)
{
    auto* messages = static_cast<ValidationMessages*>(userData);
    if (messages != nullptr) {
        if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0) {
            messages->errors.fetch_add(1, std::memory_order_relaxed);
        } else if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0) {
            messages->warnings.fetch_add(1, std::memory_order_relaxed);
        }

        std::lock_guard lock(messages->outputMutex);
        std::cerr << "[Vulkan validation][" << validationSeverityName(severity) << "]["
                  << validationTypeName(types) << "]";
        if (callbackData != nullptr && callbackData->pMessageIdName != nullptr) {
            std::cerr << '[' << callbackData->pMessageIdName << ']';
        }
        if (callbackData != nullptr) {
            std::cerr << " (" << callbackData->messageIdNumber << ") "
                      << (callbackData->pMessage != nullptr ? callbackData->pMessage : "<no message>");
        }
        std::cerr << '\n';
    }
    return VK_FALSE;
}

VkDebugUtilsMessengerCreateInfoEXT makeDebugMessengerInfo(ValidationMessages& messages)
{
    VkDebugUtilsMessengerCreateInfoEXT info{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
    info.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT
        | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT
        | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT
        | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    info.pfnUserCallback = validationCallback;
    info.pUserData = &messages;
    return info;
}

[[noreturn]] void usageError(const std::string& message)
{
    throw std::invalid_argument(message + " (use --help for usage)");
}

uint32_t parsePositiveUint(std::string_view text, const char* option, bool allowZero = false)
{
    size_t consumed = 0;
    unsigned long long value = 0;
    try {
        value = std::stoull(std::string(text), &consumed, 10);
    } catch (...) {
        usageError(std::string(option) + " expects an integer");
    }
    if (consumed != text.size() || value > std::numeric_limits<uint32_t>::max()
        || (!allowZero && value == 0)) {
        usageError(std::string(option) + " is outside the supported range");
    }
    return static_cast<uint32_t>(value);
}

void printUsage()
{
    std::cout
        << "Deterministic GPU hydraulic-erosion benchmark\n\n"
        << "Options:\n"
        << "  --size N          Set square terrain size (default 64)\n"
        << "  --width N         Set terrain width\n"
        << "  --height N        Set terrain height\n"
        << "  --droplets N      Pre-generated droplet count (default 64)\n"
        << "  --steps N         Fixed simulation ticks (default 120)\n"
        << "  --repetitions N   Measured repetitions (default 5)\n"
        << "  --warmup N        Discarded warm-up repetitions (default 1)\n"
        << "  --seed N          Work-stream seed (default 1)\n"
        << "  --csv PATH        Write one row per measured repetition\n"
        << "  --field-csv PATH  Write final per-cell CPU/GPU values after timing\n"
        << "  --shader PATH     erosion_deterministic.comp.spv path\n"
        << "  --verify          Fail on numerical/timing/inert-output violations\n"
        << "  --validation      Enable Khronos validation and count warnings/errors\n"
        << "  --help             Show this message\n\n"
        << "GPU kernel time is a Vulkan timestamp around compute dispatches only.\n"
        << "GPU end-to-end time additionally includes allocation, upload, submit, wait, and readback.\n"
        << "Do not use --validation for performance measurements.\n"
        << "CSV output hashes use FNV-1a-64 over field-order 32-bit values serialized\n"
        << "least-significant byte first; floats contribute their exact bit patterns.\n";
}

Options parseOptions(int argc, char** argv)
{
    Options options;
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument(argv[index]);
        const auto valueAfter = [&](const char* option) -> std::string_view {
            if (++index >= argc) usageError(std::string(option) + " requires a value");
            return argv[index];
        };
        if (argument == "--help") {
            printUsage();
            std::exit(0);
        } else if (argument == "--size") {
            options.width = options.height = parsePositiveUint(valueAfter("--size"), "--size");
        } else if (argument == "--width") {
            options.width = parsePositiveUint(valueAfter("--width"), "--width");
        } else if (argument == "--height") {
            options.height = parsePositiveUint(valueAfter("--height"), "--height");
        } else if (argument == "--droplets") {
            options.droplets = parsePositiveUint(valueAfter("--droplets"), "--droplets");
        } else if (argument == "--steps") {
            options.steps = parsePositiveUint(valueAfter("--steps"), "--steps");
        } else if (argument == "--repetitions") {
            options.repetitions = parsePositiveUint(valueAfter("--repetitions"), "--repetitions");
        } else if (argument == "--warmup") {
            options.warmup = parsePositiveUint(valueAfter("--warmup"), "--warmup", true);
        } else if (argument == "--seed") {
            options.seed = parsePositiveUint(valueAfter("--seed"), "--seed", true);
        } else if (argument == "--csv") {
            options.csvPath = valueAfter("--csv");
        } else if (argument == "--field-csv") {
            options.fieldCsvPath = valueAfter("--field-csv");
        } else if (argument == "--shader") {
            options.shaderPath = valueAfter("--shader");
        } else if (argument == "--verify") {
            options.verify = true;
        } else if (argument == "--validation") {
            options.validation = true;
        } else {
            usageError("Unknown option: " + std::string(argument));
        }
    }
    if (options.width < 4 || options.height < 4) {
        usageError("Terrain dimensions must be at least 4");
    }
    return options;
}

void checkVulkan(VkResult result, const char* operation)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::string(operation) + " failed with VkResult "
            + std::to_string(static_cast<int>(result)));
    }
}

std::vector<VkLayerProperties> enumerateInstanceLayers()
{
    for (;;) {
        uint32_t count = 0;
        checkVulkan(vkEnumerateInstanceLayerProperties(&count, nullptr),
            "vkEnumerateInstanceLayerProperties(count)");
        std::vector<VkLayerProperties> properties(count);
        const VkResult result = vkEnumerateInstanceLayerProperties(&count, properties.data());
        if (result == VK_SUCCESS) {
            properties.resize(count);
            return properties;
        }
        if (result != VK_INCOMPLETE) {
            checkVulkan(result, "vkEnumerateInstanceLayerProperties");
        }
    }
}

std::vector<VkExtensionProperties> enumerateInstanceExtensions()
{
    for (;;) {
        uint32_t count = 0;
        checkVulkan(vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr),
            "vkEnumerateInstanceExtensionProperties(count)");
        std::vector<VkExtensionProperties> properties(count);
        const VkResult result = vkEnumerateInstanceExtensionProperties(
            nullptr, &count, properties.data());
        if (result == VK_SUCCESS) {
            properties.resize(count);
            return properties;
        }
        if (result != VK_INCOMPLETE) {
            checkVulkan(result, "vkEnumerateInstanceExtensionProperties");
        }
    }
}

bool validationLayerAvailable()
{
    const std::vector<VkLayerProperties> layers = enumerateInstanceLayers();
    return std::any_of(layers.begin(), layers.end(), [](const VkLayerProperties& layer) {
        return std::string_view(layer.layerName) == "VK_LAYER_KHRONOS_validation";
    });
}

bool debugUtilsAvailable()
{
    const std::vector<VkExtensionProperties> extensions = enumerateInstanceExtensions();
    return std::any_of(extensions.begin(), extensions.end(), [](const VkExtensionProperties& extension) {
        return std::string_view(extension.extensionName) == VK_EXT_DEBUG_UTILS_EXTENSION_NAME;
    });
}

void initializeVulkan(
    VulkanContext& context,
    bool enableValidation,
    ValidationMessages& validationMessages)
{
    uint32_t loaderVersion = VK_API_VERSION_1_0;
    if (vkEnumerateInstanceVersion != nullptr) {
        checkVulkan(vkEnumerateInstanceVersion(&loaderVersion), "vkEnumerateInstanceVersion");
    }
    if (loaderVersion < VK_API_VERSION_1_3) {
        throw std::runtime_error("The headless GPU benchmark requires Vulkan 1.3 or newer");
    }

    VkApplicationInfo applicationInfo{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    applicationInfo.pApplicationName = "Deterministic hydraulic erosion benchmark";
    applicationInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    applicationInfo.pEngineName = "none";
    // The project compiles erosion_deterministic.comp for Vulkan 1.3 / SPIR-V 1.6.
    applicationInfo.apiVersion = VK_API_VERSION_1_3;

    const std::array<const char*, 1> validationLayers {{"VK_LAYER_KHRONOS_validation"}};
    const std::array<const char*, 1> validationExtensions {{VK_EXT_DEBUG_UTILS_EXTENSION_NAME}};
    VkDebugUtilsMessengerCreateInfoEXT debugMessengerInfo{};
    if (enableValidation) {
        if (!validationLayerAvailable()) {
            throw std::runtime_error(
                "--validation requested, but VK_LAYER_KHRONOS_validation is unavailable; "
                "install/enable the Vulkan SDK validation layers");
        }
        if (!debugUtilsAvailable()) {
            throw std::runtime_error(
                "--validation requested, but VK_EXT_debug_utils is unavailable from the Vulkan loader");
        }
        debugMessengerInfo = makeDebugMessengerInfo(validationMessages);
    }

    VkInstanceCreateInfo instanceInfo{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    instanceInfo.pApplicationInfo = &applicationInfo;
    if (enableValidation) {
        instanceInfo.enabledLayerCount = static_cast<uint32_t>(validationLayers.size());
        instanceInfo.ppEnabledLayerNames = validationLayers.data();
        instanceInfo.enabledExtensionCount = static_cast<uint32_t>(validationExtensions.size());
        instanceInfo.ppEnabledExtensionNames = validationExtensions.data();
        // The pNext callback also receives messages generated during vkCreateInstance.
        instanceInfo.pNext = &debugMessengerInfo;
    }
    checkVulkan(vkCreateInstance(&instanceInfo, nullptr, &context.instance), "vkCreateInstance");

    if (enableValidation) {
        const auto createDebugMessenger = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(context.instance, "vkCreateDebugUtilsMessengerEXT"));
        if (createDebugMessenger == nullptr) {
            throw std::runtime_error(
                "VK_EXT_debug_utils was enabled but vkCreateDebugUtilsMessengerEXT is unavailable");
        }
        checkVulkan(createDebugMessenger(
            context.instance, &debugMessengerInfo, nullptr, &context.debugMessenger),
            "vkCreateDebugUtilsMessengerEXT");
        std::cerr << "Vulkan validation enabled: warnings and errors will be reported\n";
    }

    uint32_t physicalDeviceCount = 0;
    checkVulkan(vkEnumeratePhysicalDevices(
        context.instance, &physicalDeviceCount, nullptr), "vkEnumeratePhysicalDevices(count)");
    if (physicalDeviceCount == 0) {
        throw std::runtime_error("No Vulkan physical devices were found");
    }
    std::vector<VkPhysicalDevice> devices(physicalDeviceCount);
    checkVulkan(vkEnumeratePhysicalDevices(
        context.instance, &physicalDeviceCount, devices.data()), "vkEnumeratePhysicalDevices");

    int bestScore = std::numeric_limits<int>::min();
    for (VkPhysicalDevice candidate : devices) {
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(candidate, &properties);
        if (properties.apiVersion < VK_API_VERSION_1_3) {
            continue;
        }
        uint32_t familyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, nullptr);
        std::vector<VkQueueFamilyProperties> families(familyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, families.data());
        for (uint32_t family = 0; family < familyCount; ++family) {
            if ((families[family].queueFlags & VK_QUEUE_COMPUTE_BIT) == 0) {
                continue;
            }
            int score = 0;
            if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) score += 100;
            if ((families[family].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0) score += 20;
            if (families[family].timestampValidBits != 0) score += 10;
            if (score > bestScore) {
                bestScore = score;
                context.physicalDevice = candidate;
                context.queueFamily = family;
                context.deviceName = properties.deviceName;
            }
        }
    }
    if (context.physicalDevice == VK_NULL_HANDLE) {
        throw std::runtime_error("No Vulkan 1.3 compute-capable physical device was found");
    }

    const float priority = 1.0f;
    VkDeviceQueueCreateInfo queueInfo{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queueInfo.queueFamilyIndex = context.queueFamily;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &priority;
    VkDeviceCreateInfo deviceInfo{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    deviceInfo.queueCreateInfoCount = 1;
    deviceInfo.pQueueCreateInfos = &queueInfo;
    checkVulkan(vkCreateDevice(
        context.physicalDevice, &deviceInfo, nullptr, &context.device), "vkCreateDevice");
    vkGetDeviceQueue(context.device, context.queueFamily, 0, &context.queue);
}

std::filesystem::path resolveShaderPath(const Options& options)
{
    if (!options.shaderPath.empty()) {
        if (!std::filesystem::is_regular_file(options.shaderPath)) {
            throw std::runtime_error("Shader was not found: " + options.shaderPath.string());
        }
        return options.shaderPath;
    }
    const std::array<std::filesystem::path, 4> candidates {{
        "shaders/erosion_deterministic.comp.spv",
        "../shaders/erosion_deterministic.comp.spv",
        "../../shaders/erosion_deterministic.comp.spv",
        "../../../shaders/erosion_deterministic.comp.spv",
    }};
    for (const auto& candidate : candidates) {
        if (std::filesystem::is_regular_file(candidate)) return candidate;
    }
    throw std::runtime_error(
        "erosion_deterministic.comp.spv was not found; build the Shaders target or pass --shader");
}

std::vector<float> makeBenchmarkTerrain(uint32_t width, uint32_t height)
{
    std::vector<float> heights(static_cast<size_t>(width) * height);
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const float normalizedX = static_cast<float>(x) / static_cast<float>(width - 1);
            const float normalizedY = static_cast<float>(y) / static_cast<float>(height - 1);
            heights[static_cast<size_t>(y) * width + x]
                = 20.0f - 8.0f * normalizedX - 3.0f * normalizedY;
        }
    }
    return heights;
}

Comparison compareResults(
    std::span<const float> initialHeights,
    const gpu_erosion::RunResult& cpu,
    const gpu_erosion::RunResult& gpu)
{
    if (cpu.heights.size() != gpu.heights.size() || gpu.heights.size() != initialHeights.size()) {
        throw std::runtime_error("CPU/GPU result dimensions do not match");
    }
    double squaredError = 0.0;
    double maximumDifference = 0.0;
    double maximumChange = 0.0;
    for (size_t index = 0; index < gpu.heights.size(); ++index) {
        const double difference = static_cast<double>(gpu.heights[index]) - cpu.heights[index];
        squaredError += difference * difference;
        maximumDifference = std::max(maximumDifference, std::abs(difference));
        maximumChange = std::max(maximumChange,
            std::abs(static_cast<double>(gpu.heights[index]) - initialHeights[index]));
    }
    return Comparison {
        std::sqrt(squaredError / static_cast<double>(gpu.heights.size())),
        maximumDifference,
        maximumChange,
    };
}

class Fnv1a64 {
public:
    void addUint32(uint32_t value)
    {
        // Canonical little-endian byte order makes the hash independent of host endianness.
        for (uint32_t shift = 0; shift < 32; shift += 8) {
            _value ^= static_cast<uint8_t>((value >> shift) & 0xffu);
            _value *= 1099511628211ull;
        }
    }

    void addUint64(uint64_t value)
    {
        addUint32(static_cast<uint32_t>(value));
        addUint32(static_cast<uint32_t>(value >> 32u));
    }

    void addFloat(float value)
    {
        // Outputs are validated as finite; signed zero remains intentionally bit-distinct.
        addUint32(std::bit_cast<uint32_t>(value));
    }

    uint64_t value() const { return _value; }

private:
    uint64_t _value = 14695981039346656037ull;
};

uint64_t hashHeights(std::span<const float> heights)
{
    Fnv1a64 hash;
    hash.addUint64(static_cast<uint64_t>(heights.size()));
    for (float height : heights) hash.addFloat(height);
    return hash.value();
}

uint64_t hashDroplets(std::span<const gpu_erosion::DropletResult> droplets)
{
    Fnv1a64 hash;
    hash.addUint64(static_cast<uint64_t>(droplets.size()));
    for (const gpu_erosion::DropletResult& drop : droplets) {
        hash.addFloat(drop.x);
        hash.addFloat(drop.y);
        hash.addFloat(drop.directionX);
        hash.addFloat(drop.directionY);
        hash.addFloat(drop.speed);
        hash.addFloat(drop.water);
        hash.addFloat(drop.sediment);
        hash.addFloat(drop.outflow);
        hash.addUint32(drop.age);
        hash.addUint32(drop.alive);
        hash.addUint32(drop.started);
        hash.addUint32(drop.reserved);
    }
    return hash.value();
}

OutputHashes hashOutputs(const gpu_erosion::RunResult& result)
{
    return {hashHeights(result.heights), hashDroplets(result.droplets)};
}

std::string hashString(uint64_t value)
{
    std::ostringstream output;
    output << std::hex << std::setfill('0') << std::setw(16) << value;
    return output.str();
}

void verifyRepeatability(
    const OutputHashes& expected,
    const OutputHashes& actual,
    std::string_view backend)
{
    if (actual.heights != expected.heights) {
        throw std::runtime_error("Verification failed: " + std::string(backend)
            + " final-height hash changed across measured repetitions (expected "
            + hashString(expected.heights) + ", got " + hashString(actual.heights) + ')');
    }
    if (actual.droplets != expected.droplets) {
        throw std::runtime_error("Verification failed: " + std::string(backend)
            + " final-droplet hash changed across measured repetitions (expected "
            + hashString(expected.droplets) + ", got " + hashString(actual.droplets) + ')');
    }
}

double safeRatio(double numerator, double denominator)
{
    return denominator > 0.0 ? numerator / denominator
        : std::numeric_limits<double>::quiet_NaN();
}

void verifyMeasurement(
    std::span<const float> initialHeights,
    const gpu_erosion::RunResult& cpu,
    const gpu_erosion::RunResult& gpu,
    const Comparison& comparison)
{
    const double initialMass = std::accumulate(initialHeights.begin(), initialHeights.end(), 0.0);
    const double massTolerance = std::max(0.01, std::abs(initialMass) * 2.0e-7);
    if (!gpu.gpuTimingValid || gpu.gpuComputeMilliseconds <= 0.0) {
        throw std::runtime_error("Verification failed: valid non-zero GPU timestamp was not produced");
    }
    if (cpu.diagnostics.totalActivated == 0 || gpu.diagnostics.totalActivated == 0
        || cpu.diagnostics.totalSteps == 0 || gpu.diagnostics.totalSteps == 0
        || cpu.diagnostics.totalEroded <= 0.0f || gpu.diagnostics.totalEroded <= 0.0f
        || comparison.maximumGpuTerrainChange <= 1.0e-6) {
        throw std::runtime_error("Verification failed: compute workload did not change the terrain");
    }
    if (cpu.diagnostics.totalActivated != gpu.diagnostics.totalActivated
        || cpu.diagnostics.totalSteps != gpu.diagnostics.totalSteps) {
        throw std::runtime_error("Verification failed: CPU/GPU lifecycle counts differ");
    }
    if (comparison.heightRmse > 1.0e-3 || comparison.heightMaximumDifference > 1.0e-2) {
        throw std::runtime_error("Verification failed: CPU/GPU height-field error exceeds tolerance");
    }
    if (std::abs(cpu.solidMassError) > massTolerance
        || std::abs(gpu.solidMassError) > massTolerance) {
        throw std::runtime_error("Verification failed: solid mass error exceeds tolerance");
    }
}

double median(std::vector<double> values)
{
    std::sort(values.begin(), values.end());
    const size_t middle = values.size() / 2;
    return values.size() % 2 != 0
        ? values[middle]
        : (values[middle - 1] + values[middle]) * 0.5;
}

std::string csvString(std::string_view value)
{
    std::string escaped = "\"";
    for (char character : value) {
        if (character == '"') escaped += '"';
        escaped += character;
    }
    escaped += '"';
    return escaped;
}

void writeCsv(
    const std::filesystem::path& path,
    const Options& options,
    std::string_view deviceName,
    const gpu_erosion::Parameters& parameters,
    double fixedStepSeconds,
    double spawnRate,
    const std::vector<Measurement>& measurements)
{
    if (path.empty()) return;
    std::ofstream output(path);
    if (!output) throw std::runtime_error("Could not open CSV output: " + path.string());
    output << "device,width,height,droplets,steps,seed,repetition,"
           << "cpu_kernel_ms,cpu_end_to_end_ms,gpu_kernel_ms,gpu_end_to_end_ms,"
           << "kernel_speedup,end_to_end_speedup,height_rmse,height_max_abs_diff,"
           << "cpu_mass_error,gpu_mass_error,gpu_timing_valid,"
           << "fixed_step_seconds,spawn_rate,spawn_window_policy,"
           << "capacity_factor,erosion_rate,deposition_rate,evaporation_rate,erosion_radius,"
           << "direction_inertia,gravity,movement_scale,maximum_step,minimum_downhill_drop,"
           << "minimum_sediment_capacity,initial_water,initial_speed,maximum_lifetime,"
           << "output_hash_algorithm,cpu_height_hash,cpu_droplet_hash,"
           << "gpu_height_hash,gpu_droplet_hash\n";
    output << std::setprecision(std::numeric_limits<double>::max_digits10);
    for (size_t repetition = 0; repetition < measurements.size(); ++repetition) {
        const Measurement& value = measurements[repetition];
        output << csvString(deviceName) << ','
               << options.width << ',' << options.height << ',' << options.droplets << ','
               << options.steps << ',' << options.seed << ',' << repetition << ','
               << value.cpuKernelMilliseconds << ',' << value.cpuEndToEndMilliseconds << ','
               << value.gpuKernelMilliseconds << ',' << value.gpuEndToEndMilliseconds << ','
               << value.kernelSpeedup << ',' << value.endToEndSpeedup << ','
               << value.heightRmse << ',' << value.heightMaximumDifference << ','
               << value.cpuMassError << ',' << value.gpuMassError << ','
               << (value.gpuTimingValid ? 1 : 0) << ','
               << fixedStepSeconds << ',' << spawnRate << ','
               << csvString("first_half_of_requested_ticks_minimum_one_tick") << ','
               << parameters.capacityFactor << ',' << parameters.erosionRate << ','
               << parameters.depositionRate << ',' << parameters.evaporationRate << ','
               << parameters.erosionRadius << ',' << parameters.directionInertia << ','
               << parameters.gravity << ',' << parameters.movementScale << ','
               << parameters.maximumStep << ',' << parameters.minimumDownhillDrop << ','
               << parameters.minimumSedimentCapacity << ',' << parameters.initialWater << ','
               << parameters.initialSpeed << ',' << parameters.maximumLifetime << ','
               << csvString("fnv1a64_field_order_u32_little_endian_float_bits_v1") << ','
               << csvString(hashString(value.cpuHeightHash)) << ','
               << csvString(hashString(value.cpuDropletHash)) << ','
               << csvString(hashString(value.gpuHeightHash)) << ','
               << csvString(hashString(value.gpuDropletHash)) << '\n';
    }
}

void writeFieldCsv(
    const std::filesystem::path& path,
    uint32_t width,
    uint32_t height,
    std::span<const float> initialHeights,
    std::span<const float> cpuHeights,
    std::span<const float> gpuHeights)
{
    if (path.empty()) return;
    const uint64_t expectedSize = static_cast<uint64_t>(width) * height;
    if (initialHeights.size() != expectedSize
        || cpuHeights.size() != expectedSize
        || gpuHeights.size() != expectedSize) {
        throw std::runtime_error("Cannot write field CSV: height-field dimensions do not match");
    }

    std::ofstream output(path);
    if (!output) throw std::runtime_error("Could not open field CSV output: " + path.string());
    output << "x,y,initial_height,cpu_height,gpu_height,gpu_minus_cpu\n"
           << std::setprecision(std::numeric_limits<double>::max_digits10);
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const size_t index = static_cast<size_t>(y) * width + x;
            const double difference = static_cast<double>(gpuHeights[index]) - cpuHeights[index];
            output << x << ',' << y << ',' << initialHeights[index] << ','
                   << cpuHeights[index] << ',' << gpuHeights[index] << ','
                   << difference << '\n';
        }
    }
}

void printSummary(std::string_view deviceName, const std::vector<Measurement>& values)
{
    std::vector<double> cpuKernel;
    std::vector<double> cpuEndToEnd;
    std::vector<double> gpuKernel;
    std::vector<double> gpuEndToEnd;
    std::vector<double> kernelSpeedup;
    std::vector<double> endToEndSpeedup;
    for (const Measurement& value : values) {
        cpuKernel.push_back(value.cpuKernelMilliseconds);
        cpuEndToEnd.push_back(value.cpuEndToEndMilliseconds);
        if (value.gpuTimingValid) {
            gpuKernel.push_back(value.gpuKernelMilliseconds);
            kernelSpeedup.push_back(value.kernelSpeedup);
        }
        gpuEndToEnd.push_back(value.gpuEndToEndMilliseconds);
        endToEndSpeedup.push_back(value.endToEndSpeedup);
    }
    std::cout << std::fixed << std::setprecision(4)
              << "device: " << deviceName << '\n'
              << "median CPU kernel: " << median(cpuKernel) << " ms\n"
              << "median CPU end-to-end: " << median(cpuEndToEnd) << " ms\n";
    if (!gpuKernel.empty()) {
        std::cout << "median GPU kernel timestamp: " << median(gpuKernel) << " ms\n"
                  << "median kernel speedup (CPU/GPU): " << median(kernelSpeedup) << "x\n";
    } else {
        std::cout << "GPU kernel timestamp unavailable\n";
    }
    std::cout << "median GPU end-to-end: " << median(gpuEndToEnd) << " ms\n"
              << "median end-to-end speedup (CPU/GPU): " << median(endToEndSpeedup) << "x\n"
              << "last RMSE/max diff: " << values.back().heightRmse << " / "
              << values.back().heightMaximumDifference << '\n'
              << "last CPU/GPU mass error: " << values.back().cpuMassError << " / "
              << values.back().gpuMassError << '\n'
              << "last CPU height/droplet hashes: " << hashString(values.back().cpuHeightHash)
              << " / " << hashString(values.back().cpuDropletHash) << '\n'
              << "last GPU height/droplet hashes: " << hashString(values.back().gpuHeightHash)
              << " / " << hashString(values.back().gpuDropletHash) << '\n';
}

} // namespace

int main(int argc, char** argv)
{
    try {
        const Options options = parseOptions(argc, argv);
        const std::filesystem::path shaderPath = resolveShaderPath(options);
        ValidationMessages validationMessages;
        {
            VulkanContext vulkan;
            initializeVulkan(vulkan, options.validation, validationMessages);

            const std::vector<float> initialHeights = makeBenchmarkTerrain(options.width, options.height);
            constexpr double fixedStepSeconds = 1.0 / 60.0;
            const double spawnWindowSeconds = std::max(
                fixedStepSeconds, options.steps * fixedStepSeconds * 0.5);
            const double spawnRate = static_cast<double>(options.droplets) / spawnWindowSeconds;
            const std::vector<gpu_erosion::DropletWork> work = gpu_erosion::makeUniformDropletWork(
                options.width, options.height, options.droplets,
                spawnRate, fixedStepSeconds, options.seed);
            gpu_erosion::Parameters parameters;

            gpu_erosion::DeterministicGpuErosionRunner gpuRunner(
                {vulkan.physicalDevice, vulkan.device, vulkan.queue, vulkan.queueFamily}, shaderPath);

            for (uint32_t warmup = 0; warmup < options.warmup; ++warmup) {
                (void)gpu_erosion::runDeterministicCpuReference(
                    options.width, options.height, initialHeights, work, parameters, options.steps);
                (void)gpuRunner.run(
                    options.width, options.height, initialHeights, work, parameters, options.steps);
            }

            std::vector<Measurement> measurements;
            measurements.reserve(options.repetitions);
            std::vector<float> finalCpuHeights;
            std::vector<float> finalGpuHeights;
            OutputHashes referenceCpuHashes{};
            OutputHashes referenceGpuHashes{};
            bool haveReferenceHashes = false;
            for (uint32_t repetition = 0; repetition < options.repetitions; ++repetition) {
                const gpu_erosion::RunResult cpu = gpu_erosion::runDeterministicCpuReference(
                    options.width, options.height, initialHeights, work, parameters, options.steps);
                const gpu_erosion::RunResult gpu = gpuRunner.run(
                    options.width, options.height, initialHeights, work, parameters, options.steps);
                const Comparison comparison = compareResults(initialHeights, cpu, gpu);
                const OutputHashes cpuHashes = hashOutputs(cpu);
                const OutputHashes gpuHashes = hashOutputs(gpu);
                if (options.verify) {
                    verifyMeasurement(initialHeights, cpu, gpu, comparison);
                    if (haveReferenceHashes) {
                        verifyRepeatability(referenceCpuHashes, cpuHashes, "CPU");
                        verifyRepeatability(referenceGpuHashes, gpuHashes, "GPU");
                    }
                }
                if (!haveReferenceHashes) {
                    referenceCpuHashes = cpuHashes;
                    referenceGpuHashes = gpuHashes;
                    haveReferenceHashes = true;
                }

                Measurement measurement;
                measurement.cpuKernelMilliseconds = cpu.cpuComputeMilliseconds;
                measurement.cpuEndToEndMilliseconds = cpu.wallMilliseconds;
                measurement.gpuKernelMilliseconds = gpu.gpuComputeMilliseconds;
                measurement.gpuEndToEndMilliseconds = gpu.wallMilliseconds;
                measurement.kernelSpeedup = gpu.gpuTimingValid
                    ? safeRatio(cpu.cpuComputeMilliseconds, gpu.gpuComputeMilliseconds)
                    : std::numeric_limits<double>::quiet_NaN();
                measurement.endToEndSpeedup = safeRatio(cpu.wallMilliseconds, gpu.wallMilliseconds);
                measurement.heightRmse = comparison.heightRmse;
                measurement.heightMaximumDifference = comparison.heightMaximumDifference;
                measurement.cpuMassError = cpu.solidMassError;
                measurement.gpuMassError = gpu.solidMassError;
                measurement.cpuHeightHash = cpuHashes.heights;
                measurement.cpuDropletHash = cpuHashes.droplets;
                measurement.gpuHeightHash = gpuHashes.heights;
                measurement.gpuDropletHash = gpuHashes.droplets;
                measurement.gpuTimingValid = gpu.gpuTimingValid;
                measurements.push_back(measurement);

                if (!options.fieldCsvPath.empty() && repetition + 1 == options.repetitions) {
                    // This copy and the file write below occur outside both reported timing boundaries.
                    finalCpuHeights = cpu.heights;
                    finalGpuHeights = gpu.heights;
                }

                std::cout << "run " << repetition + 1 << '/' << options.repetitions
                          << ": CPU kernel " << measurement.cpuKernelMilliseconds
                          << " ms, GPU kernel " << measurement.gpuKernelMilliseconds
                          << " ms, RMSE " << measurement.heightRmse << '\n';
            }

            printSummary(vulkan.deviceName, measurements);
            writeCsv(options.csvPath, options, vulkan.deviceName, parameters,
                fixedStepSeconds, spawnRate, measurements);
            writeFieldCsv(options.fieldCsvPath, options.width, options.height,
                initialHeights, finalCpuHeights, finalGpuHeights);
            if (!options.csvPath.empty()) {
                std::cout << "CSV: " << std::filesystem::absolute(options.csvPath).string() << '\n';
            }
            if (!options.fieldCsvPath.empty()) {
                std::cout << "field CSV: "
                          << std::filesystem::absolute(options.fieldCsvPath).string() << '\n';
            }
        }

        if (options.validation) {
            const uint32_t errorCount = validationMessages.errors.load(std::memory_order_relaxed);
            const uint32_t warningCount = validationMessages.warnings.load(std::memory_order_relaxed);
            std::cerr << "Vulkan validation summary: " << errorCount << " error(s), "
                      << warningCount << " warning(s)\n";
            if (options.verify && errorCount != 0) {
                throw std::runtime_error("Verification failed: Vulkan validation reported "
                    + std::to_string(errorCount) + " error(s)");
            }
        }
        if (options.verify) {
            if (options.repetitions > 1) {
                std::cout << "repeatability hashes: passed within each backend\n";
            } else {
                std::cout << "repeatability hashes: one measured repetition; comparison not exercised\n";
            }
            std::cout << "verification: passed\n";
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "gpu erosion benchmark failed: " << error.what() << '\n';
        return 1;
    }
}

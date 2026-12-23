#include <jni.h>
#include <vulkan/vulkan.h>
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

static std::string yesNo(bool value) { return value ? "yes" : "no"; }

static bool hasExtension(const std::vector<VkExtensionProperties>& extensions, const char* name) {
    return std::any_of(extensions.begin(), extensions.end(), [name](const VkExtensionProperties& e) {
        return std::string(e.extensionName) == name;
    });
}

static std::string formatBytes(VkDeviceSize bytes) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(2) << (static_cast<double>(bytes) / 1073741824.0) << " GiB";
    return out.str();
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_siwadroid_MainActivity_nativeVulkanReport(JNIEnv* env, jclass) {
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "SiwaDroid Diagnostics";
    uint32_t loaderVersion = VK_API_VERSION_1_0;
    auto enumerateInstanceVersion = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
        vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkEnumerateInstanceVersion"));
    if (enumerateInstanceVersion) enumerateInstanceVersion(&loaderVersion);
    const uint32_t requestedApi = loaderVersion >= VK_API_VERSION_1_1
        ? VK_API_VERSION_1_1 : VK_API_VERSION_1_0;
    app.apiVersion = requestedApi;

    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ci.pApplicationInfo = &app;
    VkInstance instance = VK_NULL_HANDLE;
    VkResult result = vkCreateInstance(&ci, nullptr, &instance);
    if (result != VK_SUCCESS) {
        const std::string msg = "Vulkan instance creation failed (VkResult " + std::to_string(result) + ")";
        return env->NewStringUTF(msg.c_str());
    }

    uint32_t count = 0;
    result = vkEnumeratePhysicalDevices(instance, &count, nullptr);
    if (result != VK_SUCCESS || count == 0) {
        vkDestroyInstance(instance, nullptr);
        return env->NewStringUTF("No Vulkan physical devices exposed by the Android driver.");
    }

    std::vector<VkPhysicalDevice> devices(count);
    result = vkEnumeratePhysicalDevices(instance, &count, devices.data());
    if (result != VK_SUCCESS) {
        vkDestroyInstance(instance, nullptr);
        return env->NewStringUTF("Physical-device enumeration failed.");
    }

    std::ostringstream out;
    out << "Vulkan physical devices: " << count;
    for (uint32_t i = 0; i < count; ++i) {
        const VkPhysicalDevice device = devices[i];
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(device, &properties);

        out << "\n\nDevice " << (i + 1) << ": " << properties.deviceName;
        out << "\nVendor ID: 0x" << std::hex << properties.vendorID;
        out << "\nDevice ID: 0x" << properties.deviceID << std::dec;
        out << "\nVulkan API: " << VK_VERSION_MAJOR(properties.apiVersion) << "."
            << VK_VERSION_MINOR(properties.apiVersion) << "." << VK_VERSION_PATCH(properties.apiVersion);
        out << "\nDriver version: " << properties.driverVersion;

        uint32_t extensionCount = 0;
        VkResult extResult = vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);
        std::vector<VkExtensionProperties> extensions;
        if (extResult == VK_SUCCESS && extensionCount > 0) {
            extensions.resize(extensionCount);
            extResult = vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, extensions.data());
            if (extResult != VK_SUCCESS) extensions.clear();
        }
        out << "\nDevice extensions: " << extensions.size();
        out << "\nVK_KHR_swapchain: " << yesNo(hasExtension(extensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME));
#ifdef VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME
        out << "\nVK_KHR_driver_properties: " << yesNo(hasExtension(extensions, VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME));
#endif
#ifdef VK_KHR_TIMELINE_SEMAPHORE_EXTENSION_NAME
        out << "\nVK_KHR_timeline_semaphore: " << yesNo(hasExtension(extensions, VK_KHR_TIMELINE_SEMAPHORE_EXTENSION_NAME));
#endif
#ifdef VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME
        out << "\nVK_KHR_synchronization2: " << yesNo(hasExtension(extensions, VK_KHR_SYNCHRONIZATION_2_EXTENSION_NAME));
#endif
#ifdef VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME
        out << "\nVK_KHR_dynamic_rendering: " << yesNo(hasExtension(extensions, VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME));
#endif

        uint32_t queueCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(device, &queueCount, nullptr);
        std::vector<VkQueueFamilyProperties> queues(queueCount);
        if (queueCount) vkGetPhysicalDeviceQueueFamilyProperties(device, &queueCount, queues.data());
        bool graphics = false;
        bool compute = false;
        bool transfer = false;
        for (const auto& queue : queues) {
            graphics |= (queue.queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0;
            compute |= (queue.queueFlags & VK_QUEUE_COMPUTE_BIT) != 0;
            transfer |= (queue.queueFlags & VK_QUEUE_TRANSFER_BIT) != 0;
        }
        out << "\nQueue families: " << queueCount;
        out << "\nGraphics queue: " << yesNo(graphics);
        out << "\nCompute queue: " << yesNo(compute);
        out << "\nTransfer queue: " << yesNo(transfer);

        // Conservative Vulkan preflight: this is a capability screen, not a DXVK
        // compatibility guarantee. Check the formats commonly needed by 3D renderers.
        auto formatHas = [](VkPhysicalDevice physical, VkFormat format, VkFormatFeatureFlags required) {
            VkFormatProperties fp{};
            vkGetPhysicalDeviceFormatProperties(physical, format, &fp);
            return (fp.optimalTilingFeatures & required) == required;
        };
        const VkFormatFeatureFlags colorSampled =
            VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
        const bool rgba8 = formatHas(device, VK_FORMAT_R8G8B8A8_UNORM, colorSampled);
        const bool bgra8 = formatHas(device, VK_FORMAT_B8G8R8A8_UNORM, colorSampled);
        const bool rgba16f = formatHas(device, VK_FORMAT_R16G16B16A16_SFLOAT, colorSampled);
        const bool depth32 = formatHas(device, VK_FORMAT_D32_SFLOAT, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
        const bool api11 = properties.apiVersion >= VK_API_VERSION_1_1;
        const bool swapchain = hasExtension(extensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME);
        // DXVK 3.x is stricter than the baseline renderer; this is a capability screen only.
        const char* dxvk3RequiredExtensions[] = {
            "VK_EXT_depth_clip_enable",
            "VK_KHR_maintenance5",
            "VK_KHR_maintenance6",
            "VK_KHR_load_store_op_none",
            "VK_EXT_robustness2",
            "VK_EXT_transform_feedback"
        };
        bool dxvk3Extensions = true;
        for (const char* requiredExtension : dxvk3RequiredExtensions) {
            const bool present = hasExtension(extensions, requiredExtension);
            dxvk3Extensions = dxvk3Extensions && present;
            out << "\nDXVK 3.x extension " << requiredExtension << ": " << yesNo(present);
        }
        const bool dxvk3Api = properties.apiVersion >= VK_MAKE_API_VERSION(0, 1, 4, 0);
        const bool dxvk3PushConstants = properties.limits.maxPushConstantsSize >= 256;
        bool dxvk3DescriptorIndexing = false;
        bool dxvk3ScalarBlockLayout = false;
        bool dxvk3ShaderInt8 = false;
        const bool preflight = api11 && graphics && compute && transfer && swapchain && rgba8 && bgra8 && depth32;
        out << "\n\nVULKAN BACKEND PREFLIGHT (not DXVK certification)";
        out << "\nVulkan 1.1 or newer: " << yesNo(api11);
        out << "\nRGBA8 color + sampled format: " << yesNo(rgba8);
        out << "\nBGRA8 color + sampled format: " << yesNo(bgra8);
        out << "\nRGBA16F color + sampled format: " << yesNo(rgba16f);
        out << "\nD32 depth attachment format: " << yesNo(depth32);
        out << "\nGraphics + compute + transfer queues: " << yesNo(graphics && compute && transfer);
        out << "\nSwapchain extension advertised: " << yesNo(swapchain);
        out << "\nPreflight result: " << (preflight ? "BASELINE PASS" : "INCOMPLETE");
        out << "\nNote: runtime, surface creation, driver bugs and DXVK requirements remain untested.";

        out << "\n\nVULKAN DEVICE LIMITS";
        out << "\nMax 2D image dimension: " << properties.limits.maxImageDimension2D;
        out << "\nMax push constants: " << properties.limits.maxPushConstantsSize << " bytes";
        out << "\nMax bound descriptor sets: " << properties.limits.maxBoundDescriptorSets;
        out << "\nMax per-stage samplers: " << properties.limits.maxPerStageDescriptorSamplers;
        out << "\nMax compute workgroup invocations: " << properties.limits.maxComputeWorkGroupInvocations;
        out << "\nMax sampler anisotropy: " << properties.limits.maxSamplerAnisotropy;

        VkPhysicalDeviceMemoryProperties memory{};
        vkGetPhysicalDeviceMemoryProperties(device, &memory);
        VkDeviceSize deviceLocal = 0;
        VkDeviceSize hostVisible = 0;
        for (uint32_t h = 0; h < memory.memoryHeapCount; ++h) {
            if (memory.memoryHeaps[h].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)
                deviceLocal += memory.memoryHeaps[h].size;
        }
        for (uint32_t t = 0; t < memory.memoryTypeCount; ++t) {
            if (memory.memoryTypes[t].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) {
                const uint32_t heap = memory.memoryTypes[t].heapIndex;
                if (heap < memory.memoryHeapCount) hostVisible = std::max(hostVisible, memory.memoryHeaps[heap].size);
            }
        }
        out << "\nMemory heaps: " << memory.memoryHeapCount;
        out << "\nDevice-local heap capacity: " << formatBytes(deviceLocal);
        out << "\nLargest host-visible heap: " << formatBytes(hostVisible);

        VkPhysicalDeviceFeatures core{};
        vkGetPhysicalDeviceFeatures(device, &core);
        out << "\nCore shaderInt64: " << yesNo(core.shaderInt64);
        out << "\nCore shaderInt16: " << yesNo(core.shaderInt16);
        out << "\nCore geometryShader: " << yesNo(core.geometryShader);
        out << "\nCore tessellationShader: " << yesNo(core.tessellationShader);
        out << "\nCore samplerAnisotropy: " << yesNo(core.samplerAnisotropy);

        auto getFeatures2 = reinterpret_cast<PFN_vkGetPhysicalDeviceFeatures2>(
            vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceFeatures2"));
        if (requestedApi >= VK_API_VERSION_1_1 && properties.apiVersion >= VK_API_VERSION_1_1 && getFeatures2) {
            VkPhysicalDeviceVulkan11Features f11{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES};
            VkPhysicalDeviceVulkan12Features f12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
            VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
            f11.pNext = properties.apiVersion >= VK_API_VERSION_1_2 ? &f12 : nullptr;
            f12.pNext = properties.apiVersion >= VK_API_VERSION_1_3 ? &f13 : nullptr;
            VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
            f2.pNext = &f11;
            getFeatures2(device, &f2);
            out << "\nVulkan 1.1 multiview: " << yesNo(f11.multiview);
            out << "\nVulkan 1.1 protectedMemory: " << yesNo(f11.protectedMemory);
            if (properties.apiVersion >= VK_API_VERSION_1_2) {
                dxvk3DescriptorIndexing = f12.descriptorIndexing;
                dxvk3ScalarBlockLayout = f12.scalarBlockLayout;
                dxvk3ShaderInt8 = f12.shaderInt8;
                out << "\nVulkan 1.2 timelineSemaphore: " << yesNo(f12.timelineSemaphore);
                out << "\nVulkan 1.2 bufferDeviceAddress: " << yesNo(f12.bufferDeviceAddress);
                out << "\nVulkan 1.2 descriptorIndexing: " << yesNo(f12.descriptorIndexing);
            }
            if (properties.apiVersion >= VK_API_VERSION_1_3) {
                out << "\nVulkan 1.3 dynamicRendering: " << yesNo(f13.dynamicRendering);
                out << "\nVulkan 1.3 synchronization2: " << yesNo(f13.synchronization2);
                out << "\nVulkan 1.3 maintenance4: " << yesNo(f13.maintenance4);
            }
        } else {
            out << "\nVulkan feature2 query: unavailable (device API below 1.1)";
        }

        const bool dxvk3IntegerTypes = dxvk3ShaderInt8 && core.shaderInt16 && core.shaderInt64;
        const bool dxvk3FeatureSet = dxvk3DescriptorIndexing && dxvk3ScalarBlockLayout && dxvk3IntegerTypes;
        const bool dxvk3Ready = dxvk3Api && dxvk3Extensions && dxvk3PushConstants && dxvk3FeatureSet;
        out << "\n\nDXVK 3.x DRIVER REQUIREMENT PRECHECK";
        out << "\nVulkan 1.4 or newer: " << yesNo(dxvk3Api);
        out << "\nPush constants >= 256 bytes: " << yesNo(dxvk3PushConstants);
        out << "\nDescriptor indexing: " << yesNo(dxvk3DescriptorIndexing);
        out << "\nScalar block layout: " << yesNo(dxvk3ScalarBlockLayout);
        out << "\n8/16/64-bit shader integer types: " << yesNo(dxvk3IntegerTypes);
        out << "\nRequired extensions complete: " << yesNo(dxvk3Extensions);
        out << "\nDXVK 3.x precheck: " << (dxvk3Ready ? "REQUIREMENTS REPORTED" : "NOT SATISFIED");
        out << "\nCapability check only; DXVK execution and Android-driver compatibility remain untested.";
    }

    vkDestroyInstance(instance, nullptr);
    const std::string report = out.str();
    return env->NewStringUTF(report.c_str());
}

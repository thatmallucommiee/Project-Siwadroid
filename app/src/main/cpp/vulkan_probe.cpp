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
    }

    vkDestroyInstance(instance, nullptr);
    const std::string report = out.str();
    return env->NewStringUTF(report.c_str());
}

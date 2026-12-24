#include <jni.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#define VK_USE_PLATFORM_ANDROID_KHR
#include <vulkan/vulkan.h>

#include "fuzzy/runtime_core.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#include <unistd.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "FuzzyLab", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "FuzzyLab", __VA_ARGS__)

namespace {
std::atomic<bool> gRunning{false};
std::thread gWorker;

bool hasDeviceExtension(VkPhysicalDevice physical, const char* wanted) {
    std::uint32_t count = 0;
    if (vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, nullptr) != VK_SUCCESS)
        return false;
    std::vector<VkExtensionProperties> extensions(count);
    if (vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, extensions.data()) != VK_SUCCESS)
        return false;
    return std::any_of(extensions.begin(), extensions.end(), [wanted](const auto& ext) {
        return std::strcmp(ext.extensionName, wanted) == 0;
    });
}

std::uint32_t chooseMemoryHeapBytes(VkPhysicalDevice physical) {
    VkPhysicalDeviceMemoryProperties memory{};
    vkGetPhysicalDeviceMemoryProperties(physical, &memory);
    std::uint64_t total = 0;
    for (std::uint32_t i = 0; i < memory.memoryHeapCount; ++i) {
        if ((memory.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0)
            total += memory.memoryHeaps[i].size;
    }
    LOGI("device-local heap total: %llu MiB", static_cast<unsigned long long>(total / (1024ull * 1024ull)));
    return static_cast<std::uint32_t>(std::min<std::uint64_t>(total / (1024ull * 1024ull), 0xffffffffull));
}

void logFeatureCaps(VkPhysicalDevice physical, const VkPhysicalDeviceProperties& props) {
    VkPhysicalDeviceFeatures2 base{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    VkPhysicalDeviceVulkan12Features v12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    VkPhysicalDeviceVulkan13Features v13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    if (props.apiVersion >= VK_API_VERSION_1_3) {
        base.pNext = &v12;
        v12.pNext = &v13;
    } else if (props.apiVersion >= VK_API_VERSION_1_2) {
        base.pNext = &v12;
    }
    vkGetPhysicalDeviceFeatures2(physical, &base);
    LOGI("features: dynamicRendering=%u sync2=%u timeline=%u descriptorIndexing=%u bufferDeviceAddress=%u BC=%u ASTC=%u sparse=%u geometry=%u tessellation=%u",
         v13.dynamicRendering, v13.synchronization2, v12.timelineSemaphore,
         v12.descriptorIndexing, v12.bufferDeviceAddress,
         base.features.textureCompressionBC, base.features.textureCompressionASTC_LDR,
         base.features.sparseBinding, base.features.geometryShader,
         base.features.tessellationShader);
}

bool checkVk(VkResult result, const char* what) {
    if (result == VK_SUCCESS) return true;
    LOGE("%s failed: VkResult %d", what, static_cast<int>(result));
    return false;
}

void runProbe(ANativeWindow* window) {
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkSemaphore acquired = VK_NULL_HANDLE;
    VkSemaphore rendered = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> commands;
    std::vector<VkImage> images;
    std::vector<bool> imageInitialized;
    std::uint32_t queueFamily = 0;

    auto cleanup = [&]() {
        if (device != VK_NULL_HANDLE) vkDeviceWaitIdle(device);
        if (device != VK_NULL_HANDLE && fence != VK_NULL_HANDLE) vkDestroyFence(device, fence, nullptr);
        if (device != VK_NULL_HANDLE && acquired != VK_NULL_HANDLE) vkDestroySemaphore(device, acquired, nullptr);
        if (device != VK_NULL_HANDLE && rendered != VK_NULL_HANDLE) vkDestroySemaphore(device, rendered, nullptr);
        if (device != VK_NULL_HANDLE && commandPool != VK_NULL_HANDLE) vkDestroyCommandPool(device, commandPool, nullptr);
        if (device != VK_NULL_HANDLE && swapchain != VK_NULL_HANDLE) vkDestroySwapchainKHR(device, swapchain, nullptr);
        if (device != VK_NULL_HANDLE) vkDestroyDevice(device, nullptr);
        if (instance != VK_NULL_HANDLE && surface != VK_NULL_HANDLE) vkDestroySurfaceKHR(instance, surface, nullptr);
        if (instance != VK_NULL_HANDLE) vkDestroyInstance(instance, nullptr);
    };

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "Fuzzy Android Lab";
    app.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    app.pEngineName = "FuzzyLabCleanRoom";
    app.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    app.apiVersion = VK_API_VERSION_1_1;

    const char* instanceExtensions[] = {
        VK_KHR_SURFACE_EXTENSION_NAME,
        VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
    };
    VkInstanceCreateInfo createInstance{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    createInstance.pApplicationInfo = &app;
    createInstance.enabledExtensionCount = 2;
    createInstance.ppEnabledExtensionNames = instanceExtensions;
    if (!checkVk(vkCreateInstance(&createInstance, nullptr, &instance), "vkCreateInstance")) {
        cleanup();
        return;
    }

    VkAndroidSurfaceCreateInfoKHR surfaceInfo{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
    surfaceInfo.window = window;
    if (!checkVk(vkCreateAndroidSurfaceKHR(instance, &surfaceInfo, nullptr, &surface), "vkCreateAndroidSurfaceKHR")) {
        cleanup();
        return;
    }

    std::uint32_t physicalCount = 0;
    if (!checkVk(vkEnumeratePhysicalDevices(instance, &physicalCount, nullptr), "vkEnumeratePhysicalDevices(count)") ||
        physicalCount == 0) {
        LOGE("no Vulkan physical device");
        cleanup();
        return;
    }
    std::vector<VkPhysicalDevice> physicals(physicalCount);
    if (!checkVk(vkEnumeratePhysicalDevices(instance, &physicalCount, physicals.data()), "vkEnumeratePhysicalDevices(list)")) {
        cleanup();
        return;
    }

    VkPhysicalDevice physical = VK_NULL_HANDLE;
    for (VkPhysicalDevice candidate : physicals) {
        if (!hasDeviceExtension(candidate, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) continue;
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(candidate, &properties);
        std::uint32_t qCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &qCount, nullptr);
        std::vector<VkQueueFamilyProperties> queues(qCount);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &qCount, queues.data());
        for (std::uint32_t q = 0; q < qCount; ++q) {
            VkBool32 present = VK_FALSE;
            if ((queues[q].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0 &&
                vkGetPhysicalDeviceSurfaceSupportKHR(candidate, q, surface, &present) == VK_SUCCESS &&
                present == VK_TRUE) {
                physical = candidate;
                queueFamily = q;
                LOGI("selected Vulkan device: %s, API %u.%u.%u, vendor=%04x device=%04x driver=%u",
                     properties.deviceName, VK_VERSION_MAJOR(properties.apiVersion),
                     VK_VERSION_MINOR(properties.apiVersion), VK_VERSION_PATCH(properties.apiVersion),
                     properties.vendorID, properties.deviceID, properties.driverVersion);
                logFeatureCaps(candidate, properties);
                chooseMemoryHeapBytes(candidate);
                break;
            }
        }
        if (physical != VK_NULL_HANDLE) break;
    }
    if (physical == VK_NULL_HANDLE) {
        LOGE("no device with a graphics+present queue and VK_KHR_swapchain");
        cleanup();
        return;
    }

    const float priority = 1.0f;
    VkDeviceQueueCreateInfo queueInfo{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queueInfo.queueFamilyIndex = queueFamily;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &priority;

    // No optional VkPhysicalDeviceFeatures are enabled by this clear-only probe.
    // In particular sparseBinding, geometryShader and tessellationShader stay off.
    const char* deviceExtensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo deviceInfo{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    deviceInfo.queueCreateInfoCount = 1;
    deviceInfo.pQueueCreateInfos = &queueInfo;
    deviceInfo.enabledExtensionCount = 1;
    deviceInfo.ppEnabledExtensionNames = deviceExtensions;
    if (!checkVk(vkCreateDevice(physical, &deviceInfo, nullptr, &device), "vkCreateDevice")) {
        cleanup();
        return;
    }
    vkGetDeviceQueue(device, queueFamily, 0, &queue);

    VkSurfaceCapabilitiesKHR capabilities{};
    if (!checkVk(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &capabilities), "surface capabilities") ||
        (capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) == 0) {
        LOGE("surface does not support transfer-destination swapchain images");
        cleanup();
        return;
    }
    std::uint32_t formatCount = 0;
    if (!checkVk(vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &formatCount, nullptr), "surface formats(count)") ||
        formatCount == 0) {
        cleanup();
        return;
    }
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    if (!checkVk(vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &formatCount, formats.data()), "surface formats(list)")) {
        cleanup();
        return;
    }
    VkSurfaceFormatKHR chosen = formats[0];
    for (const auto& f : formats) {
        if (f.format == VK_FORMAT_B8G8R8A8_SRGB && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            chosen = f;
            break;
        }
    }

    VkExtent2D extent = capabilities.currentExtent;
    if (extent.width == 0xffffffffu) {
        extent.width = static_cast<std::uint32_t>(std::max(1, ANativeWindow_getWidth(window)));
        extent.height = static_cast<std::uint32_t>(std::max(1, ANativeWindow_getHeight(window)));
        extent.width = std::clamp(extent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        extent.height = std::clamp(extent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    }

    std::uint32_t imageCount = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount > 0) imageCount = std::min(imageCount, capabilities.maxImageCount);
    VkCompositeAlphaFlagBitsKHR composite = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if ((capabilities.supportedCompositeAlpha & composite) == 0) {
        for (VkCompositeAlphaFlagBitsKHR candidate : {
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR}) {
            if ((capabilities.supportedCompositeAlpha & candidate) != 0) {
                composite = candidate;
                break;
            }
        }
    }

    VkSwapchainCreateInfoKHR swapInfo{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    swapInfo.surface = surface;
    swapInfo.minImageCount = imageCount;
    swapInfo.imageFormat = chosen.format;
    swapInfo.imageColorSpace = chosen.colorSpace;
    swapInfo.imageExtent = extent;
    swapInfo.imageArrayLayers = 1;
    swapInfo.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    swapInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    swapInfo.preTransform = capabilities.currentTransform;
    swapInfo.compositeAlpha = composite;
    swapInfo.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    swapInfo.clipped = VK_TRUE;
    if (!checkVk(vkCreateSwapchainKHR(device, &swapInfo, nullptr, &swapchain), "vkCreateSwapchainKHR")) {
        cleanup();
        return;
    }

    std::uint32_t swapImageCount = 0;
    if (!checkVk(vkGetSwapchainImagesKHR(device, swapchain, &swapImageCount, nullptr), "swapchain images(count)")) {
        cleanup();
        return;
    }
    images.resize(swapImageCount);
    if (!checkVk(vkGetSwapchainImagesKHR(device, swapchain, &swapImageCount, images.data()), "swapchain images(list)")) {
        cleanup();
        return;
    }
    imageInitialized.assign(images.size(), false);

    VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = queueFamily;
    if (!checkVk(vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool), "vkCreateCommandPool")) {
        cleanup();
        return;
    }
    commands.resize(images.size());
    VkCommandBufferAllocateInfo commandAlloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    commandAlloc.commandPool = commandPool;
    commandAlloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    commandAlloc.commandBufferCount = static_cast<std::uint32_t>(commands.size());
    if (!checkVk(vkAllocateCommandBuffers(device, &commandAlloc, commands.data()), "vkAllocateCommandBuffers")) {
        cleanup();
        return;
    }

    VkSemaphoreCreateInfo semaphoreInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    if (!checkVk(vkCreateSemaphore(device, &semaphoreInfo, nullptr, &acquired), "vkCreateSemaphore(acquired)") ||
        !checkVk(vkCreateSemaphore(device, &semaphoreInfo, nullptr, &rendered), "vkCreateSemaphore(rendered)")) {
        cleanup();
        return;
    }
    VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    if (!checkVk(vkCreateFence(device, &fenceInfo, nullptr, &fence), "vkCreateFence")) {
        cleanup();
        return;
    }

    LOGI("swapchain ready: %ux%u, %u images, format=%d. Clear/present loop starting.",
         extent.width, extent.height, swapImageCount, static_cast<int>(chosen.format));

    std::uint64_t frame = 0;
    while (gRunning.load()) {
        std::uint32_t imageIndex = 0;
        VkResult acquiredResult = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, acquired, VK_NULL_HANDLE, &imageIndex);
        if (acquiredResult == VK_ERROR_OUT_OF_DATE_KHR || acquiredResult == VK_ERROR_SURFACE_LOST_KHR) {
            LOGE("surface/swapchain became invalid: %d", acquiredResult);
            break;
        }
        if (acquiredResult != VK_SUCCESS && acquiredResult != VK_SUBOPTIMAL_KHR) {
            LOGE("vkAcquireNextImageKHR failed: %d", acquiredResult);
            break;
        }
        if (!checkVk(vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX), "vkWaitForFences") ||
            !checkVk(vkResetFences(device, 1, &fence), "vkResetFences") ||
            !checkVk(vkResetCommandBuffer(commands[imageIndex], 0), "vkResetCommandBuffer")) break;

        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        if (!checkVk(vkBeginCommandBuffer(commands[imageIndex], &begin), "vkBeginCommandBuffer")) break;

        VkImageMemoryBarrier toTransfer{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        toTransfer.srcAccessMask = imageInitialized[imageIndex] ? 0 : 0;
        toTransfer.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        toTransfer.oldLayout = imageInitialized[imageIndex] ? VK_IMAGE_LAYOUT_PRESENT_SRC_KHR : VK_IMAGE_LAYOUT_UNDEFINED;
        toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toTransfer.image = images[imageIndex];
        toTransfer.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCmdPipelineBarrier(commands[imageIndex],
            imageInitialized[imageIndex] ? VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &toTransfer);

        VkClearColorValue clear{{0.025f, 0.055f, 0.09f, 1.0f}};
        VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCmdClearColorImage(commands[imageIndex], images[imageIndex], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clear, 1, &range);

        VkImageMemoryBarrier toPresent{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        toPresent.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        toPresent.dstAccessMask = 0;
        toPresent.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        toPresent.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        toPresent.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toPresent.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toPresent.image = images[imageIndex];
        toPresent.subresourceRange = range;
        vkCmdPipelineBarrier(commands[imageIndex], VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1, &toPresent);

        if (!checkVk(vkEndCommandBuffer(commands[imageIndex]), "vkEndCommandBuffer")) break;
        const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.waitSemaphoreCount = 1;
        submit.pWaitSemaphores = &acquired;
        submit.pWaitDstStageMask = &waitStage;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &commands[imageIndex];
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &rendered;
        if (!checkVk(vkQueueSubmit(queue, 1, &submit, fence), "vkQueueSubmit")) break;

        VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        present.waitSemaphoreCount = 1;
        present.pWaitSemaphores = &rendered;
        present.swapchainCount = 1;
        present.pSwapchains = &swapchain;
        present.pImageIndices = &imageIndex;
        VkResult presentResult = vkQueuePresentKHR(queue, &present);
        if (presentResult != VK_SUCCESS && presentResult != VK_SUBOPTIMAL_KHR) {
            LOGE("vkQueuePresentKHR failed: %d", presentResult);
            break;
        }
        imageInitialized[imageIndex] = true;
        if (!checkVk(vkQueueWaitIdle(queue), "vkQueueWaitIdle")) break;
        ++frame;
        if (frame == 1 || frame % 300 == 0) LOGI("presented frames: %llu", static_cast<unsigned long long>(frame));
    }

    LOGI("Vulkan loop stopped after %llu presented frames", static_cast<unsigned long long>(frame));
    cleanup();
}
} // namespace

extern "C" JNIEXPORT void JNICALL
Java_org_fuzzy_lab_MainActivity_nativeStart(JNIEnv* env, jobject, jobject surface) {
    if (gRunning.exchange(false) && gWorker.joinable()) gWorker.join();
    if (gWorker.joinable()) gWorker.join();
    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    if (!window) {
        LOGE("ANativeWindow_fromSurface returned null");
        return;
    }
    gRunning.store(true);
    gWorker = std::thread([window]() {
        runProbe(window);
        gRunning.store(false);
        ANativeWindow_release(window);
    });
}

extern "C" JNIEXPORT void JNICALL
Java_org_fuzzy_lab_MainActivity_nativeStop(JNIEnv*, jobject) {
    gRunning.store(false);
    if (gWorker.joinable()) gWorker.join();
}

extern "C" JNIEXPORT void JNICALL
Java_org_fuzzy_lab_MainActivity_nativeTouch(JNIEnv*, jobject, jint action, jfloat x, jfloat y) {
    static std::atomic<unsigned> count{0};
    if ((count.fetch_add(1) % 120u) == 0u)
        LOGI("touch event: action=%d x=%.1f y=%.1f", action, x, y);
}

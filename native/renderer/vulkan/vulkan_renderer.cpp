#include "renderer/vulkan/vulkan_renderer.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

namespace siwadroid {
namespace {
constexpr const char* kSwapchainExtension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;

bool hasDeviceExtension(VkPhysicalDevice device, const char* name) {
    std::uint32_t count = 0;
    if (vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr) != VK_SUCCESS) return false;
    std::vector<VkExtensionProperties> extensions(count);
    if (vkEnumerateDeviceExtensionProperties(device, nullptr, &count, extensions.data()) != VK_SUCCESS) return false;
    return std::any_of(extensions.begin(), extensions.end(), [name](const auto& ext) {
        return std::strcmp(ext.extensionName, name) == 0;
    });
}
}

VulkanRenderer::~VulkanRenderer() { shutdown(); }

bool VulkanRenderer::initialize(ANativeWindow* window) {
    window_ = window;
    lastError_.clear();
    if (window_ == nullptr) {
        lastError_ = "Android window is null";
        return false;
    }
    if (!createInstance() || !selectPhysicalDevice() || !createDevice() || !createSwapchain()) {
        shutdown();
        return false;
    }
    return true;
}

bool VulkanRenderer::createInstance() {
    VkApplicationInfo appInfo{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    appInfo.pApplicationName = "SiwaDroid Native";
    appInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    appInfo.pEngineName = "SiwaDroid Native Engine";
    appInfo.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    // The native prototype currently uses Vulkan 1.0 core functionality only.
    // Keep this aligned with the Android manifest's Vulkan 1.0 minimum.
    appInfo.apiVersion = VK_API_VERSION_1_0;

    const std::array<const char*, 2> extensions{
        VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
    };
    VkInstanceCreateInfo createInfo{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    createInfo.pApplicationInfo = &appInfo;
    createInfo.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
    createInfo.ppEnabledExtensionNames = extensions.data();
    VkResult result = vkCreateInstance(&createInfo, nullptr, &instance_);
    if (result != VK_SUCCESS) {
        lastError_ = "vkCreateInstance failed: " + std::to_string(result);
        return false;
    }

    VkAndroidSurfaceCreateInfoKHR surfaceInfo{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
    surfaceInfo.window = window_;
    result = vkCreateAndroidSurfaceKHR(instance_, &surfaceInfo, nullptr, &surface_);
    if (result != VK_SUCCESS) {
        lastError_ = "vkCreateAndroidSurfaceKHR failed: " + std::to_string(result);
        return false;
    }
    return true;
}

bool VulkanRenderer::selectPhysicalDevice() {
    std::uint32_t count = 0;
    VkResult result = vkEnumeratePhysicalDevices(instance_, &count, nullptr);
    if (result != VK_SUCCESS || count == 0) {
        lastError_ = "No Vulkan physical device found";
        return false;
    }
    std::vector<VkPhysicalDevice> devices(count);
    result = vkEnumeratePhysicalDevices(instance_, &count, devices.data());
    if (result != VK_SUCCESS) {
        lastError_ = "Physical device enumeration failed";
        return false;
    }

    for (VkPhysicalDevice candidate : devices) {
        if (!hasDeviceExtension(candidate, kSwapchainExtension)) continue;
        std::uint32_t queueCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queueCount, nullptr);
        std::vector<VkQueueFamilyProperties> queues(queueCount);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queueCount, queues.data());
        for (std::uint32_t i = 0; i < queueCount; ++i) {
            VkBool32 present = VK_FALSE;
            if (vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface_, &present) != VK_SUCCESS) continue;
            if (queues[i].queueCount > 0 &&
                (queues[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0 && present == VK_TRUE) {
                physicalDevice_ = candidate;
                report_.graphicsQueueFamily = i;
                report_.graphicsQueueCount = queues[i].queueCount;
                report_.graphicsQueueFlags = static_cast<std::uint32_t>(queues[i].queueFlags);
                break;
            }
        }
        if (physicalDevice_ != VK_NULL_HANDLE) break;
    }
    if (physicalDevice_ == VK_NULL_HANDLE) {
        lastError_ = "No graphics queue supports Android surface presentation";
        return false;
    }

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(physicalDevice_, &properties);
    report_.deviceName = properties.deviceName;
    report_.apiVersion = properties.apiVersion;
    report_.vendorId = properties.vendorID;
    report_.deviceId = properties.deviceID;
    report_.driverVersion = properties.driverVersion;
    report_.deviceType = static_cast<std::uint32_t>(properties.deviceType);
    report_.maxImageDimension2D = properties.limits.maxImageDimension2D;
    report_.maxUniformBufferRange = properties.limits.maxUniformBufferRange;
    report_.maxStorageBufferRange = properties.limits.maxStorageBufferRange;
    report_.maxMemoryAllocationCount = properties.limits.maxMemoryAllocationCount;
    report_.maxBoundDescriptorSets = properties.limits.maxBoundDescriptorSets;

    std::uint32_t extensionCount = 0;
    if (vkEnumerateDeviceExtensionProperties(physicalDevice_, nullptr, &extensionCount, nullptr) == VK_SUCCESS) {
        report_.deviceExtensionCount = extensionCount;
    }

    VkPhysicalDeviceFeatures availableFeatures{};
    vkGetPhysicalDeviceFeatures(physicalDevice_, &availableFeatures);
    report_.geometryShaderAvailable = availableFeatures.geometryShader == VK_TRUE;
    report_.tessellationShaderAvailable = availableFeatures.tessellationShader == VK_TRUE;
    report_.sparseBindingAvailable = availableFeatures.sparseBinding == VK_TRUE;
    report_.samplerAnisotropyAvailable = availableFeatures.samplerAnisotropy == VK_TRUE;

    VkPhysicalDeviceMemoryProperties memoryProperties{};
    vkGetPhysicalDeviceMemoryProperties(physicalDevice_, &memoryProperties);
    report_.memoryHeapCount = memoryProperties.memoryHeapCount;
    report_.memoryTypeCount = memoryProperties.memoryTypeCount;
    for (std::uint32_t i = 0; i < memoryProperties.memoryHeapCount; ++i) {
        const auto& heap = memoryProperties.memoryHeaps[i];
        if ((heap.flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0) {
            report_.deviceLocalHeapBytes += static_cast<std::uint64_t>(heap.size);
        }
    }

    report_.swapchainExtension = true;
    return true;
}

bool VulkanRenderer::createDevice() {
    // Deliberately request no optional physical-device features here. Each feature
    // must be queried and enabled only when a renderer subsystem actually needs it.
    constexpr float priority = 1.0F;
    VkDeviceQueueCreateInfo queueInfo{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queueInfo.queueFamilyIndex = report_.graphicsQueueFamily;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &priority;

    VkPhysicalDeviceFeatures features{};
    VkDeviceCreateInfo createInfo{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    createInfo.queueCreateInfoCount = 1;
    createInfo.pQueueCreateInfos = &queueInfo;
    createInfo.enabledExtensionCount = 1;
    createInfo.ppEnabledExtensionNames = &kSwapchainExtension;
    createInfo.pEnabledFeatures = &features;
    const VkResult result = vkCreateDevice(physicalDevice_, &createInfo, nullptr, &device_);
    if (result != VK_SUCCESS) {
        lastError_ = "vkCreateDevice failed: " + std::to_string(result);
        return false;
    }
    vkGetDeviceQueue(device_, report_.graphicsQueueFamily, 0, &graphicsQueue_);
    return true;
}

bool VulkanRenderer::createSwapchain() {
    VkSurfaceCapabilitiesKHR capabilities{};
    VkResult result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice_, surface_, &capabilities);
    if (result != VK_SUCCESS) {
        lastError_ = "Surface capabilities query failed: " + std::to_string(result);
        return false;
    }
    if ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) == 0) {
        lastError_ = "Surface images do not support transfer-destination usage";
        return false;
    }
    report_.surfaceMinImageCount = capabilities.minImageCount;
    report_.surfaceMaxImageCount = capabilities.maxImageCount;
    report_.surfaceMinWidth = capabilities.minImageExtent.width;
    report_.surfaceMinHeight = capabilities.minImageExtent.height;
    report_.surfaceMaxWidth = capabilities.maxImageExtent.width;
    report_.surfaceMaxHeight = capabilities.maxImageExtent.height;

    std::uint32_t formatCount = 0;
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &formatCount, nullptr);
    if (result != VK_SUCCESS || formatCount == 0) {
        lastError_ = "Surface exposes no usable formats";
        return false;
    }
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &formatCount, formats.data());
    if (result != VK_SUCCESS || formats.empty()) {
        lastError_ = "Surface format enumeration failed";
        return false;
    }
    report_.surfaceFormatCount = formatCount;

    VkSurfaceFormatKHR selected = formats.front();
    for (const auto& format : formats) {
        if (format.format == VK_FORMAT_R8G8B8A8_UNORM || format.format == VK_FORMAT_B8G8R8A8_UNORM) {
            selected = format;
            break;
        }
    }
    swapchainFormat_ = selected.format;

    VkExtent2D extent = capabilities.currentExtent;
    if (extent.width == UINT32_MAX) {
        const auto width = static_cast<std::uint32_t>(ANativeWindow_getWidth(window_));
        const auto height = static_cast<std::uint32_t>(ANativeWindow_getHeight(window_));
        extent.width = std::clamp(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        extent.height = std::clamp(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    }
    if (extent.width == 0 || extent.height == 0) {
        lastError_ = "Surface extent is zero; swapchain creation deferred";
        return false;
    }
    swapchainExtent_ = extent;

    const std::uint32_t desiredImageCount = capabilities.minImageCount + 1;
    const std::uint32_t imageCount = capabilities.maxImageCount == 0
        ? desiredImageCount
        : std::min(desiredImageCount, capabilities.maxImageCount);
    if (imageCount < capabilities.minImageCount) {
        lastError_ = "Surface image-count limits are inconsistent";
        return false;
    }

    constexpr std::array<VkCompositeAlphaFlagBitsKHR, 4> alphaModes{
        VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
        VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
        VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
    };
    VkCompositeAlphaFlagBitsKHR compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    bool foundCompositeAlpha = false;
    for (const auto mode : alphaModes) {
        if ((capabilities.supportedCompositeAlpha & mode) != 0) {
            compositeAlpha = mode;
            foundCompositeAlpha = true;
            break;
        }
    }
    if (!foundCompositeAlpha) {
        lastError_ = "Surface exposes no supported composite-alpha mode";
        return false;
    }

    VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    info.surface = surface_;
    info.minImageCount = imageCount;
    info.imageFormat = selected.format;
    info.imageColorSpace = selected.colorSpace;
    info.imageExtent = extent;
    info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.preTransform = capabilities.currentTransform;
    info.compositeAlpha = compositeAlpha;
    info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    info.clipped = VK_TRUE;
    result = vkCreateSwapchainKHR(device_, &info, nullptr, &swapchain_);
    if (result != VK_SUCCESS) {
        lastError_ = "vkCreateSwapchainKHR failed: " + std::to_string(result);
        return false;
    }

    std::uint32_t actualCount = 0;
    result = vkGetSwapchainImagesKHR(device_, swapchain_, &actualCount, nullptr);
    if (result != VK_SUCCESS || actualCount == 0) {
        lastError_ = "Swapchain image count query failed";
        return false;
    }
    swapchainImages_.resize(actualCount);
    result = vkGetSwapchainImagesKHR(device_, swapchain_, &actualCount, swapchainImages_.data());
    if (result != VK_SUCCESS || actualCount == 0) {
        lastError_ = "Swapchain image retrieval failed";
        return false;
    }
    swapchainImages_.resize(actualCount);
    swapchainImageLayouts_.assign(actualCount, VK_IMAGE_LAYOUT_UNDEFINED);

    VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    poolInfo.queueFamilyIndex = report_.graphicsQueueFamily;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    result = vkCreateCommandPool(device_, &poolInfo, nullptr, &commandPool_);
    if (result != VK_SUCCESS) {
        lastError_ = "vkCreateCommandPool failed: " + std::to_string(result);
        return false;
    }

    VkCommandBufferAllocateInfo allocInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    allocInfo.commandPool = commandPool_;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = 1;
    result = vkAllocateCommandBuffers(device_, &allocInfo, &commandBuffer_);
    if (result != VK_SUCCESS) {
        lastError_ = "vkAllocateCommandBuffers failed: " + std::to_string(result);
        return false;
    }

    VkSemaphoreCreateInfo semaphoreInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    result = vkCreateSemaphore(device_, &semaphoreInfo, nullptr, &imageAvailable_);
    if (result != VK_SUCCESS) {
        lastError_ = "Image-available semaphore creation failed: " + std::to_string(result);
        return false;
    }
    result = vkCreateSemaphore(device_, &semaphoreInfo, nullptr, &renderFinished_);
    if (result != VK_SUCCESS) {
        lastError_ = "Render-finished semaphore creation failed: " + std::to_string(result);
        return false;
    }

    VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    result = vkCreateFence(device_, &fenceInfo, nullptr, &inFlight_);
    if (result != VK_SUCCESS) {
        lastError_ = "In-flight fence creation failed: " + std::to_string(result);
        return false;
    }
    return true;
}

bool VulkanRenderer::recreateSwapchain() {
    if (device_ == VK_NULL_HANDLE || surface_ == VK_NULL_HANDLE || window_ == nullptr) {
        lastError_ = "Cannot recreate swapchain without a valid device, surface and window";
        return false;
    }
    destroySwapchain();
    return createSwapchain();
}

bool VulkanRenderer::drawFrame() {
    if (device_ == VK_NULL_HANDLE) {
        lastError_ = "Vulkan device is not initialized";
        return false;
    }
    if (swapchain_ == VK_NULL_HANDLE && !createSwapchain()) return false;

    VkResult result = vkWaitForFences(device_, 1, &inFlight_, VK_TRUE, UINT64_MAX);
    if (result != VK_SUCCESS) {
        lastError_ = "Waiting for the in-flight fence failed: " + std::to_string(result);
        return false;
    }

    std::uint32_t imageIndex = 0;
    result = vkAcquireNextImageKHR(device_, swapchain_, UINT64_MAX,
                                   imageAvailable_, VK_NULL_HANDLE, &imageIndex);
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        return recreateSwapchain();
    }
    const bool recreateAfterPresent = result == VK_SUBOPTIMAL_KHR;
    if (result != VK_SUCCESS && !recreateAfterPresent) {
        lastError_ = "Image acquisition failed: " + std::to_string(result);
        return false;
    }
    if (imageIndex >= swapchainImages_.size() || imageIndex >= swapchainImageLayouts_.size()) {
        lastError_ = "Invalid swapchain image index";
        return false;
    }

    result = vkResetCommandBuffer(commandBuffer_, 0);
    if (result != VK_SUCCESS) {
        lastError_ = "Command buffer reset failed: " + std::to_string(result);
        return false;
    }
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    result = vkBeginCommandBuffer(commandBuffer_, &begin);
    if (result != VK_SUCCESS) {
        lastError_ = "Command buffer begin failed: " + std::to_string(result);
        return false;
    }

    VkImageMemoryBarrier toTransfer{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    toTransfer.oldLayout = swapchainImageLayouts_[imageIndex];
    toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toTransfer.image = swapchainImages_[imageIndex];
    toTransfer.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    toTransfer.srcAccessMask = 0;
    toTransfer.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(commandBuffer_, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                         VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &toTransfer);

    const VkClearColorValue clear{{0.035F, 0.055F, 0.09F, 1.0F}};
    const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdClearColorImage(commandBuffer_, swapchainImages_[imageIndex],
                         VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clear, 1, &range);

    VkImageMemoryBarrier toPresent{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    toPresent.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    toPresent.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    toPresent.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toPresent.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toPresent.image = swapchainImages_[imageIndex];
    toPresent.subresourceRange = range;
    toPresent.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    toPresent.dstAccessMask = 0;
    vkCmdPipelineBarrier(commandBuffer_, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1, &toPresent);
    result = vkEndCommandBuffer(commandBuffer_);
    if (result != VK_SUCCESS) {
        lastError_ = "Command buffer end failed: " + std::to_string(result);
        return false;
    }

    // Reset only after recording succeeds, so an earlier recording error cannot
    // leave the next frame waiting forever on an unsignaled fence.
    result = vkResetFences(device_, 1, &inFlight_);
    if (result != VK_SUCCESS) {
        lastError_ = "In-flight fence reset failed: " + std::to_string(result);
        return false;
    }

    const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &imageAvailable_;
    submit.pWaitDstStageMask = &waitStage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &commandBuffer_;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &renderFinished_;
    result = vkQueueSubmit(graphicsQueue_, 1, &submit, inFlight_);
    if (result != VK_SUCCESS) {
        lastError_ = "Graphics queue submission failed: " + std::to_string(result);
        return false;
    }
    swapchainImageLayouts_[imageIndex] = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &renderFinished_;
    present.swapchainCount = 1;
    present.pSwapchains = &swapchain_;
    present.pImageIndices = &imageIndex;
    result = vkQueuePresentKHR(graphicsQueue_, &present);

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || recreateAfterPresent) {
        return recreateSwapchain();
    }
    if (result != VK_SUCCESS) {
        lastError_ = "Queue presentation failed: " + std::to_string(result);
        return false;
    }
    return true;
}

void VulkanRenderer::destroySwapchain() {
    if (device_ == VK_NULL_HANDLE) return;
    vkDeviceWaitIdle(device_);
    if (inFlight_ != VK_NULL_HANDLE) vkDestroyFence(device_, inFlight_, nullptr);
    if (renderFinished_ != VK_NULL_HANDLE) vkDestroySemaphore(device_, renderFinished_, nullptr);
    if (imageAvailable_ != VK_NULL_HANDLE) vkDestroySemaphore(device_, imageAvailable_, nullptr);
    if (commandPool_ != VK_NULL_HANDLE) vkDestroyCommandPool(device_, commandPool_, nullptr);
    if (swapchain_ != VK_NULL_HANDLE) vkDestroySwapchainKHR(device_, swapchain_, nullptr);
    inFlight_ = VK_NULL_HANDLE;
    renderFinished_ = VK_NULL_HANDLE;
    imageAvailable_ = VK_NULL_HANDLE;
    commandPool_ = VK_NULL_HANDLE;
    commandBuffer_ = VK_NULL_HANDLE;
    swapchain_ = VK_NULL_HANDLE;
    swapchainImages_.clear();
    swapchainImageLayouts_.clear();
}

void VulkanRenderer::shutdown() {
    if (device_ != VK_NULL_HANDLE) {
        destroySwapchain();
        vkDestroyDevice(device_, nullptr);
        device_ = VK_NULL_HANDLE;
        graphicsQueue_ = VK_NULL_HANDLE;
    }
    if (surface_ != VK_NULL_HANDLE && instance_ != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance_, surface_, nullptr);
        surface_ = VK_NULL_HANDLE;
    }
    if (instance_ != VK_NULL_HANDLE) {
        vkDestroyInstance(instance_, nullptr);
        instance_ = VK_NULL_HANDLE;
    }
    physicalDevice_ = VK_NULL_HANDLE;
    window_ = nullptr;
}

} // namespace siwadroid

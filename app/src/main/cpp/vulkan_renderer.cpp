#include <jni.h>
#include <android/native_window_jni.h>
#define VK_USE_PLATFORM_ANDROID_KHR
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_android.h>
#include "scene_shaders.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>

static std::string vkFailure(const char* stage, VkResult result) {
    return std::string(stage) + " failed (VkResult " + std::to_string(result) + ")";
}

static bool hasExtension(const std::vector<VkExtensionProperties>& extensions, const char* name) {
    return std::any_of(extensions.begin(), extensions.end(), [name](const VkExtensionProperties& item) {
        return std::string(item.extensionName) == name;
    });
}

static bool findMemoryType(VkPhysicalDevice physical, uint32_t typeBits,
                           VkMemoryPropertyFlags required, VkMemoryPropertyFlags preferred,
                           uint32_t* selectedIndex, VkMemoryPropertyFlags* selectedFlags) {
    VkPhysicalDeviceMemoryProperties properties{};
    vkGetPhysicalDeviceMemoryProperties(physical, &properties);
    int fallback = -1;
    VkMemoryPropertyFlags fallbackFlags = 0;
    for (uint32_t i = 0; i < properties.memoryTypeCount; ++i) {
        if ((typeBits & (1u << i)) == 0) continue;
        const VkMemoryPropertyFlags flags = properties.memoryTypes[i].propertyFlags;
        if ((flags & required) != required) continue;
        if ((flags & preferred) == preferred) {
            *selectedIndex = i;
            *selectedFlags = flags;
            return true;
        }
        if (fallback < 0) {
            fallback = static_cast<int>(i);
            fallbackFlags = flags;
        }
    }
    if (fallback < 0) return false;
    *selectedIndex = static_cast<uint32_t>(fallback);
    *selectedFlags = fallbackFlags;
    return true;
}

static VkResult createHostBuffer(VkPhysicalDevice physical, VkDevice device,
                                 VkDeviceSize size, VkBufferUsageFlags usage,
                                 const void* source, VkBuffer* buffer, VkDeviceMemory* memory) {
    VkBufferCreateInfo createInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    createInfo.size = size;
    createInfo.usage = usage;
    createInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkResult result = vkCreateBuffer(device, &createInfo, nullptr, buffer);
    if (result != VK_SUCCESS) return result;

    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(device, *buffer, &requirements);
    uint32_t memoryType = 0;
    VkMemoryPropertyFlags memoryFlags = 0;
    if (!findMemoryType(physical, requirements.memoryTypeBits,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
                        VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        &memoryType, &memoryFlags)) return VK_ERROR_MEMORY_MAP_FAILED;

    VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = memoryType;
    result = vkAllocateMemory(device, &allocation, nullptr, memory);
    if (result != VK_SUCCESS) return result;
    result = vkBindBufferMemory(device, *buffer, *memory, 0);
    if (result != VK_SUCCESS) return result;

    void* mapped = nullptr;
    result = vkMapMemory(device, *memory, 0, requirements.size, 0, &mapped);
    if (result != VK_SUCCESS) return result;
    std::memcpy(mapped, source, static_cast<size_t>(size));
    if ((memoryFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) == 0) {
        VkMappedMemoryRange range{VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE};
        range.memory = *memory;
        range.offset = 0;
        range.size = VK_WHOLE_SIZE;
        result = vkFlushMappedMemoryRanges(device, 1, &range);
    }
    vkUnmapMemory(device, *memory);
    return result;
}

static VkResult createDepthResources(VkPhysicalDevice physical, VkDevice device,
                                     VkExtent2D extent, VkImage* image,
                                     VkDeviceMemory* memory, VkImageView* view,
                                     VkFormat* selectedFormat) {
    const VkFormat candidates[] = {
        VK_FORMAT_D32_SFLOAT,
        VK_FORMAT_D24_UNORM_S8_UINT,
        VK_FORMAT_D16_UNORM
    };
    VkFormat depthFormat = VK_FORMAT_UNDEFINED;
    for (VkFormat candidate : candidates) {
        VkFormatProperties properties{};
        vkGetPhysicalDeviceFormatProperties(physical, candidate, &properties);
        if (properties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
            depthFormat = candidate;
            break;
        }
    }
    if (depthFormat == VK_FORMAT_UNDEFINED) return VK_ERROR_FORMAT_NOT_SUPPORTED;

    VkImageCreateInfo imageInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = depthFormat;
    imageInfo.extent = {extent.width, extent.height, 1};
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkResult result = vkCreateImage(device, &imageInfo, nullptr, image);
    if (result != VK_SUCCESS) return result;

    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(device, *image, &requirements);
    uint32_t memoryType = 0;
    VkMemoryPropertyFlags memoryFlags = 0;
    if (!findMemoryType(physical, requirements.memoryTypeBits, 0,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &memoryType, &memoryFlags)) {
        return VK_ERROR_MEMORY_MAP_FAILED;
    }
    (void)memoryFlags;
    VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = memoryType;
    result = vkAllocateMemory(device, &allocation, nullptr, memory);
    if (result != VK_SUCCESS) return result;
    result = vkBindImageMemory(device, *image, *memory, 0);
    if (result != VK_SUCCESS) return result;

    VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    viewInfo.image = *image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = depthFormat;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.layerCount = 1;
    result = vkCreateImageView(device, &viewInfo, nullptr, view);
    if (result == VK_SUCCESS) *selectedFormat = depthFormat;
    return result;
}

struct SceneVertex {
    float position[3];
    float color[3];
};

static const SceneVertex kCubeVertices[] = {
    {{-0.8f,-0.8f, 0.8f},{1.0f,0.25f,0.20f}}, {{ 0.8f,-0.8f, 0.8f},{1.0f,0.45f,0.20f}},
    {{ 0.8f, 0.8f, 0.8f},{1.0f,0.75f,0.25f}}, {{-0.8f, 0.8f, 0.8f},{1.0f,0.40f,0.25f}},
    {{ 0.8f,-0.8f,-0.8f},{0.15f,0.55f,1.0f}}, {{-0.8f,-0.8f,-0.8f},{0.20f,0.75f,1.0f}},
    {{-0.8f, 0.8f,-0.8f},{0.35f,0.85f,1.0f}}, {{ 0.8f, 0.8f,-0.8f},{0.15f,0.65f,0.95f}},
    {{-0.8f, 0.8f, 0.8f},{0.20f,0.85f,0.45f}}, {{ 0.8f, 0.8f, 0.8f},{0.30f,1.0f,0.50f}},
    {{ 0.8f, 0.8f,-0.8f},{0.20f,0.65f,0.35f}}, {{-0.8f, 0.8f,-0.8f},{0.25f,0.75f,0.40f}},
    {{-0.8f,-0.8f,-0.8f},{0.85f,0.25f,0.85f}}, {{ 0.8f,-0.8f,-0.8f},{0.95f,0.30f,0.75f}},
    {{ 0.8f,-0.8f, 0.8f},{0.80f,0.20f,0.70f}}, {{-0.8f,-0.8f, 0.8f},{0.90f,0.25f,0.90f}},
    {{-0.8f,-0.8f,-0.8f},{0.95f,0.65f,0.15f}}, {{-0.8f,-0.8f, 0.8f},{1.0f,0.75f,0.20f}},
    {{-0.8f, 0.8f, 0.8f},{0.85f,0.55f,0.10f}}, {{-0.8f, 0.8f,-0.8f},{0.95f,0.70f,0.20f}},
    {{ 0.8f,-0.8f, 0.8f},{0.15f,0.85f,0.85f}}, {{ 0.8f,-0.8f,-0.8f},{0.20f,0.70f,0.85f}},
    {{ 0.8f, 0.8f,-0.8f},{0.15f,0.60f,0.75f}}, {{ 0.8f, 0.8f, 0.8f},{0.20f,0.90f,0.90f}}
};

static std::array<float, 16> multiplyMatrix(const std::array<float, 16>& left,
                                                const std::array<float, 16>& right) {
    std::array<float, 16> result{};
    for (uint32_t column = 0; column < 4; ++column) {
        for (uint32_t row = 0; row < 4; ++row) {
            for (uint32_t k = 0; k < 4; ++k) {
                result[column * 4 + row] += left[k * 4 + row] * right[column * 4 + k];
            }
        }
    }
    return result;
}

static const uint16_t kCubeIndices[] = {
     0, 1, 2, 2, 3, 0,  4, 5, 6, 6, 7, 4,
     8, 9,10,10,11, 8, 12,13,14,14,15,12,
    16,17,18,18,19,16, 20,21,22,22,23,20
};

extern "C" JNIEXPORT jstring JNICALL
Java_com_siwadroid_MainActivity_nativeRenderFrame(JNIEnv* env, jclass, jobject surfaceObject) {
    if (!surfaceObject) return env->NewStringUTF("Renderer: no Android surface.");
    ANativeWindow* window = ANativeWindow_fromSurface(env, surfaceObject);
    if (!window) return env->NewStringUTF("Renderer: could not acquire Android native window.");

    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkRenderPass renderPass = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkShaderModule vertexShader = VK_NULL_HANDLE;
    VkShaderModule fragmentShader = VK_NULL_HANDLE;
    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkSemaphore acquired = VK_NULL_HANDLE;
    VkSemaphore rendered = VK_NULL_HANDLE;
    VkBuffer vertexBuffer = VK_NULL_HANDLE;
    VkBuffer indexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory vertexMemory = VK_NULL_HANDLE;
    VkDeviceMemory indexMemory = VK_NULL_HANDLE;
    VkImage depthImage = VK_NULL_HANDLE;
    VkDeviceMemory depthMemory = VK_NULL_HANDLE;
    VkImageView depthView = VK_NULL_HANDLE;
    VkFormat depthFormat = VK_FORMAT_UNDEFINED;
    std::vector<VkImageView> colorViews;
    std::vector<VkFramebuffer> framebuffers;
    std::vector<VkCommandBuffer> commands;
    std::string message = "Renderer: unknown failure.";

    auto cleanup = [&]() {
        if (device) vkDeviceWaitIdle(device);
        for (VkFramebuffer framebuffer : framebuffers)
            if (framebuffer) vkDestroyFramebuffer(device, framebuffer, nullptr);
        if (pipeline) vkDestroyPipeline(device, pipeline, nullptr);
        if (pipelineLayout) vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        if (vertexShader) vkDestroyShaderModule(device, vertexShader, nullptr);
        if (fragmentShader) vkDestroyShaderModule(device, fragmentShader, nullptr);
        if (renderPass) vkDestroyRenderPass(device, renderPass, nullptr);
        for (VkImageView view : colorViews)
            if (view) vkDestroyImageView(device, view, nullptr);
        if (depthView) vkDestroyImageView(device, depthView, nullptr);
        if (depthImage) vkDestroyImage(device, depthImage, nullptr);
        if (depthMemory) vkFreeMemory(device, depthMemory, nullptr);
        if (vertexBuffer) vkDestroyBuffer(device, vertexBuffer, nullptr);
        if (vertexMemory) vkFreeMemory(device, vertexMemory, nullptr);
        if (indexBuffer) vkDestroyBuffer(device, indexBuffer, nullptr);
        if (indexMemory) vkFreeMemory(device, indexMemory, nullptr);
        if (acquired) vkDestroySemaphore(device, acquired, nullptr);
        if (rendered) vkDestroySemaphore(device, rendered, nullptr);
        if (commandPool) vkDestroyCommandPool(device, commandPool, nullptr);
        if (swapchain) vkDestroySwapchainKHR(device, swapchain, nullptr);
        if (device) vkDestroyDevice(device, nullptr);
        if (surface) vkDestroySurfaceKHR(instance, surface, nullptr);
        if (instance) vkDestroyInstance(instance, nullptr);
        ANativeWindow_release(window);
    };

    uint32_t instanceExtensionCount = 0;
    VkResult result = vkEnumerateInstanceExtensionProperties(nullptr, &instanceExtensionCount, nullptr);
    if (result != VK_SUCCESS || instanceExtensionCount == 0) {
        message = "Renderer: Vulkan instance extensions could not be enumerated.";
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    std::vector<VkExtensionProperties> instanceExtensions(instanceExtensionCount);
    result = vkEnumerateInstanceExtensionProperties(nullptr, &instanceExtensionCount, instanceExtensions.data());
    if (result != VK_SUCCESS || !hasExtension(instanceExtensions, VK_KHR_SURFACE_EXTENSION_NAME)
            || !hasExtension(instanceExtensions, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME)) {
        message = "Renderer: required Android surface extensions are unavailable.";
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    const char* instanceExtensionsEnabled[] = {
        VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
    };
    VkApplicationInfo application{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    application.pApplicationName = "SiwaDroid 3D Vulkan Test";
    application.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo instanceCreate{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    instanceCreate.pApplicationInfo = &application;
    instanceCreate.enabledExtensionCount = 2;
    instanceCreate.ppEnabledExtensionNames = instanceExtensionsEnabled;
    result = vkCreateInstance(&instanceCreate, nullptr, &instance);
    if (result != VK_SUCCESS) {
        message = vkFailure("vkCreateInstance", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    auto createAndroidSurface = reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(
        vkGetInstanceProcAddr(instance, "vkCreateAndroidSurfaceKHR"));
    if (!createAndroidSurface) {
        message = "Renderer: Android Vulkan surface entry point is unavailable.";
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    VkAndroidSurfaceCreateInfoKHR androidSurface{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
    androidSurface.window = window;
    result = createAndroidSurface(instance, &androidSurface, nullptr, &surface);
    if (result != VK_SUCCESS) {
        message = vkFailure("vkCreateAndroidSurfaceKHR", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    uint32_t physicalCount = 0;
    result = vkEnumeratePhysicalDevices(instance, &physicalCount, nullptr);
    if (result != VK_SUCCESS || physicalCount == 0) {
        message = "Renderer: no Vulkan physical device is available.";
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    std::vector<VkPhysicalDevice> physicalDevices(physicalCount);
    result = vkEnumeratePhysicalDevices(instance, &physicalCount, physicalDevices.data());
    if (result != VK_SUCCESS) {
        message = vkFailure("vkEnumeratePhysicalDevices", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    uint32_t queueFamily = UINT32_MAX;
    for (VkPhysicalDevice candidate : physicalDevices) {
        uint32_t extensionCount = 0;
        result = vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount, nullptr);
        if (result != VK_SUCCESS || extensionCount == 0) continue;
        std::vector<VkExtensionProperties> extensions(extensionCount);
        result = vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount, extensions.data());
        if (result != VK_SUCCESS || !hasExtension(extensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) continue;

        uint32_t queueCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queueCount, nullptr);
        if (queueCount == 0) continue;
        std::vector<VkQueueFamilyProperties> queueProperties(queueCount);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queueCount, queueProperties.data());
        for (uint32_t i = 0; i < queueCount; ++i) {
            if ((queueProperties[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0) continue;
            VkBool32 presentSupported = VK_FALSE;
            VkResult supportResult = vkGetPhysicalDeviceSurfaceSupportKHR(
                candidate, i, surface, &presentSupported);
            if (supportResult == VK_SUCCESS && presentSupported) {
                physical = candidate;
                queueFamily = i;
                break;
            }
        }
        if (physical != VK_NULL_HANDLE) break;
    }
    if (physical == VK_NULL_HANDLE) {
        message = "Renderer: no queue supports both graphics and Android surface presentation.";
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    VkSurfaceCapabilitiesKHR capabilities{};
    result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &capabilities);
    if (result != VK_SUCCESS) {
        message = vkFailure("vkGetPhysicalDeviceSurfaceCapabilitiesKHR", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    if ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0) {
        message = "Renderer: surface images do not support color-attachment usage.";
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    uint32_t formatCount = 0;
    uint32_t presentModeCount = 0;
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &formatCount, nullptr);
    if (result != VK_SUCCESS || formatCount == 0) {
        message = "Renderer: no usable Android surface format was reported.";
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    result = vkGetPhysicalDeviceSurfacePresentModesKHR(physical, surface, &presentModeCount, nullptr);
    if (result != VK_SUCCESS || presentModeCount == 0) {
        message = "Renderer: no Android surface presentation mode was reported.";
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    std::vector<VkPresentModeKHR> presentModes(presentModeCount);
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &formatCount, formats.data());
    if (result != VK_SUCCESS || formats.empty()) {
        message = vkFailure("surface format enumeration", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    result = vkGetPhysicalDeviceSurfacePresentModesKHR(physical, surface, &presentModeCount, presentModes.data());
    if (result != VK_SUCCESS || presentModes.empty()
            || std::find(presentModes.begin(), presentModes.end(), VK_PRESENT_MODE_FIFO_KHR) == presentModes.end()) {
        message = "Renderer: required FIFO presentation mode is unavailable.";
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    VkSurfaceFormatKHR chosenFormat = formats[0];
    if (formats.size() == 1 && formats[0].format == VK_FORMAT_UNDEFINED) {
        chosenFormat.format = VK_FORMAT_B8G8R8A8_UNORM;
    } else {
        for (const auto& format : formats) {
            if (format.format == VK_FORMAT_B8G8R8A8_UNORM || format.format == VK_FORMAT_R8G8B8A8_UNORM
                    || format.format == VK_FORMAT_B8G8R8A8_SRGB || format.format == VK_FORMAT_R8G8B8A8_SRGB) {
                chosenFormat = format;
                break;
            }
        }
    }

    VkExtent2D extent = capabilities.currentExtent;
    if (extent.width == UINT32_MAX) {
        const int32_t windowWidth = ANativeWindow_getWidth(window);
        const int32_t windowHeight = ANativeWindow_getHeight(window);
        if (windowWidth <= 0 || windowHeight <= 0) {
            message = "Renderer: Android surface has zero size.";
            cleanup(); return env->NewStringUTF(message.c_str());
        }
        extent.width = std::clamp(static_cast<uint32_t>(windowWidth),
                                  capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        extent.height = std::clamp(static_cast<uint32_t>(windowHeight),
                                   capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    }
    if (extent.width == 0 || extent.height == 0) {
        message = "Renderer: Android surface has zero size.";
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    float queuePriority = 1.0f;
    VkDeviceQueueCreateInfo queueCreate{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queueCreate.queueFamilyIndex = queueFamily;
    queueCreate.queueCount = 1;
    queueCreate.pQueuePriorities = &queuePriority;
    const char* deviceExtensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo deviceCreate{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    deviceCreate.queueCreateInfoCount = 1;
    deviceCreate.pQueueCreateInfos = &queueCreate;
    deviceCreate.enabledExtensionCount = 1;
    deviceCreate.ppEnabledExtensionNames = deviceExtensions;
    result = vkCreateDevice(physical, &deviceCreate, nullptr, &device);
    if (result != VK_SUCCESS) {
        message = vkFailure("vkCreateDevice", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    vkGetDeviceQueue(device, queueFamily, 0, &queue);
    if (queue == VK_NULL_HANDLE) {
        message = "Renderer: graphics queue acquisition failed.";
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    uint32_t imageCount = std::max(capabilities.minImageCount + 1, 2u);
    if (capabilities.maxImageCount != 0 && imageCount > capabilities.maxImageCount)
        imageCount = capabilities.maxImageCount;
    VkCompositeAlphaFlagBitsKHR compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if ((capabilities.supportedCompositeAlpha & compositeAlpha) == 0) {
        const VkCompositeAlphaFlagBitsKHR choices[] = {
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
        };
        bool selected = false;
        for (VkCompositeAlphaFlagBitsKHR choice : choices) {
            if (capabilities.supportedCompositeAlpha & choice) {
                compositeAlpha = choice;
                selected = true;
                break;
            }
        }
        if (!selected) {
            message = "Renderer: no supported composite-alpha mode is available.";
            cleanup(); return env->NewStringUTF(message.c_str());
        }
    }

    VkSwapchainCreateInfoKHR swapchainCreate{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    swapchainCreate.surface = surface;
    swapchainCreate.minImageCount = imageCount;
    swapchainCreate.imageFormat = chosenFormat.format;
    swapchainCreate.imageColorSpace = chosenFormat.colorSpace;
    swapchainCreate.imageExtent = extent;
    swapchainCreate.imageArrayLayers = 1;
    swapchainCreate.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    swapchainCreate.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    swapchainCreate.preTransform = capabilities.currentTransform;
    swapchainCreate.compositeAlpha = compositeAlpha;
    swapchainCreate.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    swapchainCreate.clipped = VK_TRUE;
    result = vkCreateSwapchainKHR(device, &swapchainCreate, nullptr, &swapchain);
    if (result != VK_SUCCESS) {
        message = vkFailure("vkCreateSwapchainKHR", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    uint32_t swapchainImageCount = 0;
    result = vkGetSwapchainImagesKHR(device, swapchain, &swapchainImageCount, nullptr);
    if (result != VK_SUCCESS || swapchainImageCount == 0) {
        message = "Renderer: swapchain returned no images.";
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    std::vector<VkImage> swapchainImages(swapchainImageCount);
    result = vkGetSwapchainImagesKHR(device, swapchain, &swapchainImageCount, swapchainImages.data());
    if (result != VK_SUCCESS || swapchainImageCount == 0) {
        message = vkFailure("vkGetSwapchainImagesKHR", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    VkFormat selectedDepthFormat = VK_FORMAT_UNDEFINED;
    result = createDepthResources(physical, device, extent, &depthImage, &depthMemory,
                                  &depthView, &selectedDepthFormat);
    if (result != VK_SUCCESS) {
        message = vkFailure("depth resource creation", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    depthFormat = selectedDepthFormat;

    colorViews.resize(swapchainImageCount);
    for (uint32_t i = 0; i < swapchainImageCount; ++i) {
        VkImageViewCreateInfo viewCreate{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        viewCreate.image = swapchainImages[i];
        viewCreate.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewCreate.format = chosenFormat.format;
        viewCreate.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        viewCreate.subresourceRange.levelCount = 1;
        viewCreate.subresourceRange.layerCount = 1;
        result = vkCreateImageView(device, &viewCreate, nullptr, &colorViews[i]);
        if (result != VK_SUCCESS) {
            message = vkFailure("vkCreateImageView", result);
            cleanup(); return env->NewStringUTF(message.c_str());
        }
    }

    VkAttachmentDescription attachments[2]{};
    attachments[0].format = chosenFormat.format;
    attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
    attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachments[0].finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    attachments[1].format = depthFormat;
    attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
    attachments[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentReference colorReference{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference depthReference{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorReference;
    subpass.pDepthStencilAttachment = &depthReference;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
            | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.dstStageMask = dependency.srcStageMask;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT
            | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo renderPassCreate{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    renderPassCreate.attachmentCount = 2;
    renderPassCreate.pAttachments = attachments;
    renderPassCreate.subpassCount = 1;
    renderPassCreate.pSubpasses = &subpass;
    renderPassCreate.dependencyCount = 1;
    renderPassCreate.pDependencies = &dependency;
    result = vkCreateRenderPass(device, &renderPassCreate, nullptr, &renderPass);
    if (result != VK_SUCCESS) {
        message = vkFailure("vkCreateRenderPass", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    VkShaderModuleCreateInfo vertexShaderCreate{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    vertexShaderCreate.codeSize = kSiwaVertexShaderBytes;
    vertexShaderCreate.pCode = kSiwaVertexShader;
    result = vkCreateShaderModule(device, &vertexShaderCreate, nullptr, &vertexShader);
    if (result != VK_SUCCESS) {
        message = vkFailure("vertex shader module", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    VkShaderModuleCreateInfo fragmentShaderCreate{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    fragmentShaderCreate.codeSize = kSiwaFragmentShaderBytes;
    fragmentShaderCreate.pCode = kSiwaFragmentShader;
    result = vkCreateShaderModule(device, &fragmentShaderCreate, nullptr, &fragmentShader);
    if (result != VK_SUCCESS) {
        message = vkFailure("fragment shader module", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    VkPushConstantRange pushConstant{};
    pushConstant.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    pushConstant.offset = 0;
    pushConstant.size = 16u * sizeof(float);
    VkPipelineLayoutCreateInfo pipelineLayoutCreate{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pipelineLayoutCreate.pushConstantRangeCount = 1;
    pipelineLayoutCreate.pPushConstantRanges = &pushConstant;
    result = vkCreatePipelineLayout(device, &pipelineLayoutCreate, nullptr, &pipelineLayout);
    if (result != VK_SUCCESS) {
        message = vkFailure("vkCreatePipelineLayout", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    VkPipelineShaderStageCreateInfo shaderStages[2]{};
    shaderStages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shaderStages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    shaderStages[0].module = vertexShader;
    shaderStages[0].pName = "main";
    shaderStages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shaderStages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    shaderStages[1].module = fragmentShader;
    shaderStages[1].pName = "main";

    VkVertexInputBindingDescription vertexBinding{};
    vertexBinding.binding = 0;
    vertexBinding.stride = sizeof(SceneVertex);
    vertexBinding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    VkVertexInputAttributeDescription attributes[2]{};
    attributes[0].location = 0;
    attributes[0].binding = 0;
    attributes[0].format = VK_FORMAT_R32G32B32_SFLOAT;
    attributes[0].offset = offsetof(SceneVertex, position);
    attributes[1].location = 1;
    attributes[1].binding = 0;
    attributes[1].format = VK_FORMAT_R32G32B32_SFLOAT;
    attributes[1].offset = offsetof(SceneVertex, color);
    VkPipelineVertexInputStateCreateInfo vertexInput{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vertexInput.vertexBindingDescriptionCount = 1;
    vertexInput.pVertexBindingDescriptions = &vertexBinding;
    vertexInput.vertexAttributeDescriptionCount = 2;
    vertexInput.pVertexAttributeDescriptions = attributes;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkViewport viewport{};
    viewport.width = static_cast<float>(extent.width);
    viewport.height = static_cast<float>(extent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    VkRect2D scissor{{0, 0}, extent};
    VkPipelineViewportStateCreateInfo viewportState{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewportState.viewportCount = 1;
    viewportState.pViewports = &viewport;
    viewportState.scissorCount = 1;
    viewportState.pScissors = &scissor;

    VkPipelineRasterizationStateCreateInfo rasterization{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rasterization.depthClampEnable = VK_FALSE;
    rasterization.rasterizerDiscardEnable = VK_FALSE;
    rasterization.polygonMode = VK_POLYGON_MODE_FILL;
    rasterization.cullMode = VK_CULL_MODE_NONE;
    rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterization.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisampling{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo depthState{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depthState.depthTestEnable = VK_TRUE;
    depthState.depthWriteEnable = VK_TRUE;
    depthState.depthCompareOp = VK_COMPARE_OP_LESS;
    depthState.depthBoundsTestEnable = VK_FALSE;
    depthState.stencilTestEnable = VK_FALSE;

    VkPipelineColorBlendAttachmentState blendAttachment{};
    blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT
            | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo colorBlend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    colorBlend.attachmentCount = 1;
    colorBlend.pAttachments = &blendAttachment;

    VkGraphicsPipelineCreateInfo pipelineCreate{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pipelineCreate.stageCount = 2;
    pipelineCreate.pStages = shaderStages;
    pipelineCreate.pVertexInputState = &vertexInput;
    pipelineCreate.pInputAssemblyState = &inputAssembly;
    pipelineCreate.pViewportState = &viewportState;
    pipelineCreate.pRasterizationState = &rasterization;
    pipelineCreate.pMultisampleState = &multisampling;
    pipelineCreate.pDepthStencilState = &depthState;
    pipelineCreate.pColorBlendState = &colorBlend;
    pipelineCreate.layout = pipelineLayout;
    pipelineCreate.renderPass = renderPass;
    pipelineCreate.subpass = 0;
    pipelineCreate.basePipelineIndex = -1;
    result = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineCreate, nullptr, &pipeline);
    if (result != VK_SUCCESS) {
        message = vkFailure("vkCreateGraphicsPipelines", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    result = createHostBuffer(physical, device, sizeof(kCubeVertices),
                              VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, kCubeVertices,
                              &vertexBuffer, &vertexMemory);
    if (result != VK_SUCCESS) {
        message = vkFailure("vertex buffer upload", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    result = createHostBuffer(physical, device, sizeof(kCubeIndices),
                              VK_BUFFER_USAGE_INDEX_BUFFER_BIT, kCubeIndices,
                              &indexBuffer, &indexMemory);
    if (result != VK_SUCCESS) {
        message = vkFailure("index buffer upload", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    VkCommandPoolCreateInfo commandPoolCreate{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    commandPoolCreate.queueFamilyIndex = queueFamily;
    result = vkCreateCommandPool(device, &commandPoolCreate, nullptr, &commandPool);
    if (result != VK_SUCCESS) {
        message = vkFailure("vkCreateCommandPool", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    framebuffers.resize(swapchainImageCount);
    for (uint32_t i = 0; i < swapchainImageCount; ++i) {
        VkImageView attachmentsForFramebuffer[] = {colorViews[i], depthView};
        VkFramebufferCreateInfo framebufferCreate{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        framebufferCreate.renderPass = renderPass;
        framebufferCreate.attachmentCount = 2;
        framebufferCreate.pAttachments = attachmentsForFramebuffer;
        framebufferCreate.width = extent.width;
        framebufferCreate.height = extent.height;
        framebufferCreate.layers = 1;
        result = vkCreateFramebuffer(device, &framebufferCreate, nullptr, &framebuffers[i]);
        if (result != VK_SUCCESS) {
            message = vkFailure("vkCreateFramebuffer", result);
            cleanup(); return env->NewStringUTF(message.c_str());
        }
    }

    VkCommandBufferAllocateInfo commandAllocate{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    commandAllocate.commandPool = commandPool;
    commandAllocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    commandAllocate.commandBufferCount = swapchainImageCount;
    commands.resize(swapchainImageCount);
    result = vkAllocateCommandBuffers(device, &commandAllocate, commands.data());
    if (result != VK_SUCCESS) {
        message = vkFailure("vkAllocateCommandBuffers", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    const float nearPlane = 0.1f;
    const float farPlane = 10.0f;
    const float focalLength = 1.8f;
    const float aspect = static_cast<float>(extent.width) / static_cast<float>(extent.height);
    const float yaw = 0.62f;
    const float pitch = 0.42f;
    const float cy = std::cos(yaw), sy = std::sin(yaw);
    const float cx = std::cos(pitch), sx = std::sin(pitch);
    const std::array<float, 16> projection = {
        focalLength / aspect, 0.0f, 0.0f, 0.0f,
        0.0f, focalLength, 0.0f, 0.0f,
        0.0f, 0.0f, farPlane / (nearPlane - farPlane), -1.0f,
        0.0f, 0.0f, (farPlane * nearPlane) / (nearPlane - farPlane), 0.0f
    };
    const std::array<float, 16> translation = {
        1.0f,0.0f,0.0f,0.0f, 0.0f,1.0f,0.0f,0.0f,
        0.0f,0.0f,1.0f,0.0f, 0.0f,0.0f,-3.0f,1.0f
    };
    const std::array<float, 16> rotateY = {
        cy,0.0f,-sy,0.0f, 0.0f,1.0f,0.0f,0.0f,
        sy,0.0f,cy,0.0f, 0.0f,0.0f,0.0f,1.0f
    };
    const std::array<float, 16> rotateX = {
        1.0f,0.0f,0.0f,0.0f, 0.0f,cx,sx,0.0f,
        0.0f,-sx,cx,0.0f, 0.0f,0.0f,0.0f,1.0f
    };
    const std::array<float, 16> modelView = multiplyMatrix(
        translation, multiplyMatrix(rotateY, rotateX));
    const std::array<float, 16> mvp = multiplyMatrix(projection, modelView);

    for (uint32_t i = 0; i < swapchainImageCount; ++i) {
        VkCommandBufferBeginInfo commandBegin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        result = vkBeginCommandBuffer(commands[i], &commandBegin);
        if (result != VK_SUCCESS) {
            message = vkFailure("vkBeginCommandBuffer", result);
            cleanup(); return env->NewStringUTF(message.c_str());
        }
        VkClearValue clearValues[2]{};
        clearValues[0].color = {{0.025f, 0.045f, 0.085f, 1.0f}};
        clearValues[1].depthStencil = {1.0f, 0};
        VkRenderPassBeginInfo renderBegin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        renderBegin.renderPass = renderPass;
        renderBegin.framebuffer = framebuffers[i];
        renderBegin.renderArea.extent = extent;
        renderBegin.clearValueCount = 2;
        renderBegin.pClearValues = clearValues;
        vkCmdBeginRenderPass(commands[i], &renderBegin, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdBindPipeline(commands[i], VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        const VkDeviceSize vertexOffset = 0;
        vkCmdBindVertexBuffers(commands[i], 0, 1, &vertexBuffer, &vertexOffset);
        vkCmdBindIndexBuffer(commands[i], indexBuffer, 0, VK_INDEX_TYPE_UINT16);
        vkCmdPushConstants(commands[i], pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT,
                           0, static_cast<uint32_t>(sizeof(mvp)), mvp.data());
        vkCmdDrawIndexed(commands[i], static_cast<uint32_t>(sizeof(kCubeIndices) / sizeof(kCubeIndices[0])),
                         1, 0, 0, 0);
        vkCmdEndRenderPass(commands[i]);
        result = vkEndCommandBuffer(commands[i]);
        if (result != VK_SUCCESS) {
            message = vkFailure("vkEndCommandBuffer", result);
            cleanup(); return env->NewStringUTF(message.c_str());
        }
    }

    VkSemaphoreCreateInfo semaphoreCreate{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    result = vkCreateSemaphore(device, &semaphoreCreate, nullptr, &acquired);
    if (result == VK_SUCCESS)
        result = vkCreateSemaphore(device, &semaphoreCreate, nullptr, &rendered);
    if (result != VK_SUCCESS) {
        message = vkFailure("vkCreateSemaphore", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    uint32_t imageIndex = 0;
    result = vkAcquireNextImageKHR(device, swapchain, 5ULL * 1000ULL * 1000ULL * 1000ULL,
                                   acquired, VK_NULL_HANDLE, &imageIndex);
    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        message = vkFailure("vkAcquireNextImageKHR", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }
    if (imageIndex >= commands.size()) {
        message = "Renderer: acquired image index is outside the swapchain range.";
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &acquired;
    submit.pWaitDstStageMask = &waitStage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &commands[imageIndex];
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &rendered;
    result = vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE);
    if (result != VK_SUCCESS) {
        message = vkFailure("vkQueueSubmit", result);
        cleanup(); return env->NewStringUTF(message.c_str());
    }

    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &rendered;
    present.swapchainCount = 1;
    present.pSwapchains = &swapchain;
    present.pImageIndices = &imageIndex;
    result = vkQueuePresentKHR(queue, &present);
    if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR) {
        VkResult idleResult = vkQueueWaitIdle(queue);
        if (idleResult == VK_SUCCESS) {
            message = "VULKAN 3D DRAW TEST: PASS\nRendered and presented a depth-tested, vertex-colored 3D cube.\nSurface: "
                    + std::to_string(extent.width) + " x " + std::to_string(extent.height)
                    + "\nSwapchain images: " + std::to_string(swapchainImageCount)
                    + "\nDepth format: " + std::to_string(depthFormat)
                    + "\nDraw calls: 1 (36 indexed vertices)\nShader model: Vulkan 1.0 SPIR-V.";
        } else {
            message = vkFailure("vkQueueWaitIdle", idleResult);
        }
    } else {
        message = vkFailure("vkQueuePresentKHR", result);
    }

    cleanup();
    return env->NewStringUTF(message.c_str());
}

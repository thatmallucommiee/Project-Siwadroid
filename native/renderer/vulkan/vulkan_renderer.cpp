#include "renderer/vulkan/vulkan_renderer.h"
#include "triangle_shaders.h"
#include "renderer/vulkan/siwamesh_loader.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <chrono>
#include <cmath>
#include <android/log.h>
#include <vector>

namespace siwadroid {
namespace {
constexpr const char* kLogTag = "SiwaDroidNative";
constexpr const char* kSwapchainExtension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;

using Matrix4 = std::array<float, 16>;

Matrix4 multiply(const Matrix4& a, const Matrix4& b) {
    Matrix4 out{};
    for (std::size_t column=0; column<4; ++column)
        for (std::size_t row=0; row<4; ++row)
            for (std::size_t k=0; k<4; ++k)
                out[column*4+row] += a[k*4+row] * b[column*4+k];
    return out;
}

Matrix4 perspective(float aspect) {
    constexpr float nearPlane=0.1F, farPlane=100.0F;
    const float f=1.0F/std::tan(0.78539816339F*0.5F);
    Matrix4 m{};
    m[0]=f/aspect; m[5]=f;
    m[10]=farPlane/(nearPlane-farPlane);
    m[11]=-1.0F;
    m[14]=(farPlane*nearPlane)/(nearPlane-farPlane);
    return m;
}

Matrix4 lookAt(float eyeX,float eyeY,float eyeZ,float targetX,float targetY,float targetZ) {
    const auto normalize=[](float x,float y,float z) {
        const float length=std::sqrt(x*x+y*y+z*z);
        return std::array<float,3>{x/length,y/length,z/length};
    };
    const auto cross=[](const std::array<float,3>& a,const std::array<float,3>& b) {
        return std::array<float,3>{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
    };
    const auto forward=normalize(targetX-eyeX,targetY-eyeY,targetZ-eyeZ);
    const auto sideVector=cross(forward,{0.0F,1.0F,0.0F});
    const auto side=normalize(sideVector[0],sideVector[1],sideVector[2]);
    const auto up=cross(side,forward);
    Matrix4 m{};
    m[0]=side[0]; m[1]=up[0]; m[2]=-forward[0];
    m[4]=side[1]; m[5]=up[1]; m[6]=-forward[1];
    m[8]=side[2]; m[9]=up[2]; m[10]=-forward[2];
    m[12]=-(side[0]*eyeX+side[1]*eyeY+side[2]*eyeZ);
    m[13]=-(up[0]*eyeX+up[1]*eyeY+up[2]*eyeZ);
    m[14]=forward[0]*eyeX+forward[1]*eyeY+forward[2]*eyeZ;
    m[15]=1.0F;
    return m;
}

Matrix4 modelTransform(float seconds) {
    const float yaw=seconds*0.35F, pitch=std::sin(seconds*0.22F)*0.12F;
    Matrix4 m{};
    const float cy=std::cos(yaw), sy=std::sin(yaw), cx=std::cos(pitch), sx=std::sin(pitch);
    m[0]=cy; m[1]=sx*sy; m[2]=-cx*sy;
    m[4]=0.0F; m[5]=cx; m[6]=sx;
    m[8]=sy; m[9]=-sx*cy; m[10]=cx*cy; m[15]=1.0F;
    return m;
}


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

bool VulkanRenderer::initialize(ANativeWindow* window, AAssetManager* assets) {
    window_ = window;
    assets_ = assets;
    animationStart_ = std::chrono::steady_clock::now();
    metricsStart_ = {};
    metricsFrames_ = 0;
    lastError_.clear();
    if (window_ == nullptr) {
        lastError_ = "Android window is null";
        return false;
    }
    if (!createInstance() || !selectPhysicalDevice() || !createDevice() || !createMeshBuffers() || !createTextureResources() || !createSwapchain()) {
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
    if ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0) {
        lastError_ = "Surface images do not support color-attachment usage";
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
    info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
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

    if (!createDepthResources()) return false;
    if (!createGraphicsResources()) return false;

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


bool VulkanRenderer::createGraphicsResources() {
    VkAttachmentDescription attachment{};
    attachment.format = swapchainFormat_;
    attachment.samples = VK_SAMPLE_COUNT_1_BIT;
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentDescription depthAttachment{};
    depthAttachment.format = depthFormat_;
    depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentReference colorRef{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference depthRef{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    const std::array<VkAttachmentDescription, 2> attachments{attachment, depthAttachment};

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorRef;
    subpass.pDepthStencilAttachment = &depthRef;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.srcAccessMask = 0;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo rpInfo{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rpInfo.attachmentCount = static_cast<std::uint32_t>(attachments.size());
    rpInfo.pAttachments = attachments.data();
    rpInfo.subpassCount = 1;
    rpInfo.pSubpasses = &subpass;
    rpInfo.dependencyCount = 1;
    rpInfo.pDependencies = &dependency;
    VkResult result = vkCreateRenderPass(device_, &rpInfo, nullptr, &renderPass_);
    if (result != VK_SUCCESS) {
        lastError_ = "vkCreateRenderPass failed: " + std::to_string(result);
        return false;
    }

    const auto makeShader = [this](const std::uint32_t* code, std::size_t bytes, VkShaderModule* module) {
        VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        info.codeSize = bytes;
        info.pCode = code;
        const VkResult shaderResult = vkCreateShaderModule(device_, &info, nullptr, module);
        if (shaderResult != VK_SUCCESS) {
            lastError_ = "vkCreateShaderModule failed: " + std::to_string(shaderResult);
            return false;
        }
        return true;
    };

    VkShaderModule vertex = VK_NULL_HANDLE;
    VkShaderModule fragment = VK_NULL_HANDLE;
    if (!makeShader(shaders::kTriangleVertexShader.data(),
                    sizeof(shaders::kTriangleVertexShader), &vertex)) return false;
    if (!makeShader(shaders::kTriangleFragmentShader.data(),
                    sizeof(shaders::kTriangleFragmentShader), &fragment)) {
        vkDestroyShaderModule(device_, vertex, nullptr);
        return false;
    }

    const std::array<VkPipelineShaderStageCreateInfo, 2> stages{{
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0,
         VK_SHADER_STAGE_VERTEX_BIT, vertex, "main", nullptr},
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0,
         VK_SHADER_STAGE_FRAGMENT_BIT, fragment, "main", nullptr}
    }};
    using MeshVertex = SiwaMeshVertex;
    const VkVertexInputBindingDescription binding{0, sizeof(MeshVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    const std::array<VkVertexInputAttributeDescription, 3> attributes{{
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(MeshVertex, position))},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(MeshVertex, color))},
        {2, 0, VK_FORMAT_R32G32_SFLOAT, static_cast<std::uint32_t>(offsetof(MeshVertex, uv))}
    }};
    VkPipelineVertexInputStateCreateInfo vertexInput{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vertexInput.vertexBindingDescriptionCount = 1;
    vertexInput.pVertexBindingDescriptions = &binding;
    vertexInput.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(attributes.size());
    vertexInput.pVertexAttributeDescriptions = attributes.data();
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkViewport viewport{};
    viewport.width = static_cast<float>(swapchainExtent_.width);
    viewport.height = static_cast<float>(swapchainExtent_.height);
    viewport.minDepth = 0.0F;
    viewport.maxDepth = 1.0F;
    VkRect2D scissor{{0, 0}, swapchainExtent_};
    VkPipelineViewportStateCreateInfo viewportState{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewportState.viewportCount = 1;
    viewportState.pViewports = &viewport;
    viewportState.scissorCount = 1;
    viewportState.pScissors = &scissor;

    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.lineWidth = 1.0F;

    VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo depthState{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depthState.depthTestEnable = VK_TRUE;
    depthState.depthWriteEnable = VK_TRUE;
    depthState.depthCompareOp = VK_COMPARE_OP_LESS;
    depthState.minDepthBounds = 0.0F;
    depthState.maxDepthBounds = 1.0F;

    VkPipelineColorBlendAttachmentState blendAttachment{};
    blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                     VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = 1;
    blend.pAttachments = &blendAttachment;

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    pushRange.offset = 0;
    pushRange.size = sizeof(float) * 16;
    VkPipelineLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layoutInfo.setLayoutCount = 1;
    layoutInfo.pSetLayouts = &textureSetLayout_;
    layoutInfo.pushConstantRangeCount = 1;
    layoutInfo.pPushConstantRanges = &pushRange;
    result = vkCreatePipelineLayout(device_, &layoutInfo, nullptr, &pipelineLayout_);
    if (result == VK_SUCCESS) {
        VkGraphicsPipelineCreateInfo pipelineInfo{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        pipelineInfo.stageCount = static_cast<std::uint32_t>(stages.size());
        pipelineInfo.pStages = stages.data();
        pipelineInfo.pVertexInputState = &vertexInput;
        pipelineInfo.pInputAssemblyState = &assembly;
        pipelineInfo.pViewportState = &viewportState;
        pipelineInfo.pRasterizationState = &raster;
        pipelineInfo.pMultisampleState = &multisample;
        pipelineInfo.pDepthStencilState = &depthState;
        pipelineInfo.pColorBlendState = &blend;
        pipelineInfo.layout = pipelineLayout_;
        pipelineInfo.renderPass = renderPass_;
        pipelineInfo.subpass = 0;
        result = vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &graphicsPipeline_);
    }
    vkDestroyShaderModule(device_, fragment, nullptr);
    vkDestroyShaderModule(device_, vertex, nullptr);
    if (result != VK_SUCCESS) {
        lastError_ = "Graphics pipeline creation failed: " + std::to_string(result);
        return false;
    }

    swapchainImageViews_.reserve(swapchainImages_.size());
    framebuffers_.reserve(swapchainImages_.size());
    for (VkImage image : swapchainImages_) {
        VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        viewInfo.image = image;
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = swapchainFormat_;
        viewInfo.components = {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
                               VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY};
        viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VkImageView view = VK_NULL_HANDLE;
        result = vkCreateImageView(device_, &viewInfo, nullptr, &view);
        if (result != VK_SUCCESS) {
            lastError_ = "Swapchain image view creation failed: " + std::to_string(result);
            return false;
        }
        VkFramebufferCreateInfo fbInfo{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        fbInfo.renderPass = renderPass_;
        const std::array<VkImageView, 2> attachments{view, depthImageView_};
        fbInfo.attachmentCount = static_cast<std::uint32_t>(attachments.size());
        fbInfo.pAttachments = attachments.data();
        fbInfo.width = swapchainExtent_.width;
        fbInfo.height = swapchainExtent_.height;
        fbInfo.layers = 1;
        VkFramebuffer framebuffer = VK_NULL_HANDLE;
        result = vkCreateFramebuffer(device_, &fbInfo, nullptr, &framebuffer);
        if (result != VK_SUCCESS) {
            vkDestroyImageView(device_, view, nullptr);
            lastError_ = "Framebuffer creation failed: " + std::to_string(result);
            return false;
        }
        swapchainImageViews_.push_back(view);
        framebuffers_.push_back(framebuffer);
    }
    return true;
}

void VulkanRenderer::destroyGraphicsResources() {
    if (device_ == VK_NULL_HANDLE) return;
    for (VkFramebuffer framebuffer : framebuffers_) {
        if (framebuffer != VK_NULL_HANDLE) vkDestroyFramebuffer(device_, framebuffer, nullptr);
    }
    framebuffers_.clear();
    for (VkImageView view : swapchainImageViews_) {
        if (view != VK_NULL_HANDLE) vkDestroyImageView(device_, view, nullptr);
    }
    swapchainImageViews_.clear();
    if (graphicsPipeline_ != VK_NULL_HANDLE) vkDestroyPipeline(device_, graphicsPipeline_, nullptr);
    if (pipelineLayout_ != VK_NULL_HANDLE) vkDestroyPipelineLayout(device_, pipelineLayout_, nullptr);
    if (renderPass_ != VK_NULL_HANDLE) vkDestroyRenderPass(device_, renderPass_, nullptr);
    graphicsPipeline_ = VK_NULL_HANDLE;
    pipelineLayout_ = VK_NULL_HANDLE;
    renderPass_ = VK_NULL_HANDLE;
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


    std::array<VkClearValue, 2> clearValues{};
    clearValues[0].color = {{0.035F, 0.055F, 0.09F, 1.0F}};
    clearValues[1].depthStencil = {1.0F, 0};
    VkRenderPassBeginInfo renderBegin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    renderBegin.renderPass = renderPass_;
    renderBegin.framebuffer = framebuffers_[imageIndex];
    renderBegin.renderArea = {{0, 0}, swapchainExtent_};
    renderBegin.clearValueCount = static_cast<std::uint32_t>(clearValues.size());
    renderBegin.pClearValues = clearValues.data();
    vkCmdBeginRenderPass(commandBuffer_, &renderBegin, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, graphicsPipeline_);
    const auto now = std::chrono::steady_clock::now();
    const float elapsed = std::chrono::duration<float>(now - animationStart_).count();
    const float aspect = static_cast<float>(swapchainExtent_.width) /
                         static_cast<float>(swapchainExtent_.height);
    const Matrix4 view = lookAt(0.0F, 0.15F, 3.2F, 0.0F, 0.0F, 0.0F);
    const Matrix4 model = modelTransform(elapsed);
    const Matrix4 viewProjection = multiply(perspective(aspect), view);
    const Matrix4 mvp = multiply(viewProjection, model);
    vkCmdPushConstants(commandBuffer_, pipelineLayout_, VK_SHADER_STAGE_VERTEX_BIT, 0,
                       static_cast<std::uint32_t>(sizeof(mvp)), mvp.data());
    vkCmdBindDescriptorSets(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout_, 0, 1, &textureDescriptorSet_, 0, nullptr);
    const VkDeviceSize vertexOffset = 0;
    vkCmdBindVertexBuffers(commandBuffer_, 0, 1, &vertexBuffer_, &vertexOffset);
    vkCmdBindIndexBuffer(commandBuffer_, indexBuffer_, 0, VK_INDEX_TYPE_UINT32);
    vkCmdDrawIndexed(commandBuffer_, indexCount_, 1, 0, 0, 0);
    vkCmdEndRenderPass(commandBuffer_);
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

    const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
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
    ++metricsFrames_;
    if (metricsStart_ == std::chrono::steady_clock::time_point{}) metricsStart_ = now;
    const float metricsElapsed = std::chrono::duration<float>(now - metricsStart_).count();
    if (metricsElapsed >= 5.0F) {
        const float fps = static_cast<float>(metricsFrames_) / metricsElapsed;
        __android_log_print(ANDROID_LOG_INFO, kLogTag,
            "Renderer metrics: avg_fps=%.1f frame_ms=%.2f extent=%ux%u",
            fps, 1000.0F / (fps > 0.0F ? fps : 1.0F), swapchainExtent_.width, swapchainExtent_.height);
        metricsFrames_ = 0;
        metricsStart_ = now;
    }
    return true;
}


bool VulkanRenderer::createDepthResources() {
    VkFormatProperties formatProperties{};
    vkGetPhysicalDeviceFormatProperties(physicalDevice_, depthFormat_, &formatProperties);
    if ((formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) == 0) {
        depthFormat_ = VK_FORMAT_D16_UNORM;
        vkGetPhysicalDeviceFormatProperties(physicalDevice_, depthFormat_, &formatProperties);
        if ((formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) == 0) {
            lastError_ = "No supported depth attachment format found";
            return false;
        }
    }

    VkImageCreateInfo imageInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = depthFormat_;
    imageInfo.extent = {swapchainExtent_.width, swapchainExtent_.height, 1};
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkResult result = vkCreateImage(device_, &imageInfo, nullptr, &depthImage_);
    if (result != VK_SUCCESS) {
        lastError_ = "Depth image creation failed: " + std::to_string(result);
        return false;
    }

    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(device_, depthImage_, &requirements);
    VkPhysicalDeviceMemoryProperties memoryProperties{};
    vkGetPhysicalDeviceMemoryProperties(physicalDevice_, &memoryProperties);
    std::uint32_t memoryType = UINT32_MAX;
    for (std::uint32_t i = 0; i < memoryProperties.memoryTypeCount; ++i) {
        if ((requirements.memoryTypeBits & (1U << i)) != 0 &&
            (memoryProperties.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) != 0) {
            memoryType = i;
            break;
        }
    }
    if (memoryType == UINT32_MAX) {
        lastError_ = "No device-local memory type supports the depth image";
        return false;
    }
    VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = memoryType;
    result = vkAllocateMemory(device_, &allocation, nullptr, &depthMemory_);
    if (result != VK_SUCCESS) {
        lastError_ = "Depth image memory allocation failed: " + std::to_string(result);
        return false;
    }
    result = vkBindImageMemory(device_, depthImage_, depthMemory_, 0);
    if (result != VK_SUCCESS) {
        lastError_ = "Depth image memory binding failed: " + std::to_string(result);
        return false;
    }
    VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    viewInfo.image = depthImage_;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = depthFormat_;
    viewInfo.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
    result = vkCreateImageView(device_, &viewInfo, nullptr, &depthImageView_);
    if (result != VK_SUCCESS) {
        lastError_ = "Depth image view creation failed: " + std::to_string(result);
        return false;
    }
    return true;
}

void VulkanRenderer::destroyDepthResources() {
    if (device_ == VK_NULL_HANDLE) return;
    if (depthImageView_ != VK_NULL_HANDLE) vkDestroyImageView(device_, depthImageView_, nullptr);
    if (depthImage_ != VK_NULL_HANDLE) vkDestroyImage(device_, depthImage_, nullptr);
    if (depthMemory_ != VK_NULL_HANDLE) vkFreeMemory(device_, depthMemory_, nullptr);
    depthImageView_ = VK_NULL_HANDLE;
    depthImage_ = VK_NULL_HANDLE;
    depthMemory_ = VK_NULL_HANDLE;
}


std::uint32_t VulkanRenderer::findMemoryType(std::uint32_t typeBits, VkMemoryPropertyFlags properties) const {
    VkPhysicalDeviceMemoryProperties memory{};
    vkGetPhysicalDeviceMemoryProperties(physicalDevice_, &memory);
    for (std::uint32_t i = 0; i < memory.memoryTypeCount; ++i) {
        if ((typeBits & (1U << i)) != 0 &&
            (memory.memoryTypes[i].propertyFlags & properties) == properties) return i;
    }
    return UINT32_MAX;
}

bool VulkanRenderer::createMeshBuffers() {
    SiwaMeshData mesh; std::string loadError;
    if(!loadSiwaMeshAsset(assets_,"demo.sdm",&mesh,&loadError)){lastError_="SiwaMesh load failed: "+loadError;return false;}
    auto createBuffer=[this](VkDeviceSize size,VkBufferUsageFlags usage,const void* data,VkBuffer* buffer,VkDeviceMemory* memory){
        VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};info.size=size;info.usage=usage;info.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
        VkResult result=vkCreateBuffer(device_,&info,nullptr,buffer);if(result!=VK_SUCCESS){lastError_="Mesh buffer creation failed: "+std::to_string(result);return false;}
        VkMemoryRequirements req{};vkGetBufferMemoryRequirements(device_,*buffer,&req);
        auto type=findMemoryType(req.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        if(type==UINT32_MAX){lastError_="No host-visible coherent memory for mesh buffers";return false;}
        VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};alloc.allocationSize=req.size;alloc.memoryTypeIndex=type;
        result=vkAllocateMemory(device_,&alloc,nullptr,memory);if(result!=VK_SUCCESS){lastError_="Mesh memory allocation failed";return false;}
        result=vkBindBufferMemory(device_,*buffer,*memory,0);if(result!=VK_SUCCESS){lastError_="Mesh buffer binding failed";return false;}
        void* mapped=nullptr;result=vkMapMemory(device_,*memory,0,size,0,&mapped);if(result!=VK_SUCCESS){lastError_="Mesh buffer mapping failed";return false;}
        std::memcpy(mapped,data,static_cast<std::size_t>(size));vkUnmapMemory(device_,*memory);return true;
    };
    if(!createBuffer(mesh.vertices.size()*sizeof(SiwaMeshVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,mesh.vertices.data(),&vertexBuffer_,&vertexMemory_))return false;
    if(!createBuffer(mesh.indices.size()*sizeof(std::uint32_t),VK_BUFFER_USAGE_INDEX_BUFFER_BIT,mesh.indices.data(),&indexBuffer_,&indexMemory_))return false;
    indexCount_=static_cast<std::uint32_t>(mesh.indices.size());
    __android_log_print(ANDROID_LOG_INFO,kLogTag,"Loaded demo.sdm: vertices=%zu indices=%u",mesh.vertices.size(),indexCount_);
    return true;
}

bool VulkanRenderer::createTextureResources() {
    constexpr std::uint32_t width = 64, height = 64;
    constexpr VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;
    VkFormatProperties props{};
    vkGetPhysicalDeviceFormatProperties(physicalDevice_, format, &props);
    const VkFormatFeatureFlags needed = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    if ((props.optimalTilingFeatures & needed) != needed) {
        lastError_ = "RGBA8 texture format lacks sampled/transfer support"; return false;
    }
    std::array<std::uint8_t, width * height * 4> pixels{};
    for (std::uint32_t y=0; y<height; ++y) for (std::uint32_t x=0; x<width; ++x) {
        const bool a = ((x/8U)+(y/8U))%2U == 0U;
        const std::size_t p = (static_cast<std::size_t>(y)*width+x)*4U;
        pixels[p]=a?235U:28U; pixels[p+1]=a?190U:48U; pixels[p+2]=a?92U:115U; pixels[p+3]=255U;
    }
    VkBuffer staging=VK_NULL_HANDLE; VkDeviceMemory stagingMemory=VK_NULL_HANDLE;
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bi.size=pixels.size(); bi.usage=VK_BUFFER_USAGE_TRANSFER_SRC_BIT; bi.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
    VkResult result=vkCreateBuffer(device_,&bi,nullptr,&staging);
    if(result!=VK_SUCCESS){lastError_="Texture staging buffer creation failed";return false;}
    VkMemoryRequirements br{}; vkGetBufferMemoryRequirements(device_,staging,&br);
    const auto host=findMemoryType(br.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if(host==UINT32_MAX){lastError_="No coherent host memory for texture staging";vkDestroyBuffer(device_,staging,nullptr);return false;}
    VkMemoryAllocateInfo ba{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; ba.allocationSize=br.size; ba.memoryTypeIndex=host;
    result=vkAllocateMemory(device_,&ba,nullptr,&stagingMemory);
    if(result==VK_SUCCESS) result=vkBindBufferMemory(device_,staging,stagingMemory,0);
    if(result==VK_SUCCESS){void* mapped=nullptr;result=vkMapMemory(device_,stagingMemory,0,pixels.size(),0,&mapped);
        if(result==VK_SUCCESS){std::memcpy(mapped,pixels.data(),pixels.size());vkUnmapMemory(device_,stagingMemory);}}
    if(result!=VK_SUCCESS){lastError_="Texture staging memory setup failed";if(stagingMemory)vkFreeMemory(device_,stagingMemory,nullptr);vkDestroyBuffer(device_,staging,nullptr);return false;}

    VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ii.imageType=VK_IMAGE_TYPE_2D;ii.format=format;ii.extent={width,height,1};ii.mipLevels=1;ii.arrayLayers=1;
    ii.samples=VK_SAMPLE_COUNT_1_BIT;ii.tiling=VK_IMAGE_TILING_OPTIMAL;
    ii.usage=VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;ii.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
    result=vkCreateImage(device_,&ii,nullptr,&textureImage_);
    if(result==VK_SUCCESS){VkMemoryRequirements ir{};vkGetImageMemoryRequirements(device_,textureImage_,&ir);
        auto type=findMemoryType(ir.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if(type==UINT32_MAX){lastError_="No device-local memory for texture";result=VK_ERROR_FEATURE_NOT_PRESENT;}
        else{VkMemoryAllocateInfo ia{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};ia.allocationSize=ir.size;ia.memoryTypeIndex=type;
            result=vkAllocateMemory(device_,&ia,nullptr,&textureMemory_);
            if(result==VK_SUCCESS)result=vkBindImageMemory(device_,textureImage_,textureMemory_,0);}}
    if(result!=VK_SUCCESS){if(lastError_.empty())lastError_="Texture image allocation failed";
        vkDestroyBuffer(device_,staging,nullptr);vkFreeMemory(device_,stagingMemory,nullptr);return false;}

    VkCommandPool pool=VK_NULL_HANDLE;VkCommandPoolCreateInfo pi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pi.queueFamilyIndex=report_.graphicsQueueFamily;result=vkCreateCommandPool(device_,&pi,nullptr,&pool);
    VkCommandBuffer cmd=VK_NULL_HANDLE;
    if(result==VK_SUCCESS){VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        ai.commandPool=pool;ai.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ai.commandBufferCount=1;
        result=vkAllocateCommandBuffers(device_,&ai,&cmd);}
    if(result==VK_SUCCESS){VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;result=vkBeginCommandBuffer(cmd,&begin);}
    if(result==VK_SUCCESS){
        VkImageMemoryBarrier first{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        first.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;first.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        first.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;first.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        first.image=textureImage_;first.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        first.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&first);
        VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={width,height,1};
        vkCmdCopyBufferToImage(cmd,staging,textureImage_,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
        VkImageMemoryBarrier second{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        second.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;second.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        second.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;second.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        second.image=textureImage_;second.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        second.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;second.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,nullptr,0,nullptr,1,&second);
        result=vkEndCommandBuffer(cmd);}
    if(result==VK_SUCCESS){VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};si.commandBufferCount=1;si.pCommandBuffers=&cmd;
        result=vkQueueSubmit(graphicsQueue_,1,&si,VK_NULL_HANDLE);if(result==VK_SUCCESS)result=vkQueueWaitIdle(graphicsQueue_);}
    if(pool)vkDestroyCommandPool(device_,pool,nullptr);
    vkDestroyBuffer(device_,staging,nullptr);vkFreeMemory(device_,stagingMemory,nullptr);
    if(result!=VK_SUCCESS){lastError_="Texture upload failed: "+std::to_string(result);return false;}

    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};vi.image=textureImage_;
    vi.viewType=VK_IMAGE_VIEW_TYPE_2D;vi.format=format;vi.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    result=vkCreateImageView(device_,&vi,nullptr,&textureImageView_);
    if(result!=VK_SUCCESS){lastError_="Texture image view creation failed";return false;}
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};si.magFilter=VK_FILTER_LINEAR;si.minFilter=VK_FILTER_LINEAR;
    si.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST;si.addressModeU=VK_SAMPLER_ADDRESS_MODE_REPEAT;
    si.addressModeV=VK_SAMPLER_ADDRESS_MODE_REPEAT;si.addressModeW=VK_SAMPLER_ADDRESS_MODE_REPEAT;si.maxLod=0.0F;
    result=vkCreateSampler(device_,&si,nullptr,&textureSampler_);
    if(result!=VK_SUCCESS){lastError_="Texture sampler creation failed";return false;}
    VkDescriptorSetLayoutBinding binding{};binding.binding=0;binding.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    binding.descriptorCount=1;binding.stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutCreateInfo li{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    li.bindingCount=1;li.pBindings=&binding;result=vkCreateDescriptorSetLayout(device_,&li,nullptr,&textureSetLayout_);
    if(result!=VK_SUCCESS){lastError_="Texture descriptor layout creation failed";return false;}
    VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};dpi.maxSets=1;dpi.poolSizeCount=1;dpi.pPoolSizes=&ps;
    result=vkCreateDescriptorPool(device_,&dpi,nullptr,&textureDescriptorPool_);
    if(result!=VK_SUCCESS){lastError_="Texture descriptor pool creation failed";return false;}
    VkDescriptorSetAllocateInfo dai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    dai.descriptorPool=textureDescriptorPool_;dai.descriptorSetCount=1;dai.pSetLayouts=&textureSetLayout_;
    result=vkAllocateDescriptorSets(device_,&dai,&textureDescriptorSet_);
    if(result!=VK_SUCCESS){lastError_="Texture descriptor allocation failed";return false;}
    VkDescriptorImageInfo image{};image.sampler=textureSampler_;image.imageView=textureImageView_;
    image.imageLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};write.dstSet=textureDescriptorSet_;
    write.dstBinding=0;write.descriptorCount=1;write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&image;
    vkUpdateDescriptorSets(device_,1,&write,0,nullptr);
    return true;
}

void VulkanRenderer::destroyTextureResources(){
    if(device_==VK_NULL_HANDLE)return;
    if(textureDescriptorPool_)vkDestroyDescriptorPool(device_,textureDescriptorPool_,nullptr);
    if(textureSetLayout_)vkDestroyDescriptorSetLayout(device_,textureSetLayout_,nullptr);
    if(textureSampler_)vkDestroySampler(device_,textureSampler_,nullptr);
    if(textureImageView_)vkDestroyImageView(device_,textureImageView_,nullptr);
    if(textureImage_)vkDestroyImage(device_,textureImage_,nullptr);
    if(textureMemory_)vkFreeMemory(device_,textureMemory_,nullptr);
    textureDescriptorPool_=VK_NULL_HANDLE;textureDescriptorSet_=VK_NULL_HANDLE;textureSetLayout_=VK_NULL_HANDLE;
    textureSampler_=VK_NULL_HANDLE;textureImageView_=VK_NULL_HANDLE;textureImage_=VK_NULL_HANDLE;textureMemory_=VK_NULL_HANDLE;
}

void VulkanRenderer::destroyMeshBuffers() {
    if (device_ == VK_NULL_HANDLE) return;
    if (indexBuffer_ != VK_NULL_HANDLE) vkDestroyBuffer(device_, indexBuffer_, nullptr);
    if (indexMemory_ != VK_NULL_HANDLE) vkFreeMemory(device_, indexMemory_, nullptr);
    if (vertexBuffer_ != VK_NULL_HANDLE) vkDestroyBuffer(device_, vertexBuffer_, nullptr);
    if (vertexMemory_ != VK_NULL_HANDLE) vkFreeMemory(device_, vertexMemory_, nullptr);
    indexBuffer_ = vertexBuffer_ = VK_NULL_HANDLE;
    indexMemory_ = vertexMemory_ = VK_NULL_HANDLE;
    indexCount_ = 0;
}

void VulkanRenderer::destroySwapchain() {
    if (device_ == VK_NULL_HANDLE) return;
    vkDeviceWaitIdle(device_);
    destroyGraphicsResources();
    destroyDepthResources();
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
        destroyTextureResources();
        destroyMeshBuffers();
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

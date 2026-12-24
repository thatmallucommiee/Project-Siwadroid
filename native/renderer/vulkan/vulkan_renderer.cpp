#include "renderer/vulkan/vulkan_renderer.h"
#include "siwadroid_shaders.h"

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

VkShaderModule createShaderModule(VkDevice device, const std::uint32_t* code,
                                  const std::size_t byteSize) {
    VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.codeSize = byteSize;
    info.pCode = code;
    VkShaderModule module = VK_NULL_HANDLE;
    if (vkCreateShaderModule(device, &info, nullptr, &module) != VK_SUCCESS) {
        return VK_NULL_HANDLE;
    }
    return module;
}
}

VulkanRenderer::~VulkanRenderer() { shutdown(); }

bool VulkanRenderer::initialize(ANativeWindow* window) {
    window_ = window;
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
    appInfo.apiVersion = VK_API_VERSION_1_1;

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
            const VkResult supportResult =
                vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface_, &present);
            if (supportResult == VK_SUCCESS &&
                (queues[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0 && present == VK_TRUE) {
                physicalDevice_ = candidate;
                report_.graphicsQueueFamily = i;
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
    report_.swapchainExtension = true;
    return true;
}

bool VulkanRenderer::createDevice() {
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
    VkResult result =
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice_, surface_, &capabilities);
    if (result != VK_SUCCESS) {
        lastError_ = "Surface capabilities query failed: " + std::to_string(result);
        return false;
    }
    if ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0) {
        lastError_ = "Surface images do not support color-attachment usage";
        return false;
    }

    std::uint32_t formatCount = 0;
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &formatCount, nullptr);
    if (result != VK_SUCCESS || formatCount == 0) {
        lastError_ = "Surface exposes no usable formats";
        return false;
    }
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(
        physicalDevice_, surface_, &formatCount, formats.data());
    if (result != VK_SUCCESS) {
        lastError_ = "Surface format retrieval failed";
        return false;
    }

    VkSurfaceFormatKHR selected = formats.front();
    for (const auto& format : formats) {
        if (format.format == VK_FORMAT_R8G8B8A8_UNORM ||
            format.format == VK_FORMAT_B8G8R8A8_UNORM ||
            format.format == VK_FORMAT_R8G8B8A8_SRGB ||
            format.format == VK_FORMAT_B8G8R8A8_SRGB) {
            selected = format;
            break;
        }
    }
    swapchainFormat_ = selected.format;

    VkExtent2D extent = capabilities.currentExtent;
    if (extent.width == UINT32_MAX) {
        const auto width = static_cast<std::uint32_t>(ANativeWindow_getWidth(window_));
        const auto height = static_cast<std::uint32_t>(ANativeWindow_getHeight(window_));
        extent.width = std::clamp(
            width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        extent.height = std::clamp(
            height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    }
    if (extent.width == 0 || extent.height == 0) {
        lastError_ = "Surface extent is zero";
        return false;
    }
    swapchainExtent_ = extent;

    std::uint32_t imageCount = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount != 0) {
        imageCount = std::min(imageCount, capabilities.maxImageCount);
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
    if ((capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) != 0) {
        info.compositeAlpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    } else if ((capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) != 0) {
        info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    } else {
        info.compositeAlpha = static_cast<VkCompositeAlphaFlagBitsKHR>(
            capabilities.supportedCompositeAlpha &
            (~capabilities.supportedCompositeAlpha + 1U));
    }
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
    result = vkGetSwapchainImagesKHR(
        device_, swapchain_, &actualCount, swapchainImages_.data());
    if (result != VK_SUCCESS) {
        lastError_ = "Swapchain image retrieval failed";
        return false;
    }

    swapchainImageViews_.resize(swapchainImages_.size(), VK_NULL_HANDLE);
    for (std::size_t i = 0; i < swapchainImages_.size(); ++i) {
        VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        viewInfo.image = swapchainImages_[i];
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = swapchainFormat_;
        viewInfo.components = {
            VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
            VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY
        };
        viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        result = vkCreateImageView(device_, &viewInfo, nullptr, &swapchainImageViews_[i]);
        if (result != VK_SUCCESS) {
            lastError_ = "Swapchain image-view creation failed: " + std::to_string(result);
            return false;
        }
    }

    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = swapchainFormat_;
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference colorReference{};
    colorReference.attachment = 0;
    colorReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorReference;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo renderPassInfo{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &colorAttachment;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;
    result = vkCreateRenderPass(device_, &renderPassInfo, nullptr, &renderPass_);
    if (result != VK_SUCCESS) {
        lastError_ = "Render-pass creation failed: " + std::to_string(result);
        return false;
    }

    if (!createGraphicsPipeline()) return false;

    framebuffers_.resize(swapchainImageViews_.size(), VK_NULL_HANDLE);
    for (std::size_t i = 0; i < swapchainImageViews_.size(); ++i) {
        VkFramebufferCreateInfo framebufferInfo{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        framebufferInfo.renderPass = renderPass_;
        framebufferInfo.attachmentCount = 1;
        framebufferInfo.pAttachments = &swapchainImageViews_[i];
        framebufferInfo.width = swapchainExtent_.width;
        framebufferInfo.height = swapchainExtent_.height;
        framebufferInfo.layers = 1;
        result = vkCreateFramebuffer(device_, &framebufferInfo, nullptr, &framebuffers_[i]);
        if (result != VK_SUCCESS) {
            lastError_ = "Framebuffer creation failed: " + std::to_string(result);
            return false;
        }
    }

    VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    poolInfo.queueFamilyIndex = report_.graphicsQueueFamily;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    result = vkCreateCommandPool(device_, &poolInfo, nullptr, &commandPool_);
    if (result != VK_SUCCESS) {
        lastError_ = "Command pool creation failed: " + std::to_string(result);
        return false;
    }

    VkCommandBufferAllocateInfo allocInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    allocInfo.commandPool = commandPool_;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = 1;
    result = vkAllocateCommandBuffers(device_, &allocInfo, &commandBuffer_);
    if (result != VK_SUCCESS) {
        lastError_ = "Command buffer allocation failed: " + std::to_string(result);
        return false;
    }

    VkSemaphoreCreateInfo semaphoreInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    result = vkCreateSemaphore(device_, &semaphoreInfo, nullptr, &imageAvailable_);
    if (result != VK_SUCCESS) {
        lastError_ = "Image-available semaphore creation failed: " + std::to_string(result);
        return false;
    }
    renderFinishedByImage_.resize(swapchainImages_.size(), VK_NULL_HANDLE);
    for (auto& semaphore : renderFinishedByImage_) {
        result = vkCreateSemaphore(device_, &semaphoreInfo, nullptr, &semaphore);
        if (result != VK_SUCCESS) {
            lastError_ = "Per-image render-finished semaphore creation failed: " +
                         std::to_string(result);
            return false;
        }
    }
    VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    result = vkCreateFence(device_, &fenceInfo, nullptr, &inFlight_);
    if (result != VK_SUCCESS) {
        lastError_ = "Fence creation failed: " + std::to_string(result);
        return false;
    }
    return true;
}

bool VulkanRenderer::createGraphicsPipeline() {
    const VkShaderModule vertexShader = createShaderModule(
        device_, shaders::kTriangleVertex, sizeof(shaders::kTriangleVertex));
    if (vertexShader == VK_NULL_HANDLE) {
        lastError_ = "Vertex shader module creation failed";
        return false;
    }
    const VkShaderModule fragmentShader = createShaderModule(
        device_, shaders::kTriangleFragment, sizeof(shaders::kTriangleFragment));
    if (fragmentShader == VK_NULL_HANDLE) {
        vkDestroyShaderModule(device_, vertexShader, nullptr);
        lastError_ = "Fragment shader module creation failed";
        return false;
    }

    const std::array<VkPipelineShaderStageCreateInfo, 2> stages{{
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0,
         VK_SHADER_STAGE_VERTEX_BIT, vertexShader, "main", nullptr},
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0,
         VK_SHADER_STAGE_FRAGMENT_BIT, fragmentShader, "main", nullptr}
    }};

    VkPipelineVertexInputStateCreateInfo vertexInput{
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo inputAssembly{
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkViewport viewport{};
    viewport.width = static_cast<float>(swapchainExtent_.width);
    viewport.height = static_cast<float>(swapchainExtent_.height);
    viewport.minDepth = 0.0F;
    viewport.maxDepth = 1.0F;
    VkRect2D scissor{{0, 0}, swapchainExtent_};

    VkPipelineViewportStateCreateInfo viewportState{
        VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewportState.viewportCount = 1;
    viewportState.pViewports = &viewport;
    viewportState.scissorCount = 1;
    viewportState.pScissors = &scissor;

    VkPipelineRasterizationStateCreateInfo rasterizer{
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.lineWidth = 1.0F;

    VkPipelineMultisampleStateCreateInfo multisampling{
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.blendEnable = VK_FALSE;
    colorBlendAttachment.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo colorBlending{
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &colorBlendAttachment;

    VkPipelineLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    VkResult result = vkCreatePipelineLayout(device_, &layoutInfo, nullptr, &pipelineLayout_);
    if (result != VK_SUCCESS) {
        vkDestroyShaderModule(device_, fragmentShader, nullptr);
        vkDestroyShaderModule(device_, vertexShader, nullptr);
        lastError_ = "Pipeline-layout creation failed: " + std::to_string(result);
        return false;
    }

    VkGraphicsPipelineCreateInfo pipelineInfo{
        VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pipelineInfo.stageCount = static_cast<std::uint32_t>(stages.size());
    pipelineInfo.pStages = stages.data();
    pipelineInfo.pVertexInputState = &vertexInput;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.layout = pipelineLayout_;
    pipelineInfo.renderPass = renderPass_;
    pipelineInfo.subpass = 0;
    result = vkCreateGraphicsPipelines(
        device_, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &graphicsPipeline_);

    vkDestroyShaderModule(device_, fragmentShader, nullptr);
    vkDestroyShaderModule(device_, vertexShader, nullptr);
    if (result != VK_SUCCESS) {
        lastError_ = "Graphics pipeline creation failed: " + std::to_string(result);
        return false;
    }
    return true;
}

bool VulkanRenderer::drawFrame() {
    if (device_ == VK_NULL_HANDLE || swapchain_ == VK_NULL_HANDLE ||
        graphicsPipeline_ == VK_NULL_HANDLE || framebuffers_.empty()) {
        lastError_ = "Renderer is not fully initialized";
        return false;
    }

    VkResult result = vkWaitForFences(device_, 1, &inFlight_, VK_TRUE, UINT64_MAX);
    if (result != VK_SUCCESS) {
        lastError_ = "Frame fence wait failed: " + std::to_string(result);
        return false;
    }

    std::uint32_t imageIndex = 0;
    result = vkAcquireNextImageKHR(device_, swapchain_, UINT64_MAX,
                                   imageAvailable_, VK_NULL_HANDLE, &imageIndex);
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        lastError_ = "Swapchain out of date; recreating";
        return recreateSwapchain();
    }
    const bool acquiredSuboptimal = result == VK_SUBOPTIMAL_KHR;
    if (result != VK_SUCCESS && !acquiredSuboptimal) {
        lastError_ = "Image acquisition failed: " + std::to_string(result);
        return false;
    }
    if (imageIndex >= framebuffers_.size()) {
        lastError_ = "Acquired image index exceeds framebuffer count";
        return false;
    }

    result = vkResetFences(device_, 1, &inFlight_);
    if (result != VK_SUCCESS) {
        lastError_ = "Frame fence reset failed: " + std::to_string(result);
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

    std::array<VkClearValue, 1> clearValues{};
    clearValues[0].color = {{0.045F, 0.20F, 0.32F, 1.0F}}; // Deliberately visible diagnostic blue.
    VkRenderPassBeginInfo renderBegin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    renderBegin.renderPass = renderPass_;
    renderBegin.framebuffer = framebuffers_[imageIndex];
    renderBegin.renderArea = {{0, 0}, swapchainExtent_};
    renderBegin.clearValueCount = static_cast<std::uint32_t>(clearValues.size());
    renderBegin.pClearValues = clearValues.data();
    vkCmdBeginRenderPass(commandBuffer_, &renderBegin, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, graphicsPipeline_);
    vkCmdDraw(commandBuffer_, 3, 1, 0, 0);
    vkCmdEndRenderPass(commandBuffer_);

    result = vkEndCommandBuffer(commandBuffer_);
    if (result != VK_SUCCESS) {
        lastError_ = "Command buffer end failed: " + std::to_string(result);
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
    submit.pSignalSemaphores = &renderFinishedByImage_[imageIndex];
    result = vkQueueSubmit(graphicsQueue_, 1, &submit, inFlight_);
    if (result != VK_SUCCESS) {
        lastError_ = "Graphics queue submission failed: " + std::to_string(result);
        return false;
    }

    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &renderFinishedByImage_[imageIndex];
    present.swapchainCount = 1;
    present.pSwapchains = &swapchain_;
    present.pImageIndices = &imageIndex;
    result = vkQueuePresentKHR(graphicsQueue_, &present);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || acquiredSuboptimal) {
        lastError_ = "Swapchain changed during presentation; recreating";
        return recreateSwapchain();
    }
    if (result != VK_SUCCESS) {
        lastError_ = "Queue presentation failed: " + std::to_string(result);
        return false;
    }
    return true;
}

bool VulkanRenderer::recreateSwapchain() {
    if (device_ == VK_NULL_HANDLE || window_ == nullptr) return false;
    if (vkDeviceWaitIdle(device_) != VK_SUCCESS) {
        lastError_ = "Device idle wait failed during swapchain recreation";
        return false;
    }
    destroySwapchain();
    return createSwapchain();
}

void VulkanRenderer::destroyGraphicsPipeline() {
    if (device_ == VK_NULL_HANDLE) return;
    for (const auto framebuffer : framebuffers_) {
        if (framebuffer != VK_NULL_HANDLE) vkDestroyFramebuffer(device_, framebuffer, nullptr);
    }
    framebuffers_.clear();
    if (graphicsPipeline_ != VK_NULL_HANDLE) {
        vkDestroyPipeline(device_, graphicsPipeline_, nullptr);
        graphicsPipeline_ = VK_NULL_HANDLE;
    }
    if (pipelineLayout_ != VK_NULL_HANDLE) {
        vkDestroyPipelineLayout(device_, pipelineLayout_, nullptr);
        pipelineLayout_ = VK_NULL_HANDLE;
    }
    if (renderPass_ != VK_NULL_HANDLE) {
        vkDestroyRenderPass(device_, renderPass_, nullptr);
        renderPass_ = VK_NULL_HANDLE;
    }
    for (const auto imageView : swapchainImageViews_) {
        if (imageView != VK_NULL_HANDLE) vkDestroyImageView(device_, imageView, nullptr);
    }
    swapchainImageViews_.clear();
}

void VulkanRenderer::destroySwapchain() {
    if (device_ == VK_NULL_HANDLE) return;
    vkDeviceWaitIdle(device_);
    destroyGraphicsPipeline();
    if (inFlight_ != VK_NULL_HANDLE) vkDestroyFence(device_, inFlight_, nullptr);
    for (const auto semaphore : renderFinishedByImage_) {
        if (semaphore != VK_NULL_HANDLE) vkDestroySemaphore(device_, semaphore, nullptr);
    }
    renderFinishedByImage_.clear();
    if (imageAvailable_ != VK_NULL_HANDLE) vkDestroySemaphore(device_, imageAvailable_, nullptr);
    if (commandPool_ != VK_NULL_HANDLE) vkDestroyCommandPool(device_, commandPool_, nullptr);
    if (swapchain_ != VK_NULL_HANDLE) vkDestroySwapchainKHR(device_, swapchain_, nullptr);
    inFlight_ = VK_NULL_HANDLE;
    imageAvailable_ = VK_NULL_HANDLE;
    commandPool_ = VK_NULL_HANDLE;
    commandBuffer_ = VK_NULL_HANDLE;
    swapchain_ = VK_NULL_HANDLE;
    swapchainImages_.clear();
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
    report_ = {};
}

} // namespace siwadroid

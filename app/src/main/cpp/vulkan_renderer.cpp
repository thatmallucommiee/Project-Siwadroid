#include <jni.h>
#include <android/native_window_jni.h>
#define VK_USE_PLATFORM_ANDROID_KHR
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_android.h>
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

static std::string fail(const char* stage, VkResult r) {
    return std::string(stage) + " failed (VkResult " + std::to_string(r) + ")";
}
static bool hasExt(const std::vector<VkExtensionProperties>& xs, const char* name) {
    return std::any_of(xs.begin(), xs.end(), [name](const VkExtensionProperties& x) {
        return std::string(x.extensionName) == name;
    });
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_siwadroid_MainActivity_nativeRenderFrame(JNIEnv* env, jclass, jobject surfaceObject) {
    if (!surfaceObject) return env->NewStringUTF("Renderer: no Android surface.");
    ANativeWindow* window = ANativeWindow_fromSurface(env, surfaceObject);
    if (!window) return env->NewStringUTF("Renderer: could not acquire Android native window.");

    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkRenderPass renderPass = VK_NULL_HANDLE;
    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkSemaphore acquired = VK_NULL_HANDLE, rendered = VK_NULL_HANDLE;
    std::vector<VkImageView> views;
    std::vector<VkFramebuffer> framebuffers;
    std::vector<VkCommandBuffer> commands;
    std::string message = "Renderer: unknown failure.";

    auto cleanup = [&]() {
        if (device) vkDeviceWaitIdle(device);
        for (auto x : framebuffers) if (x) vkDestroyFramebuffer(device, x, nullptr);
        if (renderPass) vkDestroyRenderPass(device, renderPass, nullptr);
        for (auto x : views) if (x) vkDestroyImageView(device, x, nullptr);
        if (acquired) vkDestroySemaphore(device, acquired, nullptr);
        if (rendered) vkDestroySemaphore(device, rendered, nullptr);
        if (commandPool) vkDestroyCommandPool(device, commandPool, nullptr);
        if (swapchain) vkDestroySwapchainKHR(device, swapchain, nullptr);
        if (device) vkDestroyDevice(device, nullptr);
        if (surface) vkDestroySurfaceKHR(instance, surface, nullptr);
        if (instance) vkDestroyInstance(instance, nullptr);
        ANativeWindow_release(window);
    };

    uint32_t instanceExtCount = 0;
    VkResult r = vkEnumerateInstanceExtensionProperties(nullptr, &instanceExtCount, nullptr);
    if (r != VK_SUCCESS || instanceExtCount == 0) {
        message = fail("vkEnumerateInstanceExtensionProperties", r);
        cleanup();
        return env->NewStringUTF(message.c_str());
    }
    std::vector<VkExtensionProperties> instanceExtensions(instanceExtCount);
    r = vkEnumerateInstanceExtensionProperties(nullptr, &instanceExtCount, instanceExtensions.data());
    if (r != VK_SUCCESS || !hasExt(instanceExtensions, VK_KHR_SURFACE_EXTENSION_NAME)
            || !hasExt(instanceExtensions, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME)) {
        message = "Renderer: required Vulkan surface extensions are unavailable.";
        cleanup();
        return env->NewStringUTF(message.c_str());
    }

    const char* instanceExts[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};
    VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    ai.pApplicationName = "SiwaDroid Vulkan Renderer";
    ai.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &ai;
    ici.enabledExtensionCount = 2;
    ici.ppEnabledExtensionNames = instanceExts;
    r = vkCreateInstance(&ici, nullptr, &instance);
    if (r != VK_SUCCESS) { message = fail("vkCreateInstance", r); cleanup(); return env->NewStringUTF(message.c_str()); }

    auto createAndroidSurface = reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(
        vkGetInstanceProcAddr(instance, "vkCreateAndroidSurfaceKHR"));
    if (!createAndroidSurface) { message = "Renderer: VK_KHR_android_surface entry point unavailable."; cleanup(); return env->NewStringUTF(message.c_str()); }
    VkAndroidSurfaceCreateInfoKHR sci{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
    sci.window = window;
    r = createAndroidSurface(instance, &sci, nullptr, &surface);
    if (r != VK_SUCCESS) { message = fail("vkCreateAndroidSurfaceKHR", r); cleanup(); return env->NewStringUTF(message.c_str()); }

    uint32_t count = 0;
    r = vkEnumeratePhysicalDevices(instance, &count, nullptr);
    if (r != VK_SUCCESS || count == 0) { message = "Renderer: no Vulkan physical device."; cleanup(); return env->NewStringUTF(message.c_str()); }
    std::vector<VkPhysicalDevice> physicals(count);
    r = vkEnumeratePhysicalDevices(instance, &count, physicals.data());
    if (r != VK_SUCCESS) { message = fail("vkEnumeratePhysicalDevices", r); cleanup(); return env->NewStringUTF(message.c_str()); }

    VkPhysicalDevice physical = VK_NULL_HANDLE;
    uint32_t queueFamily = UINT32_MAX;
    for (auto p : physicals) {
        uint32_t ec = 0;
        VkResult extensionResult = vkEnumerateDeviceExtensionProperties(p, nullptr, &ec, nullptr);
        if (extensionResult != VK_SUCCESS || ec == 0) continue;
        std::vector<VkExtensionProperties> exts(ec);
        extensionResult = vkEnumerateDeviceExtensionProperties(p, nullptr, &ec, exts.data());
        if (extensionResult != VK_SUCCESS || !hasExt(exts, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) continue;
        uint32_t qc = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(p, &qc, nullptr);
        std::vector<VkQueueFamilyProperties> qs(qc);
        if (qc) vkGetPhysicalDeviceQueueFamilyProperties(p, &qc, qs.data());
        for (uint32_t q = 0; q < qc; ++q) {
            VkBool32 present = VK_FALSE;
            VkResult supportResult = vkGetPhysicalDeviceSurfaceSupportKHR(p, q, surface, &present);
            if (supportResult == VK_SUCCESS && (qs[q].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) {
                physical = p; queueFamily = q; break;
            }
        }
        if (physical) break;
    }
    if (!physical) { message = "Renderer: no queue supports both graphics and Android surface presentation."; cleanup(); return env->NewStringUTF(message.c_str()); }

    VkSurfaceCapabilitiesKHR caps{};
    r = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps);
    if (r != VK_SUCCESS) { message = fail("surface capabilities", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    uint32_t formatCount = 0, modeCount = 0;
    r = vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &formatCount, nullptr);
    if (r != VK_SUCCESS) { message = fail("surface format query", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    r = vkGetPhysicalDeviceSurfacePresentModesKHR(physical, surface, &modeCount, nullptr);
    if (r != VK_SUCCESS) { message = fail("present mode query", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    if (!formatCount || !modeCount) { message = "Renderer: Android surface exposes no swapchain formats or present modes."; cleanup(); return env->NewStringUTF(message.c_str()); }
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    std::vector<VkPresentModeKHR> modes(modeCount);
    r = vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &formatCount, formats.data());
    if (r != VK_SUCCESS || formats.empty()) { message = fail("surface format enumeration", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    r = vkGetPhysicalDeviceSurfacePresentModesKHR(physical, surface, &modeCount, modes.data());
    if (r != VK_SUCCESS || modes.empty()) { message = fail("present mode enumeration", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    VkSurfaceFormatKHR chosen = formats[0];
    if (formats.size() == 1 && formats[0].format == VK_FORMAT_UNDEFINED) {
        chosen.format = VK_FORMAT_B8G8R8A8_UNORM;
    } else {
        for (const auto& f : formats) {
            if (f.format == VK_FORMAT_B8G8R8A8_UNORM || f.format == VK_FORMAT_R8G8B8A8_UNORM
                    || f.format == VK_FORMAT_B8G8R8A8_SRGB || f.format == VK_FORMAT_R8G8B8A8_SRGB) {
                chosen = f;
                break;
            }
        }
    }
    if (!(caps.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)) {
        message = "Renderer: swapchain images cannot be used as color attachments.";
        cleanup();
        return env->NewStringUTF(message.c_str());
    }
    if (std::find(modes.begin(), modes.end(), VK_PRESENT_MODE_FIFO_KHR) == modes.end()) {
        message = "Renderer: required FIFO presentation mode is unavailable.";
        cleanup();
        return env->NewStringUTF(message.c_str());
    }
    VkExtent2D extent = caps.currentExtent;
    if (extent.width == UINT32_MAX) {
        extent.width = std::clamp(static_cast<uint32_t>(ANativeWindow_getWidth(window)), caps.minImageExtent.width, caps.maxImageExtent.width);
        extent.height = std::clamp(static_cast<uint32_t>(ANativeWindow_getHeight(window)), caps.minImageExtent.height, caps.maxImageExtent.height);
    }
    if (!extent.width || !extent.height) { message = "Renderer: Android surface has zero size."; cleanup(); return env->NewStringUTF(message.c_str()); }

    float priority = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueFamilyIndex = queueFamily; qci.queueCount = 1; qci.pQueuePriorities = &priority;
    const char* deviceExts[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &qci;
    dci.enabledExtensionCount = 1; dci.ppEnabledExtensionNames = deviceExts;
    r = vkCreateDevice(physical, &dci, nullptr, &device);
    if (r != VK_SUCCESS) { message = fail("vkCreateDevice", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    VkQueue queue = VK_NULL_HANDLE;
    vkGetDeviceQueue(device, queueFamily, 0, &queue);

    uint32_t imageCount = std::max(caps.minImageCount + 1, 2u);
    if (caps.maxImageCount && imageCount > caps.maxImageCount) imageCount = caps.maxImageCount;
    VkCompositeAlphaFlagBitsKHR alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if (!(caps.supportedCompositeAlpha & alpha)) {
        const VkCompositeAlphaFlagBitsKHR options[] = {
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
        };
        bool selectedAlpha = false;
        for (auto option : options) {
            if (caps.supportedCompositeAlpha & option) { alpha = option; selectedAlpha = true; break; }
        }
        if (!selectedAlpha) {
            message = "Renderer: surface exposes no supported composite-alpha mode.";
            cleanup();
            return env->NewStringUTF(message.c_str());
        }
    }
    VkSwapchainCreateInfoKHR sw{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    sw.surface = surface; sw.minImageCount = imageCount; sw.imageFormat = chosen.format; sw.imageColorSpace = chosen.colorSpace;
    sw.imageExtent = extent; sw.imageArrayLayers = 1; sw.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    sw.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE; sw.preTransform = caps.currentTransform;
    sw.compositeAlpha = alpha; sw.presentMode = VK_PRESENT_MODE_FIFO_KHR; sw.clipped = VK_TRUE;
    r = vkCreateSwapchainKHR(device, &sw, nullptr, &swapchain);
    if (r != VK_SUCCESS) { message = fail("vkCreateSwapchainKHR", r); cleanup(); return env->NewStringUTF(message.c_str()); }

    uint32_t imageN = 0;
    r = vkGetSwapchainImagesKHR(device, swapchain, &imageN, nullptr);
    if (r != VK_SUCCESS || imageN == 0) { message = fail("swapchain image count", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    std::vector<VkImage> images(imageN);
    r = vkGetSwapchainImagesKHR(device, swapchain, &imageN, images.data());
    if (r != VK_SUCCESS || imageN == 0) { message = fail("swapchain image enumeration", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    views.resize(imageN);
    for (uint32_t i = 0; i < imageN; ++i) {
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vi.image = images[i]; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = chosen.format;
        vi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; vi.subresourceRange.levelCount = 1; vi.subresourceRange.layerCount = 1;
        r = vkCreateImageView(device, &vi, nullptr, &views[i]);
        if (r != VK_SUCCESS) { message = fail("vkCreateImageView", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    }
    VkAttachmentDescription attachment{};
    attachment.format = chosen.format; attachment.samples = VK_SAMPLE_COUNT_1_BIT;
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{}; sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS; sub.colorAttachmentCount = 1; sub.pColorAttachments = &ref;
    VkSubpassDependency dep{}; dep.srcSubpass = VK_SUBPASS_EXTERNAL; dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rp.attachmentCount = 1; rp.pAttachments = &attachment; rp.subpassCount = 1; rp.pSubpasses = &sub; rp.dependencyCount = 1; rp.pDependencies = &dep;
    r = vkCreateRenderPass(device, &rp, nullptr, &renderPass);
    if (r != VK_SUCCESS) { message = fail("vkCreateRenderPass", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    framebuffers.resize(imageN);
    for (uint32_t i = 0; i < imageN; ++i) {
        VkFramebufferCreateInfo fi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        fi.renderPass = renderPass; fi.attachmentCount = 1; fi.pAttachments = &views[i]; fi.width = extent.width; fi.height = extent.height; fi.layers = 1;
        r = vkCreateFramebuffer(device, &fi, nullptr, &framebuffers[i]);
        if (r != VK_SUCCESS) { message = fail("vkCreateFramebuffer", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    }
    VkCommandPoolCreateInfo pi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; pi.queueFamilyIndex = queueFamily;
    r = vkCreateCommandPool(device, &pi, nullptr, &commandPool);
    if (r != VK_SUCCESS) { message = fail("vkCreateCommandPool", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = commandPool; cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; cai.commandBufferCount = imageN;
    commands.resize(imageN);
    r = vkAllocateCommandBuffers(device, &cai, commands.data());
    if (r != VK_SUCCESS) { message = fail("vkAllocateCommandBuffers", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    for (uint32_t i = 0; i < imageN; ++i) {
        VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        r = vkBeginCommandBuffer(commands[i], &bi);
        if (r != VK_SUCCESS) { message = fail("vkBeginCommandBuffer", r); cleanup(); return env->NewStringUTF(message.c_str()); }
        VkClearValue clear{}; clear.color = {{0.035f, 0.075f, 0.13f, 1.0f}};
        VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        rbi.renderPass = renderPass; rbi.framebuffer = framebuffers[i]; rbi.renderArea.extent = extent;
        rbi.clearValueCount = 1; rbi.pClearValues = &clear;
        vkCmdBeginRenderPass(commands[i], &rbi, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdEndRenderPass(commands[i]);
        r = vkEndCommandBuffer(commands[i]);
        if (r != VK_SUCCESS) { message = fail("vkEndCommandBuffer", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    }
    VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    r = vkCreateSemaphore(device, &sem, nullptr, &acquired);
    if (r == VK_SUCCESS) r = vkCreateSemaphore(device, &sem, nullptr, &rendered);
    if (r != VK_SUCCESS) { message = fail("vkCreateSemaphore", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    uint32_t imageIndex = 0;
    r = vkAcquireNextImageKHR(device, swapchain, 5ULL * 1000ULL * 1000ULL * 1000ULL, acquired, VK_NULL_HANDLE, &imageIndex);
    if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) { message = fail("vkAcquireNextImageKHR", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    if (imageIndex >= commands.size()) { message = "Renderer: acquired image index is outside the swapchain command-buffer range."; cleanup(); return env->NewStringUTF(message.c_str()); }
    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.waitSemaphoreCount = 1; submit.pWaitSemaphores = &acquired; submit.pWaitDstStageMask = &waitStage;
    submit.commandBufferCount = 1; submit.pCommandBuffers = &commands[imageIndex];
    submit.signalSemaphoreCount = 1; submit.pSignalSemaphores = &rendered;
    r = vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE);
    if (r != VK_SUCCESS) { message = fail("vkQueueSubmit", r); cleanup(); return env->NewStringUTF(message.c_str()); }
    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = 1; present.pWaitSemaphores = &rendered;
    present.swapchainCount = 1; present.pSwapchains = &swapchain; present.pImageIndices = &imageIndex;
    r = vkQueuePresentKHR(queue, &present);
    if (r == VK_SUCCESS || r == VK_SUBOPTIMAL_KHR) {
        VkResult idleResult = vkQueueWaitIdle(queue);
        if (idleResult != VK_SUCCESS) {
            message = fail("vkQueueWaitIdle", idleResult);
        } else {
            message = "VULKAN RENDER TEST: PASS\nRendered and presented a GPU-cleared frame to the Android surface.\nSurface: "
            + std::to_string(extent.width) + " x " + std::to_string(extent.height)
            + "\nSwapchain images: " + std::to_string(imageN)
            + "\nFormat: " + std::to_string(chosen.format)
            + "\nThis validates surface presentation and a clear render pass; it is not yet a textured 3D scene.";
        }
    } else message = fail("vkQueuePresentKHR", r);
    cleanup();
    return env->NewStringUTF(message.c_str());
}

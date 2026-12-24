#pragma once

#include <android/native_window.h>
#ifndef VK_USE_PLATFORM_ANDROID_KHR
#define VK_USE_PLATFORM_ANDROID_KHR 1
#endif
#include <vulkan/vulkan.h>

#include <cstdint>
#include <string>
#include <vector>

namespace siwadroid {

struct VulkanDeviceReport {
    std::string deviceName;
    std::uint32_t apiVersion{0};
    std::uint32_t vendorId{0};
    std::uint32_t deviceId{0};
    std::uint32_t graphicsQueueFamily{UINT32_MAX};
    bool swapchainExtension{false};
};

class VulkanRenderer final {
public:
    VulkanRenderer() = default;
    ~VulkanRenderer();

    VulkanRenderer(const VulkanRenderer&) = delete;
    VulkanRenderer& operator=(const VulkanRenderer&) = delete;

    bool initialize(ANativeWindow* window);
    void shutdown();
    bool drawFrame();
    [[nodiscard]] const VulkanDeviceReport& deviceReport() const { return report_; }
    [[nodiscard]] const std::string& lastError() const { return lastError_; }

private:
    bool createInstance();
    bool selectPhysicalDevice();
    bool createDevice();
    bool createSwapchain();
    bool createGraphicsPipeline();
    bool recreateSwapchain();
    void destroySwapchain();
    void destroyGraphicsPipeline();

    ANativeWindow* window_{nullptr};
    VkInstance instance_{VK_NULL_HANDLE};
    VkPhysicalDevice physicalDevice_{VK_NULL_HANDLE};
    VkDevice device_{VK_NULL_HANDLE};
    VkQueue graphicsQueue_{VK_NULL_HANDLE};
    VkSurfaceKHR surface_{VK_NULL_HANDLE};
    VkSwapchainKHR swapchain_{VK_NULL_HANDLE};
    VkFormat swapchainFormat_{VK_FORMAT_UNDEFINED};
    VkExtent2D swapchainExtent_{};
    VkRenderPass renderPass_{VK_NULL_HANDLE};
    VkPipelineLayout pipelineLayout_{VK_NULL_HANDLE};
    VkPipeline graphicsPipeline_{VK_NULL_HANDLE};
    std::vector<VkImageView> swapchainImageViews_;
    std::vector<VkFramebuffer> framebuffers_;
    VkCommandPool commandPool_{VK_NULL_HANDLE};
    VkCommandBuffer commandBuffer_{VK_NULL_HANDLE};
    VkSemaphore imageAvailable_{VK_NULL_HANDLE};
    std::vector<VkSemaphore> renderFinishedByImage_;
    VkFence inFlight_{VK_NULL_HANDLE};
    std::vector<VkImage> swapchainImages_;
    VulkanDeviceReport report_{};
    std::string lastError_;
};

} // namespace siwadroid

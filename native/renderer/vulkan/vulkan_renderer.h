#pragma once

#include <android/native_window.h>
#include <android/asset_manager.h>
#ifndef VK_USE_PLATFORM_ANDROID_KHR
#define VK_USE_PLATFORM_ANDROID_KHR 1
#endif
#include <vulkan/vulkan.h>

#include <cstdint>
#include <chrono>
#include <string>
#include <vector>

namespace siwadroid {

struct VulkanDeviceReport {
    std::string deviceName;
    std::uint32_t apiVersion{0};
    std::uint32_t vendorId{0};
    std::uint32_t deviceId{0};
    std::uint32_t driverVersion{0};
    std::uint32_t deviceType{0};
    std::uint32_t graphicsQueueFamily{UINT32_MAX};
    std::uint32_t graphicsQueueCount{0};
    std::uint32_t graphicsQueueFlags{0};
    std::uint32_t deviceExtensionCount{0};
    std::uint32_t memoryHeapCount{0};
    std::uint32_t memoryTypeCount{0};
    std::uint32_t maxImageDimension2D{0};
    std::uint32_t maxUniformBufferRange{0};
    std::uint32_t maxStorageBufferRange{0};
    std::uint32_t maxMemoryAllocationCount{0};
    std::uint32_t maxBoundDescriptorSets{0};
    std::uint32_t surfaceMinImageCount{0};
    std::uint32_t surfaceMaxImageCount{0};
    std::uint32_t surfaceMinWidth{0};
    std::uint32_t surfaceMinHeight{0};
    std::uint32_t surfaceMaxWidth{0};
    std::uint32_t surfaceMaxHeight{0};
    std::uint32_t surfaceFormatCount{0};
    std::uint64_t deviceLocalHeapBytes{0};
    bool geometryShaderAvailable{false};
    bool tessellationShaderAvailable{false};
    bool sparseBindingAvailable{false};
    bool samplerAnisotropyAvailable{false};
    bool swapchainExtension{false};
};

class VulkanRenderer final {
public:
    VulkanRenderer() = default;
    ~VulkanRenderer();

    VulkanRenderer(const VulkanRenderer&) = delete;
    VulkanRenderer& operator=(const VulkanRenderer&) = delete;

    bool initialize(ANativeWindow* window, AAssetManager* assets);
    void shutdown();
    bool drawFrame();
    [[nodiscard]] const VulkanDeviceReport& deviceReport() const { return report_; }
    [[nodiscard]] const std::string& lastError() const { return lastError_; }

private:
    bool createInstance();
    bool selectPhysicalDevice();
    bool createDevice();
    bool createSwapchain();
    bool recreateSwapchain();
    void destroySwapchain();
    bool createGraphicsResources();
    void destroyGraphicsResources();
    bool createDepthResources();
    void destroyDepthResources();
    bool createMeshBuffers();
    void destroyMeshBuffers();
    bool createTextureResources();
    void destroyTextureResources();
    std::uint32_t findMemoryType(std::uint32_t typeBits, VkMemoryPropertyFlags properties) const;

    ANativeWindow* window_{nullptr};
    AAssetManager* assets_{nullptr};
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
    VkImage depthImage_{VK_NULL_HANDLE};
    VkDeviceMemory depthMemory_{VK_NULL_HANDLE};
    VkImageView depthImageView_{VK_NULL_HANDLE};
    VkFormat depthFormat_{VK_FORMAT_D32_SFLOAT};
    VkBuffer vertexBuffer_{VK_NULL_HANDLE};
    VkDeviceMemory vertexMemory_{VK_NULL_HANDLE};
    VkBuffer indexBuffer_{VK_NULL_HANDLE};
    VkDeviceMemory indexMemory_{VK_NULL_HANDLE};
    std::uint32_t indexCount_{0};
    VkImage textureImage_{VK_NULL_HANDLE};
    VkDeviceMemory textureMemory_{VK_NULL_HANDLE};
    VkImageView textureImageView_{VK_NULL_HANDLE};
    VkSampler textureSampler_{VK_NULL_HANDLE};
    VkDescriptorSetLayout textureSetLayout_{VK_NULL_HANDLE};
    VkDescriptorPool textureDescriptorPool_{VK_NULL_HANDLE};
    VkDescriptorSet textureDescriptorSet_{VK_NULL_HANDLE};
    std::chrono::steady_clock::time_point animationStart_{};
    std::chrono::steady_clock::time_point metricsStart_{};
    std::uint64_t metricsFrames_{0};
    VkCommandPool commandPool_{VK_NULL_HANDLE};
    VkCommandBuffer commandBuffer_{VK_NULL_HANDLE};
    VkSemaphore imageAvailable_{VK_NULL_HANDLE};
    VkSemaphore renderFinished_{VK_NULL_HANDLE};
    VkFence inFlight_{VK_NULL_HANDLE};
    std::vector<VkImage> swapchainImages_;
    std::vector<VkImageLayout> swapchainImageLayouts_;
    VulkanDeviceReport report_{};
    std::string lastError_;
};

} // namespace siwadroid

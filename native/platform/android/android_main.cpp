#include "renderer/vulkan/vulkan_renderer.h"

#include <game-activity/native_app_glue/android_native_app_glue.h>
#include <android/log.h>

#include <memory>

namespace {
constexpr char kTag[] = "SiwaDroidNative";

struct AppState {
    std::unique_ptr<siwadroid::VulkanRenderer> renderer;
    bool resumed{false};
    bool hasFocus{false};
};

void handleCommand(android_app* app, const std::int32_t command) {
    auto* state = static_cast<AppState*>(app->userData);
    if (state == nullptr) return;

    switch (command) {
        case APP_CMD_INIT_WINDOW:
            if (app->window != nullptr) {
                if (state->renderer) {
                    state->renderer->shutdown();
                    state->renderer.reset();
                }
                auto renderer = std::make_unique<siwadroid::VulkanRenderer>();
                if (!renderer->initialize(app->window, app->activity->assetManager)) {
                    __android_log_print(ANDROID_LOG_ERROR, kTag,
                        "Vulkan initialization failed: %s",
                        renderer->lastError().c_str());
                    renderer->shutdown();
                } else {
                    const auto& d = renderer->deviceReport();
                    __android_log_print(ANDROID_LOG_INFO, kTag,
                        "Vulkan device: %s API %u.%u.%u type=%u driver=%u vendor=%04x device=%04x",
                        d.deviceName.c_str(),
                        VK_VERSION_MAJOR(d.apiVersion),
                        VK_VERSION_MINOR(d.apiVersion),
                        VK_VERSION_PATCH(d.apiVersion),
                        d.deviceType, d.driverVersion, d.vendorId, d.deviceId);
                    __android_log_print(ANDROID_LOG_INFO, kTag,
                        "Vulkan limits: maxImage2D=%u uniformRange=%u storageRange=%u maxAllocations=%u descriptorSets=%u localHeapMiB=%llu heaps=%u types=%u",
                        d.maxImageDimension2D, d.maxUniformBufferRange,
                        d.maxStorageBufferRange, d.maxMemoryAllocationCount,
                        d.maxBoundDescriptorSets,
                        static_cast<unsigned long long>(d.deviceLocalHeapBytes / (1024ULL * 1024ULL)),
                        d.memoryHeapCount, d.memoryTypeCount);
                    __android_log_print(ANDROID_LOG_INFO, kTag,
                        "Vulkan queue: family=%u count=%u flags=0x%08x deviceExtensions=%u swapchain=%u",
                        d.graphicsQueueFamily, d.graphicsQueueCount,
                        d.graphicsQueueFlags, d.deviceExtensionCount,
                        d.swapchainExtension ? 1U : 0U);
                    __android_log_print(ANDROID_LOG_INFO, kTag,
                        "Vulkan optional features available (not enabled): geometryShader=%u tessellationShader=%u sparseBinding=%u samplerAnisotropy=%u",
                        d.geometryShaderAvailable ? 1U : 0U,
                        d.tessellationShaderAvailable ? 1U : 0U,
                        d.sparseBindingAvailable ? 1U : 0U,
                        d.samplerAnisotropyAvailable ? 1U : 0U);
                    __android_log_print(ANDROID_LOG_INFO, kTag,
                        "Vulkan surface: images=%u..%u (max=0 means unlimited) extent=%ux%u..%ux%u formats=%u",
                        d.surfaceMinImageCount, d.surfaceMaxImageCount,
                        d.surfaceMinWidth, d.surfaceMinHeight,
                        d.surfaceMaxWidth, d.surfaceMaxHeight, d.surfaceFormatCount);
                    state->renderer = std::move(renderer);
                }
            }
            break;
        case APP_CMD_TERM_WINDOW:
            if (state->renderer) state->renderer->shutdown();
            state->renderer.reset();
            break;
        case APP_CMD_RESUME:
            state->resumed = true;
            break;
        case APP_CMD_PAUSE:
            state->resumed = false;
            break;
        case APP_CMD_GAINED_FOCUS:
            state->hasFocus = true;
            break;
        case APP_CMD_LOST_FOCUS:
            state->hasFocus = false;
            break;
        default:
            break;
    }
}
}

extern "C" void android_main(android_app* app) {
    AppState state;
    app->userData = &state;
    app->onAppCmd = handleCommand;

    while (!app->destroyRequested) {
        const bool canRender = state.resumed && state.hasFocus && state.renderer != nullptr;
        int events = 0;
        android_poll_source* source = nullptr;
        const int timeout = canRender ? 0 : -1;
        const int ident = ALooper_pollOnce(timeout, nullptr, &events,
                                           reinterpret_cast<void**>(&source));
        if (ident >= 0 && source != nullptr) {
            source->process(app, source);
        }
        if (app->destroyRequested) break;

        if (state.resumed && state.hasFocus && state.renderer && !state.renderer->drawFrame()) {
            __android_log_print(ANDROID_LOG_ERROR, kTag, "Stopping renderer after fatal frame error: %s",
                                state.renderer->lastError().c_str());
            state.renderer->shutdown();
            state.renderer.reset();
        }
    }
    if (state.renderer) state.renderer->shutdown();
    state.renderer.reset();
    app->userData = nullptr;
}

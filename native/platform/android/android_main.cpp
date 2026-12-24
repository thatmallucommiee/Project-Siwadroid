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
                if (!renderer->initialize(app->window)) {
                    __android_log_print(ANDROID_LOG_ERROR, kTag,
                        "Vulkan initialization failed: %s",
                        renderer->lastError().c_str());
                    renderer->shutdown();
                } else {
                    const auto& d = renderer->deviceReport();
                    __android_log_print(ANDROID_LOG_INFO, kTag,
                        "Vulkan device: %s API %u.%u.%u vendor=%04x device=%04x",
                        d.deviceName.c_str(),
                        VK_VERSION_MAJOR(d.apiVersion),
                        VK_VERSION_MINOR(d.apiVersion),
                        VK_VERSION_PATCH(d.apiVersion),
                        d.vendorId, d.deviceId);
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
        while (ALooper_pollOnce(timeout, nullptr, &events,
                                reinterpret_cast<void**>(&source)) >= 0) {
            if (source != nullptr) source->process(app, source);
            if (app->destroyRequested) break;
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

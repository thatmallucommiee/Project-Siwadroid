#include "renderer/vulkan/vulkan_renderer.h"
#include "gameplay/third_person_controller.h"
#include "gameplay/touch_controls.h"
#include "gameplay/touch_event_adapter.h"

#include <game-activity/native_app_glue/android_native_app_glue.h>
#include <android/log.h>
#include <android/input.h>
#include <android/native_window.h>
#include <jni.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <chrono>
#include <span>
#include <memory>
#include <string>

namespace {
constexpr char kTag[] = "SiwaDroidNative";
constexpr int kActivePollTimeoutMs = 16; // Conservative 60 Hz event polling.

void appendJavaLog(android_app* app, const std::string& message) {
    if (app == nullptr || app->activity == nullptr ||
        app->activity->vm == nullptr || app->activity->javaGameActivity == nullptr) return;

    JavaVM* vm = app->activity->vm;
    JNIEnv* env = nullptr;
    bool attached = false;
    const jint envResult = vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6);
    if (envResult == JNI_EDETACHED) {
        if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK) return;
        attached = true;
    } else if (envResult != JNI_OK) {
        return;
    }

    jclass activityClass = env->GetObjectClass(app->activity->javaGameActivity);
    if (activityClass != nullptr) {
        const jmethodID appendMethod = env->GetMethodID(
            activityClass, "appendNativeLog", "(Ljava/lang/String;)V");
        if (appendMethod != nullptr) {
            jstring javaMessage = env->NewStringUTF(message.c_str());
            if (javaMessage != nullptr) {
                env->CallVoidMethod(app->activity->javaGameActivity, appendMethod, javaMessage);
                env->DeleteLocalRef(javaMessage);
            }
            if (env->ExceptionCheck()) {
                env->ExceptionDescribe();
                env->ExceptionClear();
            }
        } else if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
        env->DeleteLocalRef(activityClass);
    }
    if (attached) vm->DetachCurrentThread();
}

using Glyph = std::array<std::uint8_t, 7>;

// Compact 5x7 uppercase font used only by the software diagnostic fallback.
Glyph glyphFor(const char value) {
    static constexpr std::array<Glyph, 26> kFont{{
        Glyph{14,17,17,31,17,17,17}, Glyph{30,17,17,30,17,17,30},
        Glyph{14,17,16,16,16,17,14}, Glyph{30,17,17,17,17,17,30},
        Glyph{31,16,16,30,16,16,31}, Glyph{31,16,16,30,16,16,16},
        Glyph{14,17,16,23,17,17,15}, Glyph{17,17,17,31,17,17,17},
        Glyph{31,4,4,4,4,4,31}, Glyph{7,2,2,2,2,18,12},
        Glyph{17,18,20,24,20,18,17}, Glyph{16,16,16,16,16,16,31},
        Glyph{17,27,21,21,17,17,17}, Glyph{17,25,21,19,17,17,17},
        Glyph{14,17,17,17,17,17,14}, Glyph{30,17,17,30,16,16,16},
        Glyph{14,17,17,17,21,18,13}, Glyph{30,17,17,30,20,18,17},
        Glyph{15,16,16,14,1,1,30}, Glyph{31,4,4,4,4,4,4},
        Glyph{17,17,17,17,17,17,14}, Glyph{17,17,17,17,17,10,4},
        Glyph{17,17,17,21,21,21,10}, Glyph{17,17,10,4,10,17,17},
        Glyph{17,17,10,4,4,4,4}, Glyph{31,1,2,4,8,16,31}
    }};
    if (value < 'A' || value > 'Z') return Glyph{0,0,0,0,0,0,0};
    return kFont[static_cast<std::size_t>(value - 'A')];
}

void putPixel(ANativeWindow_Buffer& buffer, const int x, const int y,
              const std::uint8_t red, const std::uint8_t green,
              const std::uint8_t blue) {
    if (x < 0 || y < 0 || x >= buffer.width || y >= buffer.height) return;
    auto* pixels = static_cast<std::uint8_t*>(buffer.bits);
    auto* pixel = pixels + (static_cast<std::size_t>(y) *
                            static_cast<std::size_t>(buffer.stride) +
                            static_cast<std::size_t>(x)) * 4U;
    pixel[0] = red;
    pixel[1] = green;
    pixel[2] = blue;
    pixel[3] = 255;
}

void fillRect(ANativeWindow_Buffer& buffer, const int left, const int top,
              const int right, const int bottom, const std::uint8_t red,
              const std::uint8_t green, const std::uint8_t blue) {
    const int x0 = std::clamp(left, 0, buffer.width);
    const int x1 = std::clamp(right, 0, buffer.width);
    const int y0 = std::clamp(top, 0, buffer.height);
    const int y1 = std::clamp(bottom, 0, buffer.height);
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            putPixel(buffer, x, y, red, green, blue);
        }
    }
}

void drawPyramid(ANativeWindow_Buffer& buffer, const int centerX,
                 const int topY, const int baseY, const int halfWidth,
                 const std::array<std::uint8_t, 3>& light,
                 const std::array<std::uint8_t, 3>& shade) {
    const int height = std::max(1, baseY - topY);
    for (int y = std::max(0, topY); y < std::min(buffer.height, baseY); ++y) {
        const float t = static_cast<float>(y - topY) / static_cast<float>(height);
        const int half = static_cast<int>(static_cast<float>(halfWidth) * t);
        const int left = std::max(0, centerX - half);
        const int split = std::clamp(centerX, left, buffer.width);
        const int right = std::min(buffer.width, centerX + half);
        fillRect(buffer, left, y, split, y + 1, light[0], light[1], light[2]);
        fillRect(buffer, split, y, right, y + 1, shade[0], shade[1], shade[2]);
    }
}

void drawText(ANativeWindow_Buffer& buffer, const char* text, const int top,
              const int scale, const std::uint8_t red,
              const std::uint8_t green, const std::uint8_t blue) {
    if (text == nullptr || scale < 1) return;
    const std::string value(text);
    const int advance = 6 * scale;
    const int totalWidth = static_cast<int>(value.size()) * advance - scale;
    int cursor = std::max(0, (buffer.width - totalWidth) / 2);
    for (const char character : value) {
        const Glyph glyph = glyphFor(character);
        for (int row = 0; row < 7; ++row) {
            for (int column = 0; column < 5; ++column) {
                if ((glyph[static_cast<std::size_t>(row)] & (1U << (4 - column))) != 0) {
                    fillRect(buffer, cursor + column * scale, top + row * scale,
                             cursor + (column + 1) * scale,
                             top + (row + 1) * scale, red, green, blue);
                }
            }
        }
        cursor += advance;
    }
}

bool drawDiagnosticFallback(ANativeWindow* window) {
    if (window == nullptr) return false;
    const int geometryResult = ANativeWindow_setBuffersGeometry(
        window, 0, 0, WINDOW_FORMAT_RGBA_8888);
    if (geometryResult != 0) {
        __android_log_print(ANDROID_LOG_ERROR, kTag,
                            "Fallback buffer geometry failed: %d", geometryResult);
        return false;
    }

    ANativeWindow_Buffer buffer{};
    const int lockResult = ANativeWindow_lock(window, &buffer, nullptr);
    if (lockResult != 0) {
        __android_log_print(ANDROID_LOG_ERROR, kTag,
                            "Fallback window lock failed: %d", lockResult);
        return false;
    }

    const int horizon = buffer.height * 2 / 3;
    for (int y = 0; y < buffer.height; ++y) {
        const float t = static_cast<float>(y) /
                        static_cast<float>(std::max(1, buffer.height - 1));
        const auto red = static_cast<std::uint8_t>(18.0F + 42.0F * t);
        const auto green = static_cast<std::uint8_t>(34.0F + 38.0F * t);
        const auto blue = static_cast<std::uint8_t>(59.0F + 24.0F * t);
        fillRect(buffer, 0, y, buffer.width, y + 1, red, green, blue);
    }

    // Minimal desert silhouette: a visual fallback, not game content.
    fillRect(buffer, 0, horizon, buffer.width, buffer.height, 150, 99, 51);
    const int sunRadius = std::max(10, buffer.height / 22);
    const int sunX = buffer.width * 3 / 4;
    const int sunY = buffer.height / 3;
    for (int y = -sunRadius; y <= sunRadius; ++y) {
        for (int x = -sunRadius; x <= sunRadius; ++x) {
            if (x * x + y * y <= sunRadius * sunRadius) {
                putPixel(buffer, sunX + x, sunY + y, 244, 190, 112);
            }
        }
    }
    drawPyramid(buffer, buffer.width / 3, horizon / 3, horizon,
                buffer.width / 5, {205, 156, 91}, {116, 78, 45});
    drawPyramid(buffer, buffer.width * 3 / 5, horizon / 2, horizon,
                buffer.width / 7, {190, 139, 77}, {105, 69, 40});

    const int scale = std::max(2, std::min(buffer.width, buffer.height) / 180);
    drawText(buffer, "SIWADROID NATIVE", buffer.height * 3 / 4,
             scale, 255, 244, 224);
    drawText(buffer, "VULKAN NOT READY", buffer.height * 3 / 4 + 12 * scale,
             std::max(1, scale / 2), 255, 220, 170);
    const int postResult = ANativeWindow_unlockAndPost(window);
    if (postResult != 0) {
        __android_log_print(ANDROID_LOG_ERROR, kTag,
                            "Fallback post failed: %d", postResult);
        return false;
    }
    return true;
}

struct AppState {
    std::unique_ptr<siwadroid::VulkanRenderer> renderer;
    siwadroid::gameplay::TouchControls touchControls;
    siwadroid::gameplay::ThirdPersonController characterController;
    siwadroid::gameplay::StaticCollisionWorld collisionWorld;
    std::chrono::steady_clock::time_point previousFrameTime{
        std::chrono::steady_clock::now()};
    std::uint64_t receivedTouchEvents{0};
    bool inputStatusLogged{false};
    bool resumed{false};
    bool fallbackVisible{false};
    bool firstFrameLogged{false};
};

void processGameInput(android_app* app, AppState& state) {
    android_input_buffer* inputBuffer = android_app_swap_input_buffers(app);
    if (inputBuffer == nullptr) return;

    if (app->window != nullptr) {
        const float width = static_cast<float>(ANativeWindow_getWidth(app->window));
        const float height = static_cast<float>(ANativeWindow_getHeight(app->window));
        for (std::uint64_t eventIndex = 0;
             eventIndex < inputBuffer->motionEventsCount; ++eventIndex) {
            const GameActivityMotionEvent& event =
                inputBuffer->motionEvents[eventIndex];
            if (event.pointerCount == 0 ||
                (event.source & AINPUT_SOURCE_TOUCHSCREEN) != AINPUT_SOURCE_TOUCHSCREEN) {
                continue;
            }

            const std::int32_t actionMasked =
                event.action & AMOTION_EVENT_ACTION_MASK;
            const std::uint32_t actionIndex =
                static_cast<std::uint32_t>(
                    (event.action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
                    AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
            std::array<siwadroid::gameplay::PointerSample,
                       GAMEACTIVITY_MAX_NUM_POINTERS_IN_MOTION_EVENT> pointers{};
            const std::size_t pointerCount = std::min<std::size_t>(
                event.pointerCount, pointers.size());
            for (std::size_t pointerIndex = 0;
                 pointerIndex < pointerCount; ++pointerIndex) {
                const GameActivityPointerAxes& pointer = event.pointers[pointerIndex];
                pointers[pointerIndex] = {
                    pointer.id,
                    GameActivityPointerAxes_getX(&pointer),
                    GameActivityPointerAxes_getY(&pointer)
                };
            }

            siwadroid::gameplay::applyPointerEvent(
                state.touchControls,
                static_cast<siwadroid::gameplay::PointerEventAction>(actionMasked),
                actionIndex,
                std::span<const siwadroid::gameplay::PointerSample>(
                    pointers.data(), pointerCount),
                width, height);
            ++state.receivedTouchEvents;
        }
    } else {
        state.touchControls.cancelAll();
    }

    // GameActivity's input buffers own event history. Clear both queues only
    // after every event has been copied into SiwaDroid's own control state.
    android_app_clear_motion_events(inputBuffer);
    android_app_clear_key_events(inputBuffer);
}

void handleCommand(android_app* app, const std::int32_t command) {
    auto* state = static_cast<AppState*>(app->userData);
    if (state == nullptr) return;

    switch (command) {
        case APP_CMD_INIT_WINDOW:
            appendJavaLog(app, "APP_CMD_INIT_WINDOW: native surface is available");
            if (app->window != nullptr) {
                if (state->renderer) state->renderer->shutdown();
                state->renderer = std::make_unique<siwadroid::VulkanRenderer>();
                state->fallbackVisible = false;
                state->firstFrameLogged = false;
                state->previousFrameTime = std::chrono::steady_clock::now();
                if (!state->renderer->initialize(app->window)) {
                    const std::string error = state->renderer->lastError();
                    __android_log_print(ANDROID_LOG_ERROR, kTag,
                        "Vulkan triangle renderer initialization failed: %s", error.c_str());
                    appendJavaLog(app, "Vulkan initialization failed: " + error);
                    state->renderer.reset();
                    state->fallbackVisible = drawDiagnosticFallback(app->window);
                    appendJavaLog(app, state->fallbackVisible
                        ? "Software diagnostic fallback was drawn"
                        : "Software diagnostic fallback FAILED to draw");
                } else {
                    const auto& d = state->renderer->deviceReport();
                    __android_log_print(ANDROID_LOG_INFO, kTag,
                        "Vulkan triangle renderer active: %s API %u.%u.%u vendor=%04x device=%04x",
                        d.deviceName.c_str(),
                        VK_VERSION_MAJOR(d.apiVersion),
                        VK_VERSION_MINOR(d.apiVersion),
                        VK_VERSION_PATCH(d.apiVersion),
                        d.vendorId, d.deviceId);
                    appendJavaLog(app, "Vulkan renderer initialized: " + d.deviceName +
                        " API " + std::to_string(VK_VERSION_MAJOR(d.apiVersion)) + "." +
                        std::to_string(VK_VERSION_MINOR(d.apiVersion)) + "." +
                        std::to_string(VK_VERSION_PATCH(d.apiVersion)) +
                        " vendor=" + std::to_string(d.vendorId) +
                        " device=" + std::to_string(d.deviceId));
                }
            }
            break;
        case APP_CMD_TERM_WINDOW:
            appendJavaLog(app, "APP_CMD_TERM_WINDOW: native surface is being destroyed");
            if (state->renderer) state->renderer->shutdown();
            state->renderer.reset();
            state->fallbackVisible = false;
            break;
        case APP_CMD_RESUME:
        case APP_CMD_GAINED_FOCUS:
            state->resumed = true;
            appendJavaLog(app, "App resumed / gained focus");
            if (!state->renderer && !state->fallbackVisible) {
                state->fallbackVisible = drawDiagnosticFallback(app->window);
            }
            break;
        case APP_CMD_PAUSE:
        case APP_CMD_LOST_FOCUS:
            state->touchControls.cancelAll();
            state->resumed = false;
            appendJavaLog(app, "App paused / lost focus");
            break;
        default:
            break;
    }
}
}

extern "C" void android_main(android_app* app) {
    AppState state;
    appendJavaLog(app, "android_main entered; native event loop started");
    app->userData = &state;
    app->onAppCmd = handleCommand;

    while (!app->destroyRequested) {
        int events = 0;
        android_poll_source* source = nullptr;
        // Keep the game simulation ticking while resumed even if the Vulkan
        // renderer has failed and the diagnostic fallback is visible.
        const int timeout = state.resumed ? kActivePollTimeoutMs : -1;

        // Process one looper result per iteration. Draining the looper with a
        // blocking poll inside a nested loop can postpone rendering while
        // Android keeps delivering input/window callbacks.
        const int ident = ALooper_pollOnce(
            timeout, nullptr, &events, reinterpret_cast<void**>(&source));
        if (ident >= 0 && source != nullptr) {
            source->process(app, source);
        }
        if (app->destroyRequested) break;

        processGameInput(app, state);
        if (state.resumed) {
            const auto now = std::chrono::steady_clock::now();
            const float deltaSeconds = std::chrono::duration<float>(
                now - state.previousFrameTime).count();
            state.previousFrameTime = now;
            const siwadroid::gameplay::TouchControlFrame controls =
                state.touchControls.consumeFrame();
            state.characterController.update(
                controls.character, deltaSeconds, state.collisionWorld);

            if (!state.inputStatusLogged && state.receivedTouchEvents > 0) {
                appendJavaLog(app,
                    "GameActivity touch stream is connected to the native character controller");
                state.inputStatusLogged = true;
            }
        }

        if (state.resumed && state.renderer) {
            if (!state.firstFrameLogged) {
                appendJavaLog(app, "Entering active Vulkan frame loop");
            }
            if (!state.renderer->drawFrame()) {
                const std::string error = state.renderer->lastError();
                __android_log_print(ANDROID_LOG_ERROR, kTag,
                                    "Vulkan frame failed: %s", error.c_str());
                appendJavaLog(app, "Vulkan frame failed: " + error);
                state.renderer->shutdown();
                state.renderer.reset();
                state.fallbackVisible = drawDiagnosticFallback(app->window);
                appendJavaLog(app, state.fallbackVisible
                    ? "Software fallback drawn after Vulkan frame failure"
                    : "Software fallback FAILED after Vulkan frame failure");
            } else if (!state.firstFrameLogged) {
                state.firstFrameLogged = true;
                appendJavaLog(app, "First Vulkan frame submitted and presented successfully");
            }
        }
    }
    appendJavaLog(app, "Native event loop shutting down");
    if (state.renderer) state.renderer->shutdown();
    state.renderer.reset();
    app->userData = nullptr;
}

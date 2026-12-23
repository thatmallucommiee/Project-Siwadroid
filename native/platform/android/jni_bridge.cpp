#include "core/engine_host.h"

#include <jni.h>
#include <android/log.h>

#include <memory>
#include <mutex>

namespace {
constexpr char kLogTag[] = "SiwaDroidNative";
std::mutex gEngineMutex;
std::unique_ptr<siwadroid::EngineHost> gEngine;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_siwadroid_nativebridge_NativeEngine_nativeCreate(
        JNIEnv*, jobject) {
    std::scoped_lock lock(gEngineMutex);
    if (gEngine) {
        return JNI_TRUE;
    }
    auto engine = std::make_unique<siwadroid::EngineHost>();
    if (!engine->create()) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "EngineHost creation failed");
        return JNI_FALSE;
    }
    gEngine = std::move(engine);
    return JNI_TRUE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_siwadroid_nativebridge_NativeEngine_nativeSetSurfaceSize(
        JNIEnv*, jobject, jint width, jint height) {
    std::scoped_lock lock(gEngineMutex);
    if (gEngine && width > 0 && height > 0) {
        gEngine->setSurfaceSize(static_cast<std::uint32_t>(width),
                                static_cast<std::uint32_t>(height));
    }
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_siwadroid_nativebridge_NativeEngine_nativeStart(
        JNIEnv*, jobject) {
    std::scoped_lock lock(gEngineMutex);
    return gEngine && gEngine->start() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_siwadroid_nativebridge_NativeEngine_nativeRenderFrame(
        JNIEnv*, jobject) {
    std::scoped_lock lock(gEngineMutex);
    if (gEngine) {
        gEngine->renderFrame();
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_siwadroid_nativebridge_NativeEngine_nativeStop(
        JNIEnv*, jobject) {
    std::scoped_lock lock(gEngineMutex);
    if (gEngine) {
        gEngine->stop();
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_siwadroid_nativebridge_NativeEngine_nativeDestroy(
        JNIEnv*, jobject) {
    std::scoped_lock lock(gEngineMutex);
    if (gEngine) {
        gEngine->destroy();
        gEngine.reset();
    }
}

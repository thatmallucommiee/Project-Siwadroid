#include "assets/origins_forge_v28_index.h"

#include <jni.h>
#include <android/log.h>

#include <cerrno>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <unistd.h>
#include <vector>

namespace {
constexpr char kTag[] = "SiwaDroidNative";

struct ForgeArchive {
    int fd{-1};
    std::uint64_t size{};
    std::string name;
    siwadroid::origins::ForgeV28Index index;

    ~ForgeArchive() {
        if (fd >= 0) close(fd);
    }
};

std::mutex gArchiveMutex;
std::vector<std::unique_ptr<ForgeArchive>> gArchives;

bool readArchiveAt(void* context, std::uint64_t offset,
                   std::uint8_t* destination, std::size_t length) {
    const auto* archive = static_cast<const ForgeArchive*>(context);
    if (archive == nullptr || archive->fd < 0 || destination == nullptr ||
        offset > archive->size || length > archive->size - offset ||
        offset > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max())) {
        return false;
    }

    std::size_t completed = 0;
    while (completed < length) {
        const std::uint64_t current = offset + completed;
        if (current > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max())) return false;
        const ssize_t count = pread(archive->fd, destination + completed,
                                    length - completed, static_cast<off_t>(current));
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) return false;
        completed += static_cast<std::size_t>(count);
    }
    return true;
}

std::string readJavaString(JNIEnv* env, jstring value) {
    if (value == nullptr) return {};
    const char* chars = env->GetStringUTFChars(value, nullptr);
    if (chars == nullptr) return {};
    std::string result(chars);
    env->ReleaseStringUTFChars(value, chars);
    return result;
}
} // namespace

extern "C" JNIEXPORT void JNICALL
Java_com_siwadroid_nativeapp_MainActivity_nativeBeginForgeScan(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gArchiveMutex);
    gArchives.clear();
    __android_log_print(ANDROID_LOG_INFO, kTag, "Beginning user-selected Origins Forge scan");
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_siwadroid_nativeapp_MainActivity_nativeAddForgeArchive(
        JNIEnv* env, jclass, jint sourceFd, jlong sourceSize, jstring displayName) {
    if (sourceFd < 0 || sourceSize <= 0) return JNI_FALSE;

    auto archive = std::make_unique<ForgeArchive>();
    archive->fd = dup(sourceFd);
    if (archive->fd < 0) {
        __android_log_print(ANDROID_LOG_ERROR, kTag,
                            "Could not duplicate selected Forge descriptor: errno=%d", errno);
        return JNI_FALSE;
    }
    archive->size = static_cast<std::uint64_t>(sourceSize);
    archive->name = readJavaString(env, displayName);
    if (archive->name.empty()) archive->name = "unnamed.forge";

    std::string error;
    if (!siwadroid::origins::parseOriginsForgeV28Index(
            archive->size, readArchiveAt, archive.get(), &archive->index, &error)) {
        __android_log_print(ANDROID_LOG_WARN, kTag,
                            "Skipping unsupported Forge archive %s: %s",
                            archive->name.c_str(), error.c_str());
        return JNI_FALSE;
    }

    __android_log_print(ANDROID_LOG_INFO, kTag,
                        "Indexed Origins Forge v28 archive: %s entries=%u size=%llu",
                        archive->name.c_str(), archive->index.entryCount,
                        static_cast<unsigned long long>(archive->size));
    {
        std::lock_guard<std::mutex> lock(gArchiveMutex);
        gArchives.push_back(std::move(archive));
    }
    return JNI_TRUE;
}

extern "C" JNIEXPORT jint JNICALL
Java_com_siwadroid_nativeapp_MainActivity_nativeGetIndexedArchiveCount(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gArchiveMutex);
    return static_cast<jint>(gArchives.size());
}

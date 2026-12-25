#include "assets/origins_forge_v28_index.h"
#include "assets/origins_v2_container.h"
#include "assets/havok_tagfile.h"
#include "assets/origins_decoded_bundle.h"

#include <jni.h>
#include <android/log.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <limits>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <unistd.h>
#include <vector>

namespace {
constexpr char kTag[] = "SiwaDroidNative";
constexpr std::uint32_t kMaxArchiveResourceBytes = 64U * 1024U * 1024U;

struct ForgeArchive {
    int fd{-1};
    std::uint64_t size{};
    std::string name;
    siwadroid::origins::ForgeV28Index index;
    std::unordered_map<std::string, siwadroid::origins::ForgeV28Entry> selectedEntries;
    std::unordered_set<std::string> duplicateEntries;

    ~ForgeArchive() {
        if (fd >= 0) close(fd);
    }
};

std::mutex gArchiveMutex;
std::vector<std::unique_ptr<ForgeArchive>> gArchives;
std::vector<siwadroid::origins::DecodedChunkRecord> gDecodedChunks;

std::mutex gReportMutex;
std::string gProbeReport;
constexpr std::size_t kMaxProbeReportBytes = 512U * 1024U;

void resetProbeReport() {
    std::lock_guard<std::mutex> lock(gReportMutex);
    gProbeReport.clear();
    gProbeReport = "SiwaDroid Origins resource report\n";
}

void appendProbeReport(const char* format, ...) {
    if (format == nullptr) return;
    char line[2048]{};
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    if (written <= 0) return;

    std::lock_guard<std::mutex> lock(gReportMutex);
    if (gProbeReport.size() >= kMaxProbeReportBytes) return;
    const std::size_t length = std::min<std::size_t>(
        static_cast<std::size_t>(written), sizeof(line) - 1U);
    const std::size_t remaining = kMaxProbeReportBytes - gProbeReport.size();
    gProbeReport.append(line, std::min(length, remaining));
    if (gProbeReport.size() < kMaxProbeReportBytes) gProbeReport.push_back('\n');
}

std::string getProbeReport() {
    std::lock_guard<std::mutex> lock(gReportMutex);
    return gProbeReport;
}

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

std::uint64_t fnv1a64(std::span<const std::uint8_t> bytes) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (const std::uint8_t byte : bytes) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    }
    return hash;
}

constexpr std::array<const char*, 5> kWantedOriginsResources{
    "EGY_RUI_Block_Stone_02A",
    "EGY_RUI_Block_Stone_02A_LOD0",
    "EGY_RUI_Block_Stone_02A_LOD1",
    "EGY_RUI_Block_Stone_02A_LOD2",
    "EGY_RUI_Block_Stone_02A_LOD3"
};

bool cacheWantedOriginsEntry(void* context,
                             const siwadroid::origins::ForgeV28Entry& entry) {
    auto* archive = static_cast<ForgeArchive*>(context);
    if (archive == nullptr) return false;
    for (const char* wanted : kWantedOriginsResources) {
        if (entry.name != wanted) continue;
        const std::string key(wanted);
        if (archive->selectedEntries.find(key) != archive->selectedEntries.end()) {
            archive->selectedEntries.erase(key);
            archive->duplicateEntries.insert(key);
            continue;
        }
        if (archive->duplicateEntries.find(key) == archive->duplicateEntries.end())
            archive->selectedEntries.emplace(key, entry);
    }
    return true;
}
} // namespace

extern "C" JNIEXPORT void JNICALL
Java_com_siwadroid_nativeapp_MainActivity_nativeBeginForgeScan(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gArchiveMutex);
    gArchives.clear();
    gDecodedChunks.clear();
    resetProbeReport();
    appendProbeReport("Beginning user-selected Origins Forge scan");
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
        appendProbeReport("ARCHIVE_SKIPPED %s reason=%s", archive->name.c_str(), error.c_str());
        __android_log_print(ANDROID_LOG_INFO, kTag,
                            "Skipping non-v28 or unsupported Forge archive %s: %s",
                            archive->name.c_str(), error.c_str());
        return JNI_FALSE;
    }

    // Scan entry tables in bounded windows. The callback retains only target resources,
    // avoiding two random pread calls for every entry and another full scan per LOD.
    if (!siwadroid::origins::visitOriginsForgeV28Entries(
            archive->index, readArchiveAt, archive.get(),
            cacheWantedOriginsEntry, archive.get(), &error)) {
        appendProbeReport("ARCHIVE_INDEX_FAILED %s reason=%s", archive->name.c_str(), error.c_str());
        __android_log_print(ANDROID_LOG_WARN, kTag,
            "Could not complete Forge name-table scan for %s: %s",
            archive->name.c_str(), error.c_str());
        return JNI_FALSE;
    }
    appendProbeReport("ARCHIVE %s entries=%u selected=%zu duplicate-names=%zu size=%llu",
        archive->name.c_str(), archive->index.entryCount,
        archive->selectedEntries.size(), archive->duplicateEntries.size(),
        static_cast<unsigned long long>(archive->size));
    for (const auto& [resourceName, selectedEntry] : archive->selectedEntries) {
        appendProbeReport("  RESOURCE_INDEX %s id=%llu offset=%llu stored=%u",
            resourceName.c_str(), static_cast<unsigned long long>(selectedEntry.resourceId),
            static_cast<unsigned long long>(selectedEntry.resourceOffset), selectedEntry.storedSize);
    }
    __android_log_print(ANDROID_LOG_INFO, kTag,
                        "Indexed Origins Forge v28 archive: %s entries=%u selected=%zu duplicate-names=%zu size=%llu",
                        archive->name.c_str(), archive->index.entryCount,
                        archive->selectedEntries.size(), archive->duplicateEntries.size(),
                        static_cast<unsigned long long>(archive->size));
    {
        std::lock_guard<std::mutex> lock(gArchiveMutex);
        gArchives.push_back(std::move(archive));
    }
    return JNI_TRUE;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_siwadroid_nativeapp_MainActivity_nativeGetIndexedArchiveCount(JNIEnv* env, jclass) {
    std::size_t count = 0;
    {
        std::lock_guard<std::mutex> lock(gArchiveMutex);
        count = gArchives.size();
    }
    appendProbeReport("INDEXED_ARCHIVE_COUNT %zu", count);
    const std::string report = getProbeReport();
    return env->NewStringUTF(report.c_str());
}

extern "C" JNIEXPORT jint JNICALL
Java_com_siwadroid_nativeapp_MainActivity_nativeGetDecodedOriginsChunkCount(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(gArchiveMutex);
    return static_cast<jint>(std::min<std::size_t>(
        gDecodedChunks.size(), static_cast<std::size_t>(std::numeric_limits<jint>::max())));
}

extern "C" JNIEXPORT jlong JNICALL
Java_com_siwadroid_nativeapp_MainActivity_nativeExportDecodedOrigins(JNIEnv*, jclass, jint outputFd) {
    if (outputFd < 0) return static_cast<jlong>(-1);

    std::vector<siwadroid::origins::DecodedChunkRecord> chunks;
    {
        std::lock_guard<std::mutex> lock(gArchiveMutex);
        chunks = gDecodedChunks;
    }

    std::vector<std::uint8_t> bundle;
    std::string error;
    if (!siwadroid::origins::buildDecodedChunkBundle(chunks, &bundle, &error)) {
        __android_log_print(ANDROID_LOG_ERROR, kTag,
            "Could not build decoded Origins bundle: %s", error.c_str());
        return static_cast<jlong>(-1);
    }

    const int fd = dup(outputFd);
    if (fd < 0) {
        __android_log_print(ANDROID_LOG_ERROR, kTag,
            "Could not duplicate decoded Origins output descriptor: errno=%d", errno);
        return static_cast<jlong>(-1);
    }
    std::size_t completed = 0;
    while (completed < bundle.size()) {
        const ssize_t count = write(fd, bundle.data() + completed, bundle.size() - completed);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) {
            __android_log_print(ANDROID_LOG_ERROR, kTag,
                "Decoded Origins bundle write failed: errno=%d", errno);
            close(fd);
            return static_cast<jlong>(-1);
        }
        completed += static_cast<std::size_t>(count);
    }
    if (fsync(fd) != 0) {
        __android_log_print(ANDROID_LOG_WARN, kTag,
            "Decoded Origins bundle fsync failed: errno=%d", errno);
    }
    close(fd);
    __android_log_print(ANDROID_LOG_INFO, kTag,
        "Exported decoded Origins chunks: count=%zu bytes=%zu",
        chunks.size(), bundle.size());
    return static_cast<jlong>(bundle.size());
}

extern "C" JNIEXPORT jint JNICALL
Java_com_siwadroid_nativeapp_MainActivity_nativeProbeOriginsResource(
        JNIEnv* env, jclass, jstring requestedName) {
    const std::string name = readJavaString(env, requestedName);
    if (name.empty()) return 0;

    std::lock_guard<std::mutex> lock(gArchiveMutex);
    for (const auto& archive : gArchives) {
        std::string error;
        if (archive->duplicateEntries.find(name) != archive->duplicateEntries.end()) {
            __android_log_print(ANDROID_LOG_WARN, kTag,
                "Origins resource name is duplicated in archive %s: %s",
                archive->name.c_str(), name.c_str());
            continue;
        }
        const auto selected = archive->selectedEntries.find(name);
        if (selected == archive->selectedEntries.end()) continue;
        const auto& entry = selected->second;

        std::vector<std::uint8_t> resource;
        if (!siwadroid::origins::readOriginsForgeV28Resource(
                archive->index, entry, readArchiveAt, archive.get(),
                kMaxArchiveResourceBytes, &resource, &error)) {
            appendProbeReport("RESOURCE_READ_FAILED %s archive=%s reason=%s",
                name.c_str(), archive->name.c_str(), error.c_str());
            __android_log_print(ANDROID_LOG_WARN, kTag,
                "Found Origins resource %s in %s, but bounded read failed: %s",
                name.c_str(), archive->name.c_str(), error.c_str());
            return 0;
        }

        std::vector<siwadroid::origins::ContainerRecord> containers;
        if (!siwadroid::origins::parseOriginsV2Resource(resource, &containers, &error)) {
            appendProbeReport("RESOURCE_FRAMING_FAILED %s archive=%s bytes=%u reason=%s",
                name.c_str(), archive->name.c_str(), entry.storedSize, error.c_str());
            __android_log_print(ANDROID_LOG_INFO, kTag,
                "Found Origins resource %s in %s (%u bytes), but v2 framing did not match: %s",
                name.c_str(), archive->name.c_str(), entry.storedSize, error.c_str());
            return 0;
        }

        appendProbeReport("RESOURCE %s archive=%s id=%llu bytes=%u wrappers=%zu",
            name.c_str(), archive->name.c_str(),
            static_cast<unsigned long long>(entry.resourceId),
            entry.storedSize, containers.size());
        __android_log_print(ANDROID_LOG_INFO, kTag,
            "Origins resource found: %s archive=%s id=%llu bytes=%u wrappers=%zu",
            name.c_str(), archive->name.c_str(),
            static_cast<unsigned long long>(entry.resourceId),
            entry.storedSize, containers.size());

        jint decodedCount = 0;
        for (std::size_t containerIndex = 0; containerIndex < containers.size(); ++containerIndex) {
            const auto& container = containers[containerIndex];
            appendProbeReport("  WRAPPER %zu codec=%u chunks=%u",
                containerIndex, container.codecTypeByte, container.chunkCount);
            __android_log_print(ANDROID_LOG_INFO, kTag,
                "Origins resource wrapper %zu: codec=%u chunks=%u",
                containerIndex, container.codecTypeByte, container.chunkCount);

            if (container.codecTypeByte != 8U) continue;
            for (std::size_t chunkIndex = 0; chunkIndex < container.chunks.size(); ++chunkIndex) {
                const auto& chunk = container.chunks[chunkIndex];
                if (chunk.dataOffset > resource.size() || chunk.storedSize > resource.size() - chunk.dataOffset)
                    continue;

                // Codec-8 wrappers can contain raw chunks and Oodle chunks. The
                // decoder copies equal-size raw chunks and decompresses the rest.
                std::vector<std::uint8_t> decoded;
                if (!siwadroid::origins::decodeOriginsV2Chunk(
                        resource, container, chunkIndex, &decoded, &error)) {
                    appendProbeReport("  DECODE_FAILED wrapper=%zu chunk=%zu stored=%u decoded=%u reason=%s",
                        containerIndex, chunkIndex, chunk.storedSize, chunk.decodedSize, error.c_str());
                    __android_log_print(ANDROID_LOG_WARN, kTag,
                        "Origins chunk decode failed: wrapper=%zu chunk=%zu stored=%u decoded=%u: %s",
                        containerIndex, chunkIndex, chunk.storedSize, chunk.decodedSize, error.c_str());
                    continue;
                }
                const std::uint64_t hash = fnv1a64(decoded);
                siwadroid::origins::DecodedChunkRecord artifact;
                artifact.resourceName = name;
                artifact.wrapperIndex = static_cast<std::uint32_t>(containerIndex);
                artifact.chunkIndex = static_cast<std::uint32_t>(chunkIndex);
                artifact.codecType = container.codecTypeByte;
                artifact.storedSize = chunk.storedSize;
                artifact.decodedSize = chunk.decodedSize;
                artifact.bytes = decoded;
                gDecodedChunks.push_back(std::move(artifact));
                appendProbeReport("  DECODED wrapper=%zu chunk=%zu bytes=%zu fnv1a64=%016llx",
                    containerIndex, chunkIndex, decoded.size(),
                    static_cast<unsigned long long>(hash));
                __android_log_print(ANDROID_LOG_INFO, kTag,
                    "Origins chunk decoded: wrapper=%zu chunk=%zu bytes=%zu fnv1a64=%016llx",
                    containerIndex, chunkIndex, decoded.size(),
                    static_cast<unsigned long long>(hash));

                char prefixHex[32U * 3U + 1U]{};
                const std::size_t previewBytes = std::min<std::size_t>(decoded.size(), 32U);
                for (std::size_t byteIndex = 0; byteIndex < previewBytes; ++byteIndex) {
                    std::snprintf(prefixHex + byteIndex * 3U,
                                  sizeof(prefixHex) - byteIndex * 3U,
                                  "%02x ", decoded[byteIndex]);
                }
                appendProbeReport("  PREFIX %s", prefixHex);
                __android_log_print(ANDROID_LOG_INFO, kTag,
                    "Origins decoded prefix: %s", prefixHex);
                siwadroid::havok::TagfileLayout layout{};
                std::string tagfileError;
                if (siwadroid::havok::parseTagfileLayout(decoded, &layout, &tagfileError)) {
                    const std::string sdk(layout.info.sdkVersion.begin(), layout.info.sdkVersion.end());
                    const auto& rootItem = layout.items[1];
                    const auto& rootType = layout.types[rootItem.typeIndex];
                    appendProbeReport("  HAVOK SDKV=%s supported=%u sections=%u types=%zu items=%zu DATA=%zu root=%s fields=%zu",
                        sdk.c_str(), layout.info.supportedSdkVersion ? 1U : 0U,
                        layout.info.sectionCount, layout.types.size(), layout.items.size(),
                        layout.dataSize, rootType.name.c_str(), rootType.fields.size());
                    __android_log_print(ANDROID_LOG_INFO, kTag,
                        "Havok TAG0 metadata: SDKV=%s supported=%u sections=%u types=%zu items=%zu DATA=%zu bytes root=%s fields=%zu",
                        sdk.c_str(), layout.info.supportedSdkVersion ? 1U : 0U,
                        layout.info.sectionCount, layout.types.size(), layout.items.size(),
                        layout.dataSize, rootType.name.c_str(), rootType.fields.size());
                    for (const auto& field : rootType.fields) {
                        const auto& fieldType = layout.types[field.typeIndex];
                        appendProbeReport("    ROOT_FIELD %s offset=%u type=%s format=0x%llx",
                            field.name.c_str(), field.offset, fieldType.name.c_str(),
                            static_cast<unsigned long long>(fieldType.format));
                        __android_log_print(ANDROID_LOG_INFO, kTag,
                            "Havok root field: %s offset=%u type=%s format=0x%llx",
                            field.name.c_str(), field.offset, fieldType.name.c_str(),
                            static_cast<unsigned long long>(fieldType.format));
                    }
                    std::unordered_map<std::string, std::uint32_t> classCounts;
                    for (std::size_t itemIndex = 1; itemIndex < layout.items.size(); ++itemIndex) {
                        const auto& item = layout.items[itemIndex];
                        if (item.kind != 0x10U || item.typeIndex >= layout.types.size()) continue;
                        ++classCounts[layout.types[item.typeIndex].name];
                    }
                    for (const auto& [className, count] : classCounts) {
                        if (className.find("Mesh") != std::string::npos ||
                            className.find("Geometry") != std::string::npos ||
                            className.find("RootLevel") != std::string::npos ||
                            className.find("hknp") != std::string::npos) {
                            appendProbeReport("    GEOMETRY_CLASS %s objects=%u",
                                className.c_str(), count);
                            __android_log_print(ANDROID_LOG_INFO, kTag,
                                "Havok geometry class: %s objects=%u",
                                className.c_str(), count);
                        }
                    }
                    std::unordered_set<std::uint32_t> arrayTypesLogged;
                    for (std::size_t itemIndex = 1; itemIndex < layout.items.size(); ++itemIndex) {
                        const auto& item = layout.items[itemIndex];
                        if (item.kind != 0x10U || item.typeIndex >= layout.types.size()) continue;
                        const auto& objectType = layout.types[item.typeIndex];
                        const bool geometryClass =
                            objectType.name.find("Mesh") != std::string::npos ||
                            objectType.name.find("Geometry") != std::string::npos ||
                            objectType.name.find("hknp") != std::string::npos;
                        if (!geometryClass || !arrayTypesLogged.insert(item.typeIndex).second) continue;
                        std::unordered_set<std::string> inspectedFields;
                        std::uint32_t declaringType = item.typeIndex;
                        for (std::size_t depth = 0; depth < layout.types.size() &&
                             declaringType != 0 && declaringType < layout.types.size(); ++depth) {
                            const auto& declaringClass = layout.types[declaringType];
                            for (const auto& field : declaringClass.fields) {
                                if (!inspectedFields.insert(field.name).second) continue;
                                if (field.typeIndex < layout.types.size()) {
                                    const auto& fieldType = layout.types[field.typeIndex];
                                    appendProbeReport("      FIELD class=%s declared-by=%s name=%s offset=%u type=%s format=0x%llx size=%u subtype=%u",
                                        objectType.name.c_str(), declaringClass.name.c_str(),
                                        field.name.c_str(), field.offset, fieldType.name.c_str(),
                                        static_cast<unsigned long long>(fieldType.format),
                                        fieldType.size, fieldType.subtype);
                                    __android_log_print(ANDROID_LOG_INFO, kTag,
                                        "Havok geometry field: class=%s declared-by=%s name=%s offset=%u type=%s type-format=0x%llx type-size=%u subtype=%u",
                                        objectType.name.c_str(), declaringClass.name.c_str(),
                                        field.name.c_str(), field.offset, fieldType.name.c_str(),
                                        static_cast<unsigned long long>(fieldType.format),
                                        fieldType.size, fieldType.subtype);
                                }
                                siwadroid::havok::TagfileArrayRef array{};
                                if (!siwadroid::havok::readTagfileArrayField(
                                        layout, decoded, static_cast<std::uint32_t>(itemIndex),
                                        field.name, &array, &tagfileError)) {
                                    continue;
                                }
                                if (array.elementTypeIndex >= layout.types.size()) continue;
                                const auto& elementType = layout.types[array.elementTypeIndex];
                                appendProbeReport("      ARRAY class=%s field=%s declared-by=%s count=%u element=%s item=%u",
                                    objectType.name.c_str(), field.name.c_str(),
                                    declaringClass.name.c_str(), array.count,
                                    elementType.name.c_str(), array.itemIndex);
                                __android_log_print(ANDROID_LOG_INFO, kTag,
                                    "Havok geometry array: class=%s field=%s declared-by=%s count=%u element=%s item=%u",
                                    objectType.name.c_str(), field.name.c_str(),
                                    declaringClass.name.c_str(), array.count,
                                    elementType.name.c_str(), array.itemIndex);
                            }
                            declaringType = declaringClass.parent;
                        }
                    }
                } else {
                    appendProbeReport("  HAVOK_PARSE_FAILED wrapper=%zu chunk=%zu reason=%s",
                        containerIndex, chunkIndex, tagfileError.c_str());
                    __android_log_print(ANDROID_LOG_INFO, kTag,
                        "Decoded Origins chunk is not a supported in-file TYPE TAG0: wrapper=%zu chunk=%zu: %s",
                        containerIndex, chunkIndex, tagfileError.c_str());
                }
                ++decodedCount;
            }
        }
        return decodedCount;
    }

    appendProbeReport("RESOURCE_MISSING %s", name.c_str());
    __android_log_print(ANDROID_LOG_INFO, kTag,
        "Origins resource name not present in indexed Forge v28 archives: %s", name.c_str());
    return 0;
}


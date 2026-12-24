#include "assets/forge/forge_v28_index.h"

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <iterator>
#include <string>
#include <vector>

#include <sys/types.h>
#include <unistd.h>

namespace siwadroid::assets {
namespace {

constexpr std::uint64_t kIndexHeaderOffset = 0x41A;
constexpr std::uint64_t kChunkPointerOffset = 0x43E;
constexpr std::size_t kChunkDescriptorSize = 44;
constexpr std::size_t kOffsetRecordSize = 20;
constexpr std::size_t kMetadataRecordSize = 192;
constexpr std::uint32_t kMaximumEntries = 2'000'000;
constexpr std::size_t kMaximumRelevantEntries = 48;
constexpr std::uint64_t kNoNextChunk = std::numeric_limits<std::uint64_t>::max();

std::uint32_t readU32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

std::uint64_t readU64(const std::uint8_t* p) {
    return static_cast<std::uint64_t>(readU32(p)) |
           (static_cast<std::uint64_t>(readU32(p + 4)) << 32U);
}

bool checkedMultiply(std::uint64_t a, std::uint64_t b, std::uint64_t* out) {
    if (out == nullptr || (a != 0 && b > std::numeric_limits<std::uint64_t>::max() / a)) {
        return false;
    }
    *out = a * b;
    return true;
}

bool checkedAdd(std::uint64_t a, std::uint64_t b, std::uint64_t* out) {
    if (out == nullptr || b > std::numeric_limits<std::uint64_t>::max() - a) {
        return false;
    }
    *out = a + b;
    return true;
}

bool readExact(int fd, std::uint64_t baseOffset, std::uint64_t fileSize,
               std::uint64_t relativeOffset, void* destination,
               std::size_t length, std::string* error) {
    if (destination == nullptr || relativeOffset > fileSize ||
        static_cast<std::uint64_t>(length) > fileSize - relativeOffset) {
        if (error) *error = "Forge read is outside the selected file bounds";
        return false;
    }

    std::uint64_t absoluteOffset = 0;
    if (!checkedAdd(baseOffset, relativeOffset, &absoluteOffset) ||
        absoluteOffset > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max()) ||
        static_cast<std::uint64_t>(length) >
            static_cast<std::uint64_t>(std::numeric_limits<off_t>::max()) - absoluteOffset) {
        if (error) *error = "Forge offset exceeds the platform file-offset range";
        return false;
    }

    auto* output = static_cast<std::uint8_t*>(destination);
    std::size_t completed = 0;
    while (completed < length) {
        const auto position = static_cast<off_t>(absoluteOffset + completed);
        const ssize_t amount = pread(fd, output + completed, length - completed, position);
        if (amount < 0 && errno == EINTR) continue;
        if (amount <= 0) {
            if (error) *error = amount == 0
                ? "Unexpected end of Forge file"
                : "Forge read failed (errno " + std::to_string(errno) + ")";
            return false;
        }
        completed += static_cast<std::size_t>(amount);
    }
    return true;
}

std::string readName(const std::uint8_t* metadata) {
    constexpr std::size_t kNameOffset = 44;
    constexpr std::size_t kNameCapacity = 127;
    const auto* begin = metadata + kNameOffset;
    const auto* end = std::find(begin, begin + kNameCapacity, 0);
    std::string name(reinterpret_cast<const char*>(begin),
                     static_cast<std::size_t>(end - begin));
    for (char& character : name) {
        const auto value = static_cast<unsigned char>(character);
        if (value < 0x20U || value == 0x7FU) character = '?';
    }
    return name;
}

bool isRelevantName(const std::string& name) {
    return name == "ACE_Egypt" ||
           name.rfind("ACE_Egypt_MainGrid", 0) == 0 ||
           name.rfind("EGY_RUI_", 0) == 0;
}

} // namespace

bool inspectForgeV28(const int fd, const std::uint64_t fileSize,
                     ForgeV28Inspection* result, std::string* error) {
    if (result == nullptr || fd < 0) {
        if (error) *error = "Invalid Forge inspection arguments";
        return false;
    }
    *result = {};
    if (fileSize < 0x442U) {
        if (error) *error = "File is too small to contain an Origins Forge v28 index";
        return false;
    }

    std::uint8_t signatureAndVersion[13]{};
    if (!readExact(fd, 0, fileSize, 0, signatureAndVersion,
                   sizeof(signatureAndVersion), error)) return false;
    constexpr std::uint8_t kSignature[9] = {
        's', 'c', 'i', 'm', 'i', 't', 'a', 'r', 0
    };
    if (!std::equal(std::begin(kSignature), std::end(kSignature), signatureAndVersion)) {
        if (error) *error = "Missing Scimitar Forge signature";
        return false;
    }
    const std::uint32_t version = readU32(signatureAndVersion + 9);
    if (version != 28) {
        if (error) *error = "Unsupported Forge version " + std::to_string(version) +
                            "; this reader accepts only version 28";
        return false;
    }

    std::uint8_t indexHeader[28]{};
    if (!readExact(fd, 0, fileSize, kIndexHeaderOffset,
                   indexHeader, sizeof(indexHeader), error)) return false;
    const std::uint32_t totalFiles = readU32(indexHeader);
    if (totalFiles == 0 || totalFiles > kMaximumEntries) {
        if (error) *error = "Forge entry count is zero or exceeds the safety limit";
        return false;
    }

    std::uint8_t pointerBytes[4]{};
    if (!readExact(fd, 0, fileSize, kChunkPointerOffset,
                   pointerBytes, sizeof(pointerBytes), error)) return false;
    const std::uint32_t chunkDescriptorOffset = readU32(pointerBytes);

    std::uint8_t chunk[kChunkDescriptorSize]{};
    if (!readExact(fd, 0, fileSize, chunkDescriptorOffset,
                   chunk, sizeof(chunk), error)) return false;

    const std::uint32_t chunkFiles = readU32(chunk);
    const std::uint64_t chunkStart = readU64(chunk + 8);
    const std::uint64_t chunkNext = readU64(chunk + 16);
    const std::uint32_t metadataOffset = readU32(chunk + 32);
    const std::uint32_t dataBoundary = readU32(chunk + 40);

    if (chunkFiles != totalFiles) {
        if (error) *error = "Multi-chunk or inconsistent Forge index is not supported";
        return false;
    }
    if (chunkNext != kNoNextChunk) {
        if (error) *error = "Forge index contains an unsupported chunk chain";
        return false;
    }

    std::uint64_t offsetTableBytes = 0;
    std::uint64_t metadataTableBytes = 0;
    std::uint64_t offsetTableEnd = 0;
    std::uint64_t metadataTableEnd = 0;
    if (!checkedMultiply(chunkFiles, kOffsetRecordSize, &offsetTableBytes) ||
        !checkedMultiply(chunkFiles, kMetadataRecordSize, &metadataTableBytes) ||
        !checkedAdd(chunkStart, offsetTableBytes, &offsetTableEnd) ||
        !checkedAdd(metadataOffset, metadataTableBytes, &metadataTableEnd)) {
        if (error) *error = "Forge index table size overflow";
        return false;
    }
    if (chunkStart < 0x442U || offsetTableEnd > metadataOffset ||
        metadataTableEnd > dataBoundary || dataBoundary > fileSize) {
        if (error) *error = "Forge v28 index tables overlap or exceed the archive boundary";
        return false;
    }
    if (offsetTableBytes > std::numeric_limits<std::size_t>::max() ||
        metadataTableBytes > std::numeric_limits<std::size_t>::max()) {
        if (error) *error = "Forge index is too large for this process";
        return false;
    }

    std::vector<std::uint8_t> offsets(static_cast<std::size_t>(offsetTableBytes));
    std::vector<std::uint8_t> metadata(static_cast<std::size_t>(metadataTableBytes));
    if (!readExact(fd, 0, fileSize, chunkStart, offsets.data(), offsets.size(), error) ||
        !readExact(fd, 0, fileSize, metadataOffset, metadata.data(), metadata.size(), error)) {
        return false;
    }

    result->version = version;
    result->entryCount = totalFiles;
    result->dataBoundary = dataBoundary;
    for (std::uint32_t index = 0; index < totalFiles; ++index) {
        const std::uint8_t* offsetRecord =
            offsets.data() + static_cast<std::size_t>(index) * kOffsetRecordSize;
        const std::uint8_t* metadataRecord =
            metadata.data() + static_cast<std::size_t>(index) * kMetadataRecordSize;

        const std::uint64_t resourceOffset = readU64(offsetRecord);
        const std::uint64_t resourceId = readU64(offsetRecord + 8);
        const std::uint32_t storedSize = readU32(offsetRecord + 16);
        const std::uint32_t metadataSize = readU32(metadataRecord);
        const std::uint32_t metadataField40 = readU32(metadataRecord + 40);
        const std::string name = readName(metadataRecord);

        if (storedSize != metadataSize) {
            if (error) *error = "Forge entry " + std::to_string(index) +
                                " has inconsistent index and metadata sizes";
            return false;
        }
        if (resourceOffset > fileSize ||
            static_cast<std::uint64_t>(storedSize) > fileSize - resourceOffset) {
            if (error) *error = "Forge entry " + std::to_string(index) +
                                " points outside the archive";
            return false;
        }

        if (name == "ACE_Egypt") {
            result->hasAceEgypt = true;
            result->aceEgypt = {index, resourceId, resourceOffset,
                                storedSize, metadataField40, name};
        } else if (name == "EGY_RUI_Block_Stone_02A") {
            result->hasStoneMesh = true;
            result->stoneMesh = {index, resourceId, resourceOffset,
                                 storedSize, metadataField40, name};
        } else if (name == "EGY_RUI_Block_Stone_02A_LOD0") {
            result->hasStoneMeshLod0 = true;
            result->stoneMeshLod0 = {index, resourceId, resourceOffset,
                                     storedSize, metadataField40, name};
        }
        if (result->relevantEntries.size() < kMaximumRelevantEntries &&
            isRelevantName(name)) {
            result->relevantEntries.push_back(
                {index, resourceId, resourceOffset, storedSize, metadataField40, name});
        }
    }

    if (!result->hasAceEgypt) {
        if (error) *error = "Forge v28 index parsed, but no exact ACE_Egypt entry was found";
        return false;
    }
    return true;
}

} // namespace siwadroid::assets

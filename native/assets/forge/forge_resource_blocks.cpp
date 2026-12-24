#include "assets/forge/forge_resource_blocks.h"

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include <sys/types.h>
#include <unistd.h>

namespace siwadroid::assets {
namespace {

constexpr std::array<std::uint8_t, 8> kResourceMagic{
    0x33, 0xAA, 0xFB, 0x57, 0x99, 0xFA, 0x04, 0x10
};
constexpr std::size_t kHeaderSize = 31;
constexpr std::uint32_t kMaximumBlocks = 4096;

std::uint16_t readU16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[1]) << 8U);
}

std::uint32_t readU32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

bool readExact(int fd, std::uint64_t fileSize, std::uint64_t offset,
               void* destination, std::size_t length, std::string* error) {
    if (destination == nullptr || offset > fileSize ||
        static_cast<std::uint64_t>(length) > fileSize - offset) {
        if (error) *error = "Resource-block read is outside the file bounds";
        return false;
    }
    if (offset > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max()) ||
        static_cast<std::uint64_t>(length) >
            static_cast<std::uint64_t>(std::numeric_limits<off_t>::max()) - offset) {
        if (error) *error = "Resource-block offset exceeds the platform file-offset range";
        return false;
    }

    auto* output = static_cast<std::uint8_t*>(destination);
    std::size_t completed = 0;
    while (completed < length) {
        const ssize_t amount = pread(fd, output + completed, length - completed,
                                     static_cast<off_t>(offset + completed));
        if (amount < 0 && errno == EINTR) continue;
        if (amount <= 0) {
            if (error) *error = amount == 0
                ? "Unexpected end of file inside a resource block"
                : "Resource-block read failed (errno " + std::to_string(errno) + ")";
            return false;
        }
        completed += static_cast<std::size_t>(amount);
    }
    return true;
}

std::string classifyPayload(const std::uint32_t decodedSize,
                            const std::uint32_t storedSize,
                            const std::uint8_t marker0,
                            const std::uint8_t marker1) {
    if (decodedSize == storedSize) return "equal-size (raw candidate)";
    if ((marker0 == 0x8CU || marker0 == 0x0CU) &&
        (marker1 == 6U || marker1 == 10U || marker1 == 12U ||
         marker1 == 5U || marker1 == 11U)) {
        switch (marker1) {
            case 6U: return "Oodle codec type 6 (Kraken)";
            case 10U: return "Oodle codec type 10 (Mermaid/Selkie)";
            case 12U: return "Oodle codec type 12 (Leviathan)";
            case 5U: return "Oodle codec type 5 (LZNA)";
            case 11U: return "Oodle codec type 11 (BitKnit)";
            default: break;
        }
    }
    return "compressed or unknown payload";
}

} // namespace

bool inspectForgeResourceBlocks(const int fd, const std::uint64_t fileSize,
                                const std::uint64_t resourceOffset,
                                const std::uint64_t resourceSize,
                                ForgeResourceBlockChain* result,
                                std::string* error) {
    if (result == nullptr || fd < 0) {
        if (error) *error = "Invalid resource-block inspection arguments";
        return false;
    }
    *result = {};
    if (resourceSize == 0 || resourceOffset > fileSize ||
        resourceSize > fileSize - resourceOffset) {
        if (error) *error = "Selected Forge resource range is empty or outside the archive";
        return false;
    }

    const std::uint64_t resourceEnd = resourceOffset + resourceSize;
    std::uint64_t cursor = resourceOffset;
    while (cursor < resourceEnd) {
        if (result->blocks.size() >= kMaximumBlocks) {
            if (error) *error = "Resource contains more than the block-count safety limit";
            return false;
        }
        const std::uint64_t remaining = resourceEnd - cursor;
        if (remaining < kHeaderSize) {
            if (error) *error = "Trailing bytes are too short for a v2 resource-block header";
            return false;
        }

        std::array<std::uint8_t, kHeaderSize> header{};
        if (!readExact(fd, fileSize, cursor, header.data(), header.size(), error)) return false;
        for (std::size_t i = 0; i < kResourceMagic.size(); ++i) {
            if (header[i] != kResourceMagic[i]) {
                if (error) *error = "Resource block at archive offset " +
                    std::to_string(cursor) + " has an unknown magic signature";
                return false;
            }
        }

        const std::uint16_t version = readU16(header.data() + 8);
        if (version != 2) {
            if (error) *error = "Unsupported resource-block version " +
                                std::to_string(version);
            return false;
        }

        const std::uint32_t decodedSize = readU32(header.data() + 19);
        const std::uint32_t storedSize = readU32(header.data() + 23);
        const std::uint32_t checksumField = readU32(header.data() + 27);
        const std::uint64_t payloadOffset = cursor + kHeaderSize;
        if (static_cast<std::uint64_t>(storedSize) > remaining - kHeaderSize) {
            if (error) *error = "Resource-block payload length exceeds its enclosing resource";
            return false;
        }

        std::uint8_t marker0 = 0;
        std::uint8_t marker1 = 0;
        if (storedSize >= 2) {
            std::uint8_t markers[2]{};
            if (!readExact(fd, fileSize, payloadOffset, markers, sizeof(markers), error)) {
                return false;
            }
            marker0 = markers[0];
            marker1 = markers[1];
        }

        ForgeResourceBlock block{};
        block.headerOffset = cursor;
        block.version = version;
        block.flags = header[10];
        block.decodedSize = decodedSize;
        block.storedSize = storedSize;
        block.checksumField = checksumField;
        block.payloadMarker0 = marker0;
        block.payloadMarker1 = marker1;
        block.payloadKind = classifyPayload(
            decodedSize, storedSize, marker0, marker1);
        result->blocks.push_back(std::move(block));

        if (decodedSize > std::numeric_limits<std::uint64_t>::max() -
                              result->totalDecodedBytes ||
            storedSize > std::numeric_limits<std::uint64_t>::max() -
                             result->totalStoredBytes) {
            if (error) *error = "Resource block size totals overflow";
            return false;
        }
        result->totalDecodedBytes += decodedSize;
        result->totalStoredBytes += storedSize;
        cursor = payloadOffset + storedSize;
    }

    if (cursor != resourceEnd) {
        if (error) *error = "Resource block chain does not end at the indexed resource boundary";
        return false;
    }
    result->blockCount = static_cast<std::uint32_t>(result->blocks.size());
    return true;
}

} // namespace siwadroid::assets

#include "assets/forge/forge_compression_stream.h"

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <sys/types.h>
#include <unistd.h>

namespace siwadroid::assets {
namespace {
constexpr std::array<std::uint8_t, 8> kMagic{
    0x33, 0xAA, 0xFB, 0x57, 0x99, 0xFA, 0x04, 0x10
};
constexpr std::uint32_t kChunkedFlag = 0x80000000U;
constexpr std::uint32_t kMaximumChunks = 200000;
constexpr std::uint32_t kMaximumSections = 4096;
constexpr std::uint64_t kSectionFixedHeaderSize = 19;
constexpr std::uint64_t kChunkTableEntrySize = 8;
constexpr std::uint64_t kChunkTrailerSize = 4;

std::uint16_t u16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[1]) << 8U);
}
std::uint32_t u32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}
bool add(std::uint64_t a, std::uint64_t b, std::uint64_t* out) {
    if (out == nullptr || b > std::numeric_limits<std::uint64_t>::max() - a) return false;
    *out = a + b;
    return true;
}
bool multiply(std::uint64_t a, std::uint64_t b, std::uint64_t* out) {
    if (out == nullptr || (a != 0 && b > std::numeric_limits<std::uint64_t>::max() / a)) return false;
    *out = a * b;
    return true;
}
bool readExact(int fd, std::uint64_t fileSize, std::uint64_t offset,
               void* output, std::size_t size, std::string* error) {
    if (output == nullptr || offset > fileSize ||
        static_cast<std::uint64_t>(size) > fileSize - offset ||
        offset > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max()) ||
        static_cast<std::uint64_t>(size) >
            static_cast<std::uint64_t>(std::numeric_limits<off_t>::max()) - offset) {
        if (error) *error = "Compression-section read exceeds file bounds";
        return false;
    }
    auto* bytes = static_cast<std::uint8_t*>(output);
    std::size_t done = 0;
    while (done < size) {
        const ssize_t n = pread(fd, bytes + done, size - done,
                                static_cast<off_t>(offset + done));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            if (error) *error = n == 0 ? "Unexpected EOF in compression section"
                                       : "Compression-section read failed";
            return false;
        }
        done += static_cast<std::size_t>(n);
    }
    return true;
}
} // namespace

bool inspectForgeCompressionStream(const int fd, const std::uint64_t fileSize,
                                   const std::uint64_t offset,
                                   const std::uint64_t length,
                                   ForgeCompressionStream* result,
                                   std::string* error) {
    if (result == nullptr || fd < 0) {
        if (error) *error = "Invalid compression-stream arguments";
        return false;
    }
    *result = {};
    if (length == 0 || offset > fileSize || length > fileSize - offset) {
        if (error) *error = "Compression stream is empty or outside the archive";
        return false;
    }

    const std::uint64_t end = offset + length;
    std::uint64_t cursor = offset;
    while (cursor < end) {
        if (result->sections.size() >= kMaximumSections) {
            if (error) *error = "Compression stream exceeds the section-count safety limit";
            return false;
        }
        if (end - cursor < kSectionFixedHeaderSize) {
            if (error) *error = "Trailing bytes are shorter than a compression-section header";
            return false;
        }

        std::array<std::uint8_t, 19> fixed{};
        if (!readExact(fd, fileSize, cursor, fixed.data(), fixed.size(), error)) return false;
        for (std::size_t i = 0; i < kMagic.size(); ++i) {
            if (fixed[i] != kMagic[i]) {
                if (error) *error = "Compression-section magic mismatch at offset " +
                                    std::to_string(cursor);
                return false;
            }
        }

        const std::uint16_t version = u16(fixed.data() + 8);
        const std::uint8_t codec = fixed[10];
        const std::uint32_t readBufferRaw = u32(fixed.data() + 11);
        const std::uint32_t readBufferSize = readBufferRaw & ~kChunkedFlag;
        const bool chunked = (readBufferRaw & kChunkedFlag) != 0;
        const std::uint32_t count = u32(fixed.data() + 15);
        if (version < 2) {
            if (error) *error = "Only Origins-era compression-section versions >= 2 are supported";
            return false;
        }
        if (!chunked || readBufferSize == 0 || count == 0 || count > kMaximumChunks) {
            if (error) *error = "Invalid chunk flag, read-buffer size or chunk count";
            return false;
        }
        if (codec != 8) {
            if (error) *error = "Unsupported compression codec " + std::to_string(codec) +
                                "; this parser currently accepts Kraken (8) only";
            return false;
        }

        std::uint64_t tableBytes = 0;
        std::uint64_t tableEnd = 0;
        if (!multiply(count, kChunkTableEntrySize, &tableBytes) ||
            !add(cursor + kSectionFixedHeaderSize, tableBytes, &tableEnd) ||
            tableEnd > end) {
            if (error) *error = "Compression chunk table exceeds the enclosing resource";
            return false;
        }

        std::vector<std::uint8_t> table(static_cast<std::size_t>(tableBytes));
        if (!readExact(fd, fileSize, cursor + kSectionFixedHeaderSize,
                       table.data(), table.size(), error)) return false;

        ForgeCompressionSection section{};
        section.offset = cursor;
        section.formatVersion = version;
        section.codec = codec;
        section.readBufferSize = readBufferSize;
        section.blockCount = count;
        section.chunks.reserve(count);
        std::uint64_t payloadCursor = tableEnd;

        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint8_t* entry =
                table.data() + static_cast<std::size_t>(i) * kChunkTableEntrySize;
            const std::uint32_t decoded = u32(entry);
            const std::uint32_t compressed = u32(entry + 4);
            if (decoded == 0 || decoded > readBufferSize || compressed == 0) {
                if (error) *error = "Chunk has zero size or exceeds the declared read buffer";
                return false;
            }
            std::uint64_t chunkOnDisk = 0;
            std::uint64_t chunkEnd = 0;
            if (!add(compressed, kChunkTrailerSize, &chunkOnDisk) ||
                !add(payloadCursor, chunkOnDisk, &chunkEnd) || chunkEnd > end) {
                if (error) *error = "Compressed chunk and four-byte trailer exceed the resource";
                return false;
            }
            std::array<std::uint8_t, 4> trailerBytes{};
            if (!readExact(fd, fileSize, payloadCursor + compressed,
                           trailerBytes.data(), trailerBytes.size(), error)) return false;
            const std::uint32_t trailer = u32(trailerBytes.data());
            section.chunks.push_back({decoded, compressed, trailer, payloadCursor});
            if (!add(section.decodedBytes, decoded, &section.decodedBytes) ||
                !add(section.compressedBytes, compressed, &section.compressedBytes)) {
                if (error) *error = "Compression-section byte totals overflow";
                return false;
            }
            payloadCursor = chunkEnd;
        }

        section.endOffset = payloadCursor;
        result->sections.push_back(std::move(section));
        if (!add(result->decodedBytes, result->sections.back().decodedBytes,
                 &result->decodedBytes) ||
            !add(result->compressedBytes, result->sections.back().compressedBytes,
                 &result->compressedBytes)) {
            if (error) *error = "Compression-stream byte totals overflow";
            return false;
        }
        cursor = payloadCursor;
        if (cursor < end) {
            if (end - cursor < kMagic.size()) {
                if (error) *error = "Unmapped bytes remain after the final compression section";
                return false;
            }
            std::array<std::uint8_t, 8> nextMagic{};
            if (!readExact(fd, fileSize, cursor, nextMagic.data(), nextMagic.size(), error)) return false;
            if (nextMagic != kMagic) {
                if (error) *error = "Unexpected bytes between concatenated compression sections";
                return false;
            }
        }
    }

    if (cursor != end) {
        if (error) *error = "Compression sections do not end at the indexed resource boundary";
        return false;
    }
    result->endOffset = cursor;
    return !result->sections.empty();
}

} // namespace siwadroid::assets

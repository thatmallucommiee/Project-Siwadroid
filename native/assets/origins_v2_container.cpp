#include "origins_v2_container.h"

#include <algorithm>
#include <string>
#include <utility>

namespace siwadroid::origins {
namespace {

constexpr std::array<std::uint8_t, 8> kMarker{
    0x33U, 0xaaU, 0xfbU, 0x57U, 0x99U, 0xfaU, 0x04U, 0x10U
};
constexpr std::size_t kHeaderBytes = 19U;
constexpr std::uint32_t kMaxChunksPerContainer = 65'536U;
constexpr std::size_t kMaxContainers = 32U;
constexpr std::uint32_t kMaxStoredChunkBytes = 16U * 1024U * 1024U;
constexpr std::uint32_t kMaxDecodedChunkBytes = 256U * 1024U * 1024U;
constexpr std::uint64_t kMaxTotalDecodedBytes = 1024ULL * 1024ULL * 1024ULL;

bool canRead(std::span<const std::uint8_t> bytes, std::size_t offset, std::size_t count) {
    return offset <= bytes.size() && count <= bytes.size() - offset;
}

std::uint16_t readU16(const std::uint8_t* data) {
    return static_cast<std::uint16_t>(data[0]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[1]) << 8U);
}

std::uint32_t readU24(const std::uint8_t* data) {
    return static_cast<std::uint32_t>(data[0]) |
           (static_cast<std::uint32_t>(data[1]) << 8U) |
           (static_cast<std::uint32_t>(data[2]) << 16U);
}

std::uint32_t readU32(const std::uint8_t* data) {
    return static_cast<std::uint32_t>(data[0]) |
           (static_cast<std::uint32_t>(data[1]) << 8U) |
           (static_cast<std::uint32_t>(data[2]) << 16U) |
           (static_cast<std::uint32_t>(data[3]) << 24U);
}

CodecHint codecHintFor(std::uint8_t type) {
    // Reference mapping from public QuickBMS assassin_creed_raw.bms v0.1.4.
    // This is metadata only; this parser never invokes a codec.
    switch (type) {
        case 0U:
        case 1U: return CodecHint::Lzo1x;
        case 2U: return CodecHint::Lzo2a;
        case 3U: return CodecHint::Zstd;
        case 4U:
        case 7U:
        case 8U: return CodecHint::Oodle;
        case 5U: return CodecHint::Lzo1c;
        default: return CodecHint::Unknown;
    }
}

bool fail(std::string* error, const std::string& message) {
    if (error != nullptr) {
        *error = message;
    }
    return false;
}

} // namespace

bool parseOriginsV2Resource(
    std::span<const std::uint8_t> bytes,
    std::vector<ContainerRecord>* output,
    std::string* error
) {
    if (output == nullptr) {
        return fail(error, "Origins v2 output vector is null");
    }
    output->clear();
    if (bytes.empty()) {
        return fail(error, "Origins v2 resource is empty");
    }

    std::vector<ContainerRecord> parsed;
    std::size_t cursor = 0U;
    std::uint64_t totalDecoded = 0U;

    while (cursor < bytes.size()) {
        if (parsed.size() >= kMaxContainers) {
            return fail(error, "Origins v2 resource exceeds container-count limit");
        }
        if (!canRead(bytes, cursor, kMarker.size()) ||
            !std::equal(kMarker.begin(), kMarker.end(),
                        bytes.begin() + static_cast<std::ptrdiff_t>(cursor))) {
            return fail(error, "Origins v2 wrapper marker is missing at expected boundary");
        }
        if (!canRead(bytes, cursor, kHeaderBytes)) {
            return fail(error, "Origins v2 header is truncated");
        }

        ContainerRecord container;
        container.headerOffset = cursor;
        container.version = readU16(bytes.data() + cursor + 8U);
        container.codecTypeByte = bytes[cursor + 10U];
        container.codecHint = codecHintFor(container.codecTypeByte);
        container.minSizeField = readU16(bytes.data() + cursor + 11U);
        container.maxSizeField = readU16(bytes.data() + cursor + 13U);

        if (container.version != 2U) {
            return fail(error, "unsupported Origins resource wrapper version");
        }

        // The observed v2 header stores a little-endian u32 chunk count at +15.
        container.chunkCount = readU32(bytes.data() + cursor + 15U);
        if (container.chunkCount == 0U ||
            container.chunkCount > kMaxChunksPerContainer) {
            return fail(error, "Origins v2 chunk count is outside supported bounds");
        }

        container.tableOffset = cursor + kHeaderBytes;
        const std::size_t remaining = bytes.size() - container.tableOffset;
        if (container.chunkCount > remaining / 8U) {
            return fail(error, "Origins v2 chunk table exceeds resource bounds");
        }
        container.tableEndOffset =
            container.tableOffset + static_cast<std::size_t>(container.chunkCount) * 8U;

        container.chunks.reserve(container.chunkCount);
        std::size_t tableCursor = container.tableOffset;
        for (std::uint32_t index = 0U; index < container.chunkCount; ++index) {
            // Observed table row: [raw byte][u24 LE decoded]
            //                    [raw byte][u24 LE stored].
            // Keep the prefix bytes opaque until their meaning is established.
            ChunkRecord chunk;
            chunk.decodedSizePrefixByte = bytes[tableCursor];
            chunk.decodedSize = readU24(bytes.data() + tableCursor + 1U);
            chunk.storedSizePrefixByte = bytes[tableCursor + 4U];
            chunk.storedSize = readU24(bytes.data() + tableCursor + 5U);
            tableCursor += 8U;

            if (chunk.decodedSize > kMaxDecodedChunkBytes ||
                chunk.storedSize > kMaxStoredChunkBytes) {
                return fail(error, "Origins v2 chunk size exceeds safety bounds");
            }
            if (totalDecoded > kMaxTotalDecodedBytes - chunk.decodedSize) {
                return fail(error, "Origins v2 total decoded size exceeds safety bound");
            }
            totalDecoded += chunk.decodedSize;
            container.chunks.push_back(chunk);
        }

        std::size_t dataCursor = container.tableEndOffset;
        for (ChunkRecord& chunk : container.chunks) {
            if (!canRead(bytes, dataCursor, chunk.checksumFieldRaw.size())) {
                return fail(error, "Origins v2 chunk prefix is truncated");
            }
            std::copy_n(
                bytes.begin() + static_cast<std::ptrdiff_t>(dataCursor),
                chunk.checksumFieldRaw.size(),
                chunk.checksumFieldRaw.begin()
            );
            dataCursor += chunk.checksumFieldRaw.size();

            if (!canRead(bytes, dataCursor, chunk.storedSize)) {
                return fail(error, "Origins v2 stored chunk exceeds resource bounds");
            }
            chunk.dataOffset = dataCursor;
            chunk.dataEndOffset = dataCursor + chunk.storedSize;
            dataCursor = chunk.dataEndOffset;
        }

        if (dataCursor <= cursor) {
            return fail(error, "Origins v2 parser made no forward progress");
        }
        container.endOffset = dataCursor;
        parsed.push_back(std::move(container));
        cursor = dataCursor;
    }

    if (cursor != bytes.size() || parsed.empty()) {
        return fail(error, "Origins v2 resource was not consumed exactly");
    }
    *output = std::move(parsed);
    if (error != nullptr) {
        error->clear();
    }
    return true;
}

} // namespace siwadroid::origins

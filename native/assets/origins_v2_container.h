#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace siwadroid::origins {

enum class CodecHint : std::uint8_t {
    Unknown,
    Lzo1x,
    Lzo2a,
    Zstd,
    Oodle,
    Lzo1c,
};

struct ChunkRecord {
    std::uint32_t decodedSize{};
    std::uint32_t storedSize{};
    std::array<std::uint8_t, 4> checksumFieldRaw{};
    std::size_t dataOffset{};
    std::size_t dataEndOffset{};
};

struct ContainerRecord {
    std::size_t headerOffset{};
    std::uint16_t version{};
    std::uint8_t codecTypeByte{};
    CodecHint codecHint{CodecHint::Unknown};
    std::uint16_t minSizeField{};
    std::uint16_t maxSizeField{};
    std::uint32_t chunkCount{};
    std::size_t tableOffset{};
    std::size_t tableEndOffset{};
    std::size_t endOffset{};
    std::vector<ChunkRecord> chunks;
};

// Parses the observed contiguous Origins v2 wrapper chain. All chunk data
// offsets refer to the caller-owned input bytes. No data is copied or decoded.
bool parseOriginsV2Resource(
    std::span<const std::uint8_t> bytes,
    std::vector<ContainerRecord>* output,
    std::string* error
);

bool decodeOriginsV2Chunk(
    std::span<const std::uint8_t> bytes,
    const ContainerRecord& container,
    std::size_t chunkIndex,
    std::vector<std::uint8_t>* output,
    std::string* error
);

} // namespace siwadroid::origins

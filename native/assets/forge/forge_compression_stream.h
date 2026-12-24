#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace siwadroid::assets {

struct ForgeCompressionChunk {
    std::uint32_t decodedSize{0};
    std::uint32_t compressedSize{0};
    std::uint32_t trailer{0};
    std::uint64_t payloadOffset{0};
};

struct ForgeCompressionSection {
    std::uint64_t offset{0};
    std::uint16_t formatVersion{0};
    std::uint8_t codec{0};
    std::uint32_t readBufferSize{0};
    std::uint32_t blockCount{0};
    std::uint64_t decodedBytes{0};
    std::uint64_t compressedBytes{0};
    std::uint64_t endOffset{0};
    std::vector<ForgeCompressionChunk> chunks;
};

struct ForgeCompressionStream {
    std::vector<ForgeCompressionSection> sections;
    std::uint64_t decodedBytes{0};
    std::uint64_t compressedBytes{0};
    std::uint64_t endOffset{0};
};

// Parses the Origins-era Anvil fastfile compression-section framing.
// This validates framing and chunk bounds only; it does not decompress Oodle.
bool inspectForgeCompressionStream(int fd, std::uint64_t fileSize,
                                   std::uint64_t offset, std::uint64_t length,
                                   ForgeCompressionStream* result,
                                   std::string* error);

} // namespace siwadroid::assets

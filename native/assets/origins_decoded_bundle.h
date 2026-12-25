#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace siwadroid::origins {

// One decoded chunk retained for geometry inspection. The bytes are the exact
// output of the raw-block copy or Oodle decoder; they are not assumed to be a mesh.
struct DecodedChunkRecord {
    std::string resourceName;
    std::uint32_t wrapperIndex{};
    std::uint32_t chunkIndex{};
    std::uint32_t codecType{};
    std::uint32_t storedSize{};
    std::uint32_t decodedSize{};
    std::vector<std::uint8_t> bytes;
};

// Serializes decoded resource chunks as a bounded, little-endian SDOD bundle.
// Layout: 16-byte header, then one 32-byte record header + UTF-8 name + payload
// per chunk. Returns false rather than writing a partial result on invalid input.
bool buildDecodedChunkBundle(
    const std::vector<DecodedChunkRecord>& chunks,
    std::vector<std::uint8_t>* output,
    std::string* error
);

} // namespace siwadroid::origins

#include "origins_v2_container.h"

#include <cstdint>
#include <string>
#include <utility>

extern "C" std::ptrdiff_t siwadroid_oodle_decode(
    const std::uint8_t*, std::size_t, std::uint8_t*, std::size_t
);

namespace siwadroid::origins {
bool decodeOriginsV2Chunk(
    std::span<const std::uint8_t> bytes,
    const ContainerRecord& container,
    std::size_t chunkIndex,
    std::vector<std::uint8_t>* output,
    std::string* error
) {
    const auto fail = [error](const char* message) {
        if (error != nullptr) *error = message;
        return false;
    };
    if (output == nullptr) return fail("Origins decoded output is null");
    output->clear();
    if (container.codecTypeByte != 8U) return fail("Unsupported Origins codec type");
    if (chunkIndex >= container.chunks.size()) return fail("Origins chunk index is invalid");

    const ChunkRecord& chunk = container.chunks[chunkIndex];
    if (chunk.dataOffset > bytes.size() || chunk.storedSize > bytes.size() - chunk.dataOffset ||
        chunk.decodedSize == 0U || chunk.decodedSize > 256U * 1024U * 1024U) {
        return fail("Origins chunk bounds are invalid");
    }

    const auto begin = bytes.begin() + static_cast<std::ptrdiff_t>(chunk.dataOffset);

    // In the four verified Egypt LOD samples, the first wrapper contains a
    // raw block: storedSize == decodedSize and its payload does not have the
    // Oodle Mermaid stream marker. Preserve those bytes verbatim instead of
    // incorrectly passing them to the Oodle decoder.
    if (chunk.storedSize == chunk.decodedSize) {
        output->assign(begin, begin + static_cast<std::ptrdiff_t>(chunk.storedSize));
        if (error != nullptr) error->clear();
        return true;
    }

    const auto* compressed = bytes.data() + chunk.dataOffset;
    if (chunk.storedSize < 2U || compressed[0] != 0x8cU ||
        (compressed[1] & 0x0fU) != 0x0aU) {
        return fail("Expected Oodle Mermaid block header 8c 0a");
    }

    std::vector<std::uint8_t> decoded(chunk.decodedSize);
    const std::ptrdiff_t written = siwadroid_oodle_decode(
        compressed, chunk.storedSize, decoded.data(), decoded.size()
    );
    if (written < 0 || static_cast<std::size_t>(written) != decoded.size()) {
        return fail("Oodle block decode failed or returned the wrong output size");
    }
    *output = std::move(decoded);
    if (error != nullptr) error->clear();
    return true;
}
} // namespace siwadroid::origins

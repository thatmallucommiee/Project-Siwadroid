#include "origins_v2_container.h"

#include <cstdint>
#include <limits>
#include <string>
#include <utility>

extern "C" std::ptrdiff_t siwadroid_oodle_decode(
    const std::uint8_t*, std::size_t, std::uint8_t*, std::size_t
);

namespace siwadroid::origins {
namespace {
constexpr std::size_t kMaxDecodedResourceBytes = 512U * 1024U * 1024U;

bool fail(std::string* error, const char* message) {
    if (error != nullptr) *error = message;
    return false;
}
}

bool decodeOriginsV2Chunk(
    std::span<const std::uint8_t> bytes,
    const ContainerRecord& container,
    std::size_t chunkIndex,
    std::vector<std::uint8_t>* output,
    std::string* error
) {
    if (output == nullptr) return fail(error, "Origins decoded output is null");
    output->clear();
    if (container.codecTypeByte != 8U) {
        return fail(error, "Unsupported Origins codec type");
    }
    if (chunkIndex >= container.chunks.size()) {
        return fail(error, "Origins chunk index is invalid");
    }

    const ChunkRecord& chunk = container.chunks[chunkIndex];
    if (chunk.dataOffset > bytes.size() ||
        chunk.storedSize > bytes.size() - chunk.dataOffset ||
        chunk.decodedSize == 0U ||
        chunk.decodedSize > 256U * 1024U * 1024U) {
        return fail(error, "Origins chunk bounds are invalid");
    }

    const auto stored = bytes.subspan(chunk.dataOffset, chunk.storedSize);
    const bool isMermaid = stored.size() >= 2U &&
        stored[0] == 0x8cU && (stored[1] & 0x0fU) == 0x0aU;

    // The observed Egypt LOD resources begin with a small 30/44-byte
    // equal-sized raw chunk, followed by the larger 8c 0a Mermaid stream.
    // Do not send that raw prefix through Oodle.
    if (!isMermaid) {
        if (chunk.storedSize != chunk.decodedSize) {
            return fail(error, "Non-Mermaid Origins chunk has unequal stored and decoded sizes");
        }
        output->assign(stored.begin(), stored.end());
        if (error != nullptr) error->clear();
        return true;
    }

    std::vector<std::uint8_t> decoded(chunk.decodedSize);
    const std::ptrdiff_t written = siwadroid_oodle_decode(
        stored.data(), stored.size(), decoded.data(), decoded.size()
    );
    if (written < 0 || static_cast<std::size_t>(written) != decoded.size()) {
        return fail(error, "Oodle block decode failed or returned the wrong output size");
    }

    *output = std::move(decoded);
    if (error != nullptr) error->clear();
    return true;
}

bool decodeOriginsV2Resource(
    std::span<const std::uint8_t> bytes,
    std::vector<std::uint8_t>* output,
    std::string* error
) {
    if (output == nullptr) return fail(error, "Origins resource output is null");
    output->clear();

    std::vector<ContainerRecord> containers;
    if (!parseOriginsV2Resource(bytes, &containers, error)) return false;

    std::uint64_t totalDecoded = 0U;
    for (const ContainerRecord& container : containers) {
        for (const ChunkRecord& chunk : container.chunks) {
            if (chunk.decodedSize > kMaxDecodedResourceBytes ||
                totalDecoded > kMaxDecodedResourceBytes - chunk.decodedSize) {
                return fail(error, "Origins decoded resource exceeds 512 MiB limit");
            }
            totalDecoded += chunk.decodedSize;
        }
    }

    output->reserve(static_cast<std::size_t>(totalDecoded));
    std::vector<std::uint8_t> decodedChunk;
    for (const ContainerRecord& container : containers) {
        for (std::size_t index = 0U; index < container.chunks.size(); ++index) {
            if (!decodeOriginsV2Chunk(bytes, container, index, &decodedChunk, error)) {
                output->clear();
                return false;
            }
            if (decodedChunk.size() > kMaxDecodedResourceBytes - output->size()) {
                output->clear();
                return fail(error, "Origins decoded resource exceeds 512 MiB limit");
            }
            output->insert(output->end(), decodedChunk.begin(), decodedChunk.end());
        }
    }

    if (output->size() != totalDecoded) {
        output->clear();
        return fail(error, "Origins decoded resource size does not match its chunk tables");
    }
    if (error != nullptr) error->clear();
    return true;
}
} // namespace siwadroid::origins

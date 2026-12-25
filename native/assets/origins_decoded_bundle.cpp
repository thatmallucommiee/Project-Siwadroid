#include "origins_decoded_bundle.h"

#include <limits>
#include <span>

namespace siwadroid::origins {
namespace {
constexpr std::size_t kHeaderBytes = 16U;
constexpr std::size_t kRecordBytes = 32U;
constexpr std::size_t kMaxChunks = 256U;
constexpr std::size_t kMaxNameBytes = 255U;
constexpr std::size_t kMaxChunkBytes = 64U * 1024U * 1024U;
constexpr std::size_t kMaxBundleBytes = 256U * 1024U * 1024U;

bool fail(std::string* error, const char* message) {
    if (error != nullptr) *error = message;
    return false;
}

void appendU16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value));
    out.push_back(static_cast<std::uint8_t>(value >> 8U));
}
void appendU32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32U; shift += 8U)
        out.push_back(static_cast<std::uint8_t>(value >> shift));
}
void appendU64(std::vector<std::uint8_t>& out, std::uint64_t value) {
    for (unsigned shift = 0; shift < 64U; shift += 8U)
        out.push_back(static_cast<std::uint8_t>(value >> shift));
}
std::uint64_t fnv1a64(std::span<const std::uint8_t> bytes) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (const std::uint8_t byte : bytes) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    }
    return hash;
}
} // namespace

bool buildDecodedChunkBundle(
    const std::vector<DecodedChunkRecord>& chunks,
    std::vector<std::uint8_t>* output,
    std::string* error
) {
    if (output == nullptr) return fail(error, "Decoded bundle output is null");
    output->clear();
    if (chunks.empty()) return fail(error, "No decoded Origins chunks are available");
    if (chunks.size() > kMaxChunks) return fail(error, "Decoded bundle exceeds the chunk-count limit");

    std::size_t total = kHeaderBytes;
    for (const auto& chunk : chunks) {
        if (chunk.resourceName.empty() || chunk.resourceName.size() > kMaxNameBytes)
            return fail(error, "Decoded resource name is empty or too long");
        if (chunk.bytes.empty() || chunk.bytes.size() > kMaxChunkBytes ||
            chunk.bytes.size() != chunk.decodedSize)
            return fail(error, "Decoded chunk size is empty, oversized, or inconsistent");
        if (chunk.storedSize == 0U)
            return fail(error, "Stored chunk size is zero");
        if (total > kMaxBundleBytes - kRecordBytes ||
            chunk.resourceName.size() > kMaxBundleBytes - total - kRecordBytes ||
            chunk.bytes.size() > kMaxBundleBytes - total - kRecordBytes - chunk.resourceName.size())
            return fail(error, "Decoded bundle exceeds the total-size limit");
        total += kRecordBytes + chunk.resourceName.size() + chunk.bytes.size();
    }

    output->reserve(total);
    output->insert(output->end(), {'S', 'D', 'O', 'D'});
    appendU32(*output, 1U); // format version
    appendU32(*output, static_cast<std::uint32_t>(chunks.size()));
    appendU32(*output, 0U); // reserved
    for (const auto& chunk : chunks) {
        appendU16(*output, static_cast<std::uint16_t>(chunk.resourceName.size()));
        appendU16(*output, 0U); // reserved
        appendU32(*output, chunk.wrapperIndex);
        appendU32(*output, chunk.chunkIndex);
        appendU32(*output, chunk.codecType);
        appendU32(*output, chunk.storedSize);
        appendU32(*output, chunk.decodedSize);
        appendU64(*output, fnv1a64(chunk.bytes));
        output->insert(output->end(), chunk.resourceName.begin(), chunk.resourceName.end());
        output->insert(output->end(), chunk.bytes.begin(), chunk.bytes.end());
    }
    if (output->size() != total) {
        output->clear();
        return fail(error, "Decoded bundle size accounting mismatch");
    }
    if (error != nullptr) error->clear();
    return true;
}
} // namespace siwadroid::origins

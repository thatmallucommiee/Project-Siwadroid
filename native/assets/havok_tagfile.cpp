#include "havok_tagfile.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>

namespace siwadroid::havok {
namespace {
constexpr std::size_t kSectionHeaderBytes = 8;
constexpr std::uint32_t kMaxSections = 4096;
constexpr unsigned kMaxDepth = 8;

struct SectionView {
    std::size_t offset{};
    std::size_t size{};
    std::uint8_t flags{};
    std::array<char, 4> signature{};
    std::span<const std::uint8_t> payload;
};

bool fail(std::string* error, const char* message) {
    if (error) *error = message;
    return false;
}

std::uint32_t readBigEndianSize(const std::uint8_t* bytes) {
    return (static_cast<std::uint32_t>(bytes[0] & 0x3fU) << 24U) |
           (static_cast<std::uint32_t>(bytes[1]) << 16U) |
           (static_cast<std::uint32_t>(bytes[2]) << 8U) |
           static_cast<std::uint32_t>(bytes[3]);
}

bool readSection(std::span<const std::uint8_t> bytes, std::size_t offset,
                 SectionView* out, std::string* error) {
    if (!out) return fail(error, "Havok section output is null");
    if (offset > bytes.size() || bytes.size() - offset < kSectionHeaderBytes)
        return fail(error, "Havok section header is truncated");

    const std::uint8_t* header = bytes.data() + offset;
    const std::uint32_t size = readBigEndianSize(header);
    if (size < kSectionHeaderBytes)
        return fail(error, "Havok section size is smaller than its header");
    if (size > bytes.size() - offset)
        return fail(error, "Havok section exceeds its parent range");

    out->offset = offset;
    out->size = size;
    out->flags = static_cast<std::uint8_t>(header[0] >> 6U);
    std::copy_n(reinterpret_cast<const char*>(header + 4U), 4, out->signature.begin());
    out->payload = bytes.subspan(offset + kSectionHeaderBytes, size - kSectionHeaderBytes);
    return true;
}

void countSignature(const SectionView& section, TagfileInfo* info) {
    const auto is = [&section](const char* tag) {
        return std::memcmp(section.signature.data(), tag, 4) == 0;
    };
    if (is("TYPE") || is("TCRF")) ++info->typeSectionCount;
    if (is("DATA")) ++info->dataSectionCount;
    if (is("ITEM")) ++info->itemSectionCount;
    if (is("PTCH")) ++info->patchSectionCount;
    if (is("TSTR")) ++info->typeStringSectionCount;
    if (is("TBOD")) ++info->typeBodySectionCount;
}

bool walkSections(std::span<const std::uint8_t> bytes, unsigned depth,
                  TagfileInfo* info, std::uint32_t* seen,
                  unsigned* sdkVersionCount, std::string* error) {
    if (depth > kMaxDepth) return fail(error, "Havok section nesting exceeds safety limit");
    std::size_t cursor = 0;
    while (cursor < bytes.size()) {
        SectionView section{};
        if (!readSection(bytes, cursor, &section, error)) return false;
        if (*seen >= kMaxSections) return fail(error, "Havok section count exceeds safety limit");
        ++*seen;
        ++info->sectionCount;
        countSignature(section, info);

        if (std::memcmp(section.signature.data(), "SDKV", 4) == 0) {
            ++*sdkVersionCount;
            if (*sdkVersionCount > 1 || section.payload.size() != info->sdkVersion.size())
                return fail(error, "Havok SDKV section is duplicated or has an invalid size");
            std::copy(section.payload.begin(), section.payload.end(), info->sdkVersion.begin());
        }

        // A zero flag marks a container; nonzero flags mark a leaf.
        if (section.flags == 0) {
            if (!walkSections(section.payload, depth + 1, info, seen,
                              sdkVersionCount, error)) return false;
        }
        cursor += section.size;
    }
    if (cursor != bytes.size()) return fail(error, "Havok child sections do not consume their parent exactly");
    return true;
}

bool supportedSdk(const std::array<char, 8>& version) {
    return version == std::array<char, 8>{'2','0','1','5','0','1','0','0'} ||
           version == std::array<char, 8>{'2','0','1','6','0','2','0','0'} ||
           version == std::array<char, 8>{'2','0','1','8','0','1','0','0'};
}
} // namespace

bool inspectTagfile(std::span<const std::uint8_t> bytes,
                    TagfileInfo* output, std::string* error) {
    if (!output) return fail(error, "Havok tagfile output is null");
    *output = {};
    if (bytes.size() < kSectionHeaderBytes)
        return fail(error, "Havok tagfile is too small");

    SectionView root{};
    if (!readSection(bytes, 0, &root, error)) return false;
    if (root.size != bytes.size())
        return fail(error, "Havok tagfile must contain exactly one root section");
    if (std::memcmp(root.signature.data(), "TAG0", 4) != 0 || root.flags != 0)
        return fail(error, "Havok root must be a TAG0 container");

    std::uint32_t seen = 0;
    unsigned sdkVersionCount = 0;
    if (!walkSections(root.payload, 1, output, &seen, &sdkVersionCount, error)) {
        *output = {};
        return false;
    }
    output->sectionCount = seen + 1U;
    if (sdkVersionCount != 1)
        return fail(error, "Havok TAG0 file must contain exactly one SDKV section");
    if (output->typeSectionCount == 0 || output->dataSectionCount == 0 ||
        output->itemSectionCount == 0)
        return fail(error, "Havok TAG0 file is missing TYPE/TCRF, DATA, or INDX/ITEM sections");

    output->supportedSdkVersion = supportedSdk(output->sdkVersion);
    if (error) error->clear();
    return true;
}

} // namespace siwadroid::havok

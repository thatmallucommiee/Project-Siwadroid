#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace siwadroid::havok {

struct TagfileInfo {
    std::array<char, 8> sdkVersion{};
    std::uint32_t sectionCount{};
    std::uint32_t typeSectionCount{};
    std::uint32_t dataSectionCount{};
    std::uint32_t itemSectionCount{};
    std::uint32_t patchSectionCount{};
    std::uint32_t typeStringSectionCount{};
    std::uint32_t typeBodySectionCount{};
    bool supportedSdkVersion{};
};

bool inspectTagfile(std::span<const std::uint8_t> bytes,
                    TagfileInfo* output, std::string* error);

} // namespace siwadroid::havok

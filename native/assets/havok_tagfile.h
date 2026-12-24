#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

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

struct TagfileField {
    std::string name;
    std::uint64_t flags{};
    std::uint32_t offset{};
    std::uint32_t typeIndex{};
};

struct TagfileType {
    std::string name;
    std::uint32_t parent{};
    std::uint64_t flags{};
    std::uint64_t format{};
    std::uint32_t subtype{};
    std::uint32_t size{};
    std::uint32_t alignment{};
    bool hasFormat{};
    bool hasSubtype{};
    bool hasSize{};
    std::vector<TagfileField> fields;
};

struct TagfileItem {
    std::uint32_t typeIndex{};
    std::uint8_t kind{};
    std::uint32_t offset{};
    std::uint32_t count{};
};

struct TagfileLayout {
    TagfileInfo info;
    std::vector<TagfileType> types;
    std::vector<TagfileItem> items;
    std::size_t dataOffset{};
    std::size_t dataSize{};
};

bool inspectTagfile(std::span<const std::uint8_t> bytes,
                    TagfileInfo* output, std::string* error);

// Parses the in-file 2015.1/2016.2/2018.1 Havok type, item and data metadata.
// External TCRF compendia are intentionally rejected until a matching local
// compendium has been supplied. Game payload bytes remain caller-owned.
bool parseTagfileLayout(std::span<const std::uint8_t> bytes,
                        TagfileLayout* output, std::string* error);

// Looks up a field on a class or one of its parent classes.
bool findTagfileField(const TagfileLayout& layout, std::uint32_t typeIndex,
                      const std::string& name, TagfileField* output,
                      std::string* error);

} // namespace siwadroid::havok

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace siwadroid::origins {

// Random-access source; reads must fill the complete requested range.
using ForgeReadAt = bool (*)(void* context, std::uint64_t offset,
                             std::uint8_t* destination, std::size_t length);

struct ForgeV28Index {
    std::uint64_t fileSize{};
    std::uint64_t chunkDescriptorOffset{};
    std::uint64_t offsetTableOffset{};
    std::uint64_t metadataTableOffset{};
    std::uint64_t dataBoundary{};
    std::uint32_t entryCount{};
};

struct ForgeV28Entry {
    std::uint32_t index{};
    std::uint64_t resourceOffset{};
    std::uint64_t resourceId{};
    std::uint32_t storedSize{};
    std::uint64_t umac{};
    std::uint32_t metadataField40{};
    std::string name;
};

using ForgeV28EntryVisitor = bool (*)(void* context, const ForgeV28Entry& entry);

// Supports the observed single-chunk Scimitar/Origins Forge v28 index.
// Parsing is lazy and does not load or decode the archive payload.
bool parseOriginsForgeV28Index(std::uint64_t fileSize, ForgeReadAt readAt,
                               void* context, ForgeV28Index* output,
                               std::string* error);

bool readOriginsForgeV28Entry(const ForgeV28Index& index, ForgeReadAt readAt,
                              void* context, std::uint32_t entryIndex,
                              ForgeV28Entry* output, std::string* error);

// Visits the table in bounded 4,096-entry windows to avoid a random read per entry.
// Returning false from the visitor stops iteration successfully.
bool visitOriginsForgeV28Entries(const ForgeV28Index& index, ForgeReadAt readAt,
                                 void* readContext, ForgeV28EntryVisitor visitor,
                                 void* visitorContext, std::string* error);

bool findOriginsForgeV28Entry(const ForgeV28Index& index, ForgeReadAt readAt,
                              void* context, std::string_view exactName,
                              ForgeV28Entry* output, std::string* error);

// Reads one indexed resource only after validating its range and caller memory cap.
bool readOriginsForgeV28Resource(const ForgeV28Index& index,
                                 const ForgeV28Entry& entry,
                                 ForgeReadAt readAt, void* context,
                                 std::uint32_t maxBytes,
                                 std::vector<std::uint8_t>* output,
                                 std::string* error);

} // namespace siwadroid::origins

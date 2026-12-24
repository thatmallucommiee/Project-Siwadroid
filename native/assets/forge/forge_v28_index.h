#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace siwadroid::assets {

struct ForgeEntry {
    std::uint32_t index{0};
    std::uint64_t resourceId{0};
    std::uint64_t offset{0};
    std::uint32_t storedSize{0};
    std::uint32_t metadataField40{0};
    std::string name;
};

struct ForgeV28Inspection {
    std::uint32_t version{0};
    std::uint32_t entryCount{0};
    std::uint64_t dataBoundary{0};
    bool hasAceEgypt{false};
    ForgeEntry aceEgypt;
    bool hasStoneMesh{false};
    ForgeEntry stoneMesh;
    bool hasStoneMeshLod0{false};
    ForgeEntry stoneMeshLod0;
    std::vector<ForgeEntry> relevantEntries;
};

// Parses the observed single-chunk Assassin's Creed Origins Forge v28 index.
// The input descriptor remains owned by the caller. No resource payload is read.
bool inspectForgeV28(int fd, std::uint64_t fileSize,
                     ForgeV28Inspection* result, std::string* error);

} // namespace siwadroid::assets

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace siwadroid::assets {

struct ForgeResourceBlock {
    std::uint64_t headerOffset{0};
    std::uint16_t version{0};
    std::uint8_t flags{0};
    std::uint32_t decodedSize{0};
    std::uint32_t storedSize{0};
    std::uint32_t checksumField{0};
    std::uint8_t payloadMarker0{0};
    std::uint8_t payloadMarker1{0};
    std::string payloadKind;
};

struct ForgeResourceBlockChain {
    std::uint32_t blockCount{0};
    std::uint64_t totalDecodedBytes{0};
    std::uint64_t totalStoredBytes{0};
    std::vector<ForgeResourceBlock> blocks;
};

// Inspects the observed concatenated v2 resource-block wrapper. It reads only
// block headers and the first two bytes of each payload; it does not decode.
bool inspectForgeResourceBlocks(int fd, std::uint64_t fileSize,
                                std::uint64_t resourceOffset,
                                std::uint64_t resourceSize,
                                ForgeResourceBlockChain* result,
                                std::string* error);

} // namespace siwadroid::assets

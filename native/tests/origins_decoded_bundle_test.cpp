#include "origins_decoded_bundle.h"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

using siwadroid::origins::DecodedChunkRecord;
using siwadroid::origins::buildDecodedChunkBundle;

namespace {
bool check(bool condition, const char* label) {
    if (!condition) std::cerr << "FAIL: " << label << '\n';
    return condition;
}
std::uint32_t read32(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return static_cast<std::uint32_t>(bytes[offset]) |
        (static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U) |
        (static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U) |
        (static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U);
}
}
int main() {
    std::string error;
    std::vector<std::uint8_t> bundle;
    std::vector<DecodedChunkRecord> chunks{
        {"EGY_RUI_Block_Stone_02A_LOD0", 0U, 0U, 8U, 3U, 3U, {1U, 2U, 3U}},
        {"EGY_RUI_Block_Stone_02A_LOD1", 1U, 2U, 8U, 2U, 4U, {4U, 5U, 6U, 7U}}
    };
    if (!check(buildDecodedChunkBundle(chunks, &bundle, &error), "bundle builds")) return 1;
    if (!check(bundle.size() > 16U && bundle[0]=='S' && bundle[1]=='D' &&
               bundle[2]=='O' && bundle[3]=='D', "SDOD magic is written")) return 1;
    if (!check(read32(bundle, 4U)==1U && read32(bundle, 8U)==2U,
               "version and chunk count are written")) return 1;
    if (!check(bundle[16U]==28U && bundle[17U]==0U,
               "first resource name length is encoded little-endian")) return 1;

    const auto original = bundle;
    chunks[1].bytes.clear();
    if (!check(!buildDecodedChunkBundle(chunks, &bundle, &error),
               "empty decoded chunk is rejected")) return 1;
    if (!check(bundle.empty() && !error.empty(),
               "failed build clears output and returns an explanation")) return 1;

    chunks[1].bytes = {4U, 5U, 6U, 7U};
    chunks[1].decodedSize = 5U;
    if (!check(!buildDecodedChunkBundle(chunks, &bundle, &error),
               "declared/actual decoded-size mismatch is rejected")) return 1;
    if (!check(bundle.empty(), "size mismatch leaves no partial bundle")) return 1;

    chunks[1].decodedSize = 4U;
    chunks[0].resourceName.clear();
    if (!check(!buildDecodedChunkBundle(chunks, &bundle, &error),
               "empty resource name is rejected")) return 1;
    if (!check(original.size() > 16U, "original bundle fixture remains valid")) return 1;

    if (!check(!buildDecodedChunkBundle(chunks, nullptr, &error),
               "null output is rejected")) return 1;
    std::cout << "Origins decoded-chunk bundle tests passed.\n";
    return 0;
}

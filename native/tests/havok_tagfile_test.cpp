#include "havok_tagfile.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

using siwadroid::havok::TagfileInfo;
using siwadroid::havok::inspectTagfile;

namespace {
std::vector<std::uint8_t> section(const char* signature,
                                  const std::vector<std::uint8_t>& payload,
                                  std::uint8_t flags) {
    const std::uint32_t size = static_cast<std::uint32_t>(payload.size() + 8U);
    std::vector<std::uint8_t> out(8U + payload.size());
    out[0] = static_cast<std::uint8_t>(((flags & 0x03U) << 6U) | ((size >> 24U) & 0x3fU));
    out[1] = static_cast<std::uint8_t>(size >> 16U);
    out[2] = static_cast<std::uint8_t>(size >> 8U);
    out[3] = static_cast<std::uint8_t>(size);
    std::copy_n(signature, 4, reinterpret_cast<char*>(out.data() + 4U));
    std::copy(payload.begin(), payload.end(), out.begin() + 8);
    return out;
}
void append(std::vector<std::uint8_t>& into, const std::vector<std::uint8_t>& part) {
    into.insert(into.end(), part.begin(), part.end());
}
bool check(bool condition, const char* label) {
    if (!condition) std::cerr << "FAIL: " << label << '\n';
    return condition;
}
std::vector<std::uint8_t> makeTagfile() {
    const std::vector<std::uint8_t> sdk{'2','0','1','6','0','2','0','0'};
    const std::vector<std::uint8_t> data{1,2,3,4,5,6,7,8};
    const std::vector<std::uint8_t> tiny{0x00,0x01,0x02,0x03};
    std::vector<std::uint8_t> typeChildren;
    append(typeChildren, section("TSTR", tiny, 1));
    append(typeChildren, section("TBOD", tiny, 1));
    std::vector<std::uint8_t> indexChildren;
    append(indexChildren, section("ITEM", tiny, 1));
    append(indexChildren, section("PTCH", tiny, 1));
    std::vector<std::uint8_t> rootChildren;
    append(rootChildren, section("SDKV", sdk, 1));
    append(rootChildren, section("DATA", data, 1));
    append(rootChildren, section("TYPE", typeChildren, 0));
    append(rootChildren, section("INDX", indexChildren, 0));
    return section("TAG0", rootChildren, 0);
}
}

int main() {
    const auto bytes = makeTagfile();
    TagfileInfo info{};
    std::string error;
    if (!check(inspectTagfile(bytes, &info, &error), "valid Havok tagfile parses")) {
        std::cerr << error << '\n';
        return 1;
    }
    if (!check(info.sdkVersion == std::array<char,8>{'2','0','1','6','0','2','0','0'},
               "SDKV version is recovered")) return 1;
    if (!check(info.supportedSdkVersion, "2016.2 SDK version is supported")) return 1;
    if (!check(info.typeSectionCount == 1 && info.dataSectionCount == 1 &&
               info.itemSectionCount == 1 && info.patchSectionCount == 1,
               "required sections counted")) return 1;
    if (!check(info.typeStringSectionCount == 1 && info.typeBodySectionCount == 1,
               "nested type metadata sections counted")) return 1;
    if (!check(info.sectionCount == 9, "all root and child sections counted")) return 1;

    auto bad = bytes;
    bad[0] = 0;
    bad[1] = 0;
    bad[2] = 0;
    bad[3] = 7;
    if (!check(!inspectTagfile(bad, &info, &error), "undersized root rejected")) return 1;

    bad = bytes;
    bad[0] = 0;
    bad[1] = 0;
    bad[2] = 0;
    bad[3] = 8;
    if (!check(!inspectTagfile(bad, &info, &error), "root too short for tagfile rejected")) return 1;

    bad = bytes;
    bad[12] = 'X';
    if (!check(!inspectTagfile(bad, &info, &error), "invalid child section rejected")) return 1;

    bad = bytes;
    const std::string unsupported = "20240100";
    const auto where = std::search(bad.begin(), bad.end(), "20160200", "20160200" + 8);
    if (where == bad.end()) return 1;
    std::copy(unsupported.begin(), unsupported.end(), where);
    if (!check(inspectTagfile(bad, &info, &error), "unknown SDK remains structurally parseable")) return 1;
    if (!check(!info.supportedSdkVersion, "unknown SDK reported as unsupported")) return 1;

    std::cout << "Havok TAG0 parser tests passed.\n";
    return 0;
}

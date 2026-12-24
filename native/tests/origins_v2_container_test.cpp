#include "origins_v2_container.h"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

using siwadroid::origins::CodecHint;
using siwadroid::origins::ContainerRecord;
using siwadroid::origins::parseOriginsV2Resource;

namespace {

void appendU16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xffU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xffU));
}

void appendU32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (unsigned shift = 0U; shift < 32U; shift += 8U) {
        out.push_back(static_cast<std::uint8_t>((value >> shift) & 0xffU));
    }
}

void appendContainer(
    std::vector<std::uint8_t>& out,
    std::uint8_t codec,
    std::uint32_t decodedSize,
    const std::vector<std::uint8_t>& stored
) {
    const std::uint8_t marker[] = {
        0x33U, 0xaaU, 0xfbU, 0x57U, 0x99U, 0xfaU, 0x04U, 0x10U
    };
    for (const auto byte : marker) {
        out.push_back(byte);
    }
    appendU16(out, 2U);
    out.push_back(codec);
    appendU16(out, 0U);
    appendU16(out, 0x8004U);
    appendU32(out, 1U);
    appendU32(out, decodedSize);
    appendU32(out, static_cast<std::uint32_t>(stored.size()));
    out.insert(out.end(), {0x11U, 0x22U, 0x33U, 0x44U});
    out.insert(out.end(), stored.begin(), stored.end());
}

bool expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        return false;
    }
    return true;
}

bool testObservedSample(
    const char* name,
    std::uint32_t firstRawSize,
    std::uint32_t secondDecodedSize,
    std::uint32_t secondStoredSize,
    std::size_t expectedSecondOffset,
    std::size_t expectedTotalSize
) {
    std::vector<std::uint8_t> bytes;
    appendContainer(bytes, 8U, firstRawSize,
                    std::vector<std::uint8_t>(firstRawSize, 0x41U));
    const std::size_t secondOffset = bytes.size();
    appendContainer(bytes, 8U, secondDecodedSize,
                    std::vector<std::uint8_t>(secondStoredSize, 0x5aU));

    std::vector<ContainerRecord> containers;
    std::string error;
    if (!parseOriginsV2Resource(bytes, &containers, &error)) {
        std::cerr << "FAIL: " << name << " sample framing: " << error << '\n';
        return false;
    }
    const std::string label(name);
    if (!expect(containers.size() == 2U, (label + " wrapper count").c_str())) return false;
    if (!expect(secondOffset == expectedSecondOffset,
                (label + " first wrapper boundary").c_str())) return false;
    if (!expect(containers[0].endOffset == expectedSecondOffset,
                (label + " parsed first wrapper boundary").c_str())) return false;
    if (!expect(containers[0].chunks[0].decodedSize == firstRawSize &&
                containers[0].chunks[0].storedSize == firstRawSize,
                (label + " first raw block sizes").c_str())) return false;
    if (!expect(containers[1].headerOffset == expectedSecondOffset,
                (label + " second wrapper offset").c_str())) return false;
    if (!expect(containers[1].chunks[0].decodedSize == secondDecodedSize &&
                containers[1].chunks[0].storedSize == secondStoredSize,
                (label + " second chunk sizes").c_str())) return false;
    if (!expect(containers[1].chunks[0].dataOffset == expectedSecondOffset + 31U,
                (label + " second chunk payload offset").c_str())) return false;
    if (!expect(containers[1].endOffset == expectedTotalSize &&
                bytes.size() == expectedTotalSize,
                (label + " exact total resource size").c_str())) return false;
    return true;
}

bool testObservedLodSamples() {
    // These size/boundary tuples are taken from the user's four LOD payload probes.
    return testObservedSample("LOD0", 44U, 54'927U, 35'549U, 75U, 35'655U) &&
           testObservedSample("LOD1", 44U, 35'827U, 24'011U, 75U, 24'117U) &&
           testObservedSample("LOD2", 44U, 21'107U, 14'318U, 75U, 14'424U) &&
           testObservedSample("LOD3", 30U, 3'832U, 2'665U, 61U, 2'757U);
}

} // namespace

int main() {
    if (!testObservedLodSamples()) return 1;

    std::vector<std::uint8_t> bytes;
    appendContainer(bytes, 8U, 44U, std::vector<std::uint8_t>(44U, 0x41U));
    const std::size_t secondOffset = bytes.size();
    appendContainer(bytes, 8U, 100U, {0x10U, 0x20U, 0x30U, 0x40U, 0x50U});

    std::vector<ContainerRecord> containers;
    std::string error;
    if (!expect(parseOriginsV2Resource(bytes, &containers, &error),
                "valid two-wrapper resource parses")) return 1;
    if (!expect(error.empty(), "success clears error")) return 1;
    if (!expect(containers.size() == 2U, "two wrappers discovered")) return 1;
    if (!expect(containers[0].headerOffset == 0U &&
                containers[0].endOffset == secondOffset, "first wrapper boundary")) return 1;
    if (!expect(containers[0].codecHint == CodecHint::Oodle,
                "codec byte 8 maps to Oodle reference hint")) return 1;
    if (!expect(containers[0].chunks[0].storedSize == 44U &&
                containers[0].chunks[0].decodedSize == 44U, "raw first block sizes")) return 1;
    if (!expect(containers[1].headerOffset == secondOffset, "second wrapper offset")) return 1;
    if (!expect(containers[1].chunks[0].decodedSize == 100U &&
                containers[1].chunks[0].storedSize == 5U, "compressed second block sizes")) return 1;
    if (!expect(containers[1].chunks[0].dataOffset == secondOffset + 31U,
                "second block data offset")) return 1;

    std::vector<std::uint8_t> truncated = bytes;
    truncated.pop_back();
    if (!expect(!parseOriginsV2Resource(truncated, &containers, &error),
                "truncated chunk is rejected")) return 1;

    std::vector<std::uint8_t> wrongVersion = bytes;
    wrongVersion[8] = 3U;
    if (!expect(!parseOriginsV2Resource(wrongVersion, &containers, &error),
                "unsupported version is rejected")) return 1;

    std::vector<std::uint8_t> wrongMarker = bytes;
    wrongMarker[0] = 0U;
    if (!expect(!parseOriginsV2Resource(wrongMarker, &containers, &error),
                "bad marker is rejected")) return 1;

    std::vector<std::uint8_t> badCount = bytes;
    badCount[15] = 1U;
    badCount[16] = 0U;
    badCount[17] = 1U;
    badCount[18] = 0U;
    if (!expect(!parseOriginsV2Resource(badCount, &containers, &error),
                "implausible chunk count is rejected")) return 1;

    std::cout << "Origins v2 native framing tests passed.\n";
    return 0;
}

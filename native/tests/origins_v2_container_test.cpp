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

void appendU24(std::vector<std::uint8_t>& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xffU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xffU));
    out.push_back(static_cast<std::uint8_t>((value >> 16U) & 0xffU));
}

void appendChunkEntry(
    std::vector<std::uint8_t>& out,
    std::uint32_t decodedSize,
    std::uint32_t storedSize
) {
    // Raw prefix bytes are preserved; the four observed samples use zero.
    out.push_back(0U);
    appendU24(out, decodedSize);
    out.push_back(0U);
    appendU24(out, storedSize);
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
    appendChunkEntry(out, decodedSize, static_cast<std::uint32_t>(stored.size()));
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

bool testObservedLod0Framing() {
    std::vector<std::uint8_t> bytes;
    appendContainer(bytes, 8U, 44U, std::vector<std::uint8_t>(44U, 0x41U));
    const std::size_t secondOffset = bytes.size();
    appendContainer(bytes, 8U, 54'927U, std::vector<std::uint8_t>(35'549U, 0x5aU));

    std::vector<ContainerRecord> containers;
    std::string error;
    if (!expect(parseOriginsV2Resource(bytes, &containers, &error),
                "LOD0-shaped two-wrapper resource parses")) return false;
    if (!expect(containers.size() == 2U, "LOD0 has two wrappers")) return false;
    if (!expect(secondOffset == 75U, "LOD0 first wrapper ends at observed offset 75")) return false;
    if (!expect(containers[0].chunks[0].decodedSize == 44U &&
                containers[0].chunks[0].storedSize == 44U,
                "LOD0 first raw chunk is 44/44")) return false;
    if (!expect(containers[1].headerOffset == 75U &&
                containers[1].chunks[0].dataOffset == 106U,
                "LOD0 second chunk data begins at observed offset 106")) return false;
    if (!expect(containers[1].chunks[0].decodedSize == 54'927U &&
                containers[1].chunks[0].storedSize == 35'549U,
                "LOD0 second chunk sizes match observed metadata")) return false;
    if (!expect(containers[1].endOffset == 35'655U && bytes.size() == 35'655U,
                "LOD0 wrapper chain ends at observed resource size")) return false;
    if (!expect(containers[0].chunks[0].decodedSizePrefixByte == 0U &&
                containers[0].chunks[0].storedSizePrefixByte == 0U,
                "opaque size prefix bytes are preserved")) return false;
    return true;
}

bool testObservedLod3Framing() {
    std::vector<std::uint8_t> bytes;
    appendContainer(bytes, 8U, 30U, std::vector<std::uint8_t>(30U, 0x41U));
    const std::size_t secondOffset = bytes.size();
    appendContainer(bytes, 8U, 3'832U, std::vector<std::uint8_t>(2'665U, 0x5aU));

    std::vector<ContainerRecord> containers;
    std::string error;
    if (!expect(parseOriginsV2Resource(bytes, &containers, &error),
                "LOD3-shaped two-wrapper resource parses")) return false;
    if (!expect(secondOffset == 61U, "LOD3 first wrapper ends at observed offset 61")) return false;
    if (!expect(containers.size() == 2U &&
                containers[1].chunks[0].decodedSize == 3'832U &&
                containers[1].chunks[0].storedSize == 2'665U,
                "LOD3 wrapper metadata matches observed values")) return false;
    if (!expect(containers[1].endOffset == 2'757U && bytes.size() == 2'757U,
                "LOD3 wrapper chain ends at observed resource size")) return false;
    return true;
}

} // namespace

int main() {
    if (!testObservedLod0Framing() || !testObservedLod3Framing()) {
        return 1;
    }

    std::vector<std::uint8_t> bytes;
    appendContainer(bytes, 8U, 100U, {0x10U, 0x20U, 0x30U, 0x40U, 0x50U});

    std::vector<ContainerRecord> containers;
    std::string error;
    if (!expect(parseOriginsV2Resource(bytes, &containers, &error),
                "single valid wrapper parses")) return 1;
    if (!expect(error.empty(), "success clears error")) return 1;
    if (!expect(containers.size() == 1U &&
                containers[0].codecHint == CodecHint::Oodle,
                "codec byte 8 maps to Oodle reference hint")) return 1;
    if (!expect(containers[0].chunks[0].dataOffset == 31U,
                "chunk payload offset follows 19-byte header, table and checksum")) return 1;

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

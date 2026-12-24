#include "origins_v2_container.h"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

using namespace siwadroid::origins;

namespace {
std::size_t gDecoderCalls = 0;

bool check(bool condition, const char* label) {
    if (!condition) std::cerr << "FAIL: " << label << '\n';
    return condition;
}
}

extern "C" std::ptrdiff_t siwadroid_oodle_decode(
    const std::uint8_t* input,
    std::size_t inputSize,
    std::uint8_t* output,
    std::size_t outputCapacity
) {
    ++gDecoderCalls;
    if (input == nullptr || output == nullptr || inputSize < 2U ||
        input[0] != 0x8cU || input[1] != 0x0aU) return -1;
    for (std::size_t i = 0; i < outputCapacity; ++i)
        output[i] = static_cast<std::uint8_t>(0xa0U + (i & 0x0fU));
    return static_cast<std::ptrdiff_t>(outputCapacity);
}

int main() {
    std::string error;
    std::vector<std::uint8_t> output;
    ContainerRecord container{};
    container.codecTypeByte = 8U;
    container.chunks.push_back({8U, 8U, {}, 0U, 8U});

    const std::vector<std::uint8_t> raw{
        0x03U, 0x00U, 0xf0U, 0xb3U, 0x12U, 0x34U, 0x56U, 0x78U
    };
    if (!check(decodeOriginsV2Chunk(raw, container, 0U, &output, &error),
               "equal-size raw Origins block is accepted")) return 1;
    if (!check(output == raw, "raw block is copied byte-for-byte")) return 1;
    if (!check(gDecoderCalls == 0U, "raw block bypasses the Oodle decoder")) return 1;
    if (!check(error.empty(), "raw success clears error")) return 1;

    container.chunks[0] = {4U, 2U, {}, 0U, 2U};
    const std::vector<std::uint8_t> compressed{0x8cU, 0x0aU};
    if (!check(decodeOriginsV2Chunk(compressed, container, 0U, &output, &error),
               "compressed Oodle block is sent to decoder")) return 1;
    if (!check(gDecoderCalls == 1U, "compressed block calls Oodle exactly once")) return 1;
    if (!check(output == std::vector<std::uint8_t>{0xa0U, 0xa1U, 0xa2U, 0xa3U},
               "decoder output is returned at the declared size")) return 1;

    container.chunks[0] = {4U, 2U, {}, 0U, 2U};
    const std::vector<std::uint8_t> badHeader{0x00U, 0x01U};
    if (!check(!decodeOriginsV2Chunk(badHeader, container, 0U, &output, &error),
               "non-Oodle compressed block is rejected")) return 1;
    if (!check(gDecoderCalls == 1U, "invalid compressed header does not call decoder")) return 1;

    if (!check(!decodeOriginsV2Chunk(raw, container, 9U, &output, &error),
               "invalid chunk index is rejected")) return 1;
    if (!check(!decodeOriginsV2Chunk(raw, container, 0U, nullptr, &error),
               "null output is rejected")) return 1;

    std::cout << "Origins v2 decode dispatch tests passed.\n";
    return 0;
}

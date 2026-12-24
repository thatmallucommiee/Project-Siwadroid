#include "assets/forge/forge_resource_blocks.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include <fcntl.h>
#include <unistd.h>

namespace {

constexpr std::uint64_t kResourceOffset = 0x100;
constexpr std::uint8_t kMagic[8] = {
    0x33, 0xAA, 0xFB, 0x57, 0x99, 0xFA, 0x04, 0x10
};

void putU16(std::vector<std::uint8_t>& bytes, const std::size_t offset,
            const std::uint16_t value) {
    bytes[offset] = static_cast<std::uint8_t>(value & 0xffU);
    bytes[offset + 1] = static_cast<std::uint8_t>((value >> 8U) & 0xffU);
}

void putU32(std::vector<std::uint8_t>& bytes, const std::size_t offset,
            const std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) {
        bytes[offset + i] = static_cast<std::uint8_t>((value >> (i * 8U)) & 0xffU);
    }
}

void appendBlock(std::vector<std::uint8_t>& bytes, const std::uint32_t decodedSize,
                 const std::vector<std::uint8_t>& payload,
                 const std::uint32_t checksum) {
    const std::size_t headerOffset = bytes.size();
    const std::size_t storedSize = payload.size();
    bytes.resize(headerOffset + 31 + storedSize, 0);
    std::memcpy(bytes.data() + headerOffset, kMagic, sizeof(kMagic));
    putU16(bytes, headerOffset + 8, 2);
    bytes[headerOffset + 10] = 8; // Preserved header byte; meaning not assigned.
    putU32(bytes, headerOffset + 19, decodedSize);
    putU32(bytes, headerOffset + 23, static_cast<std::uint32_t>(storedSize));
    putU32(bytes, headerOffset + 27, checksum);
    if (!payload.empty()) {
        std::memcpy(bytes.data() + headerOffset + 31, payload.data(), payload.size());
    }
}

std::vector<std::uint8_t> makeArchive() {
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(kResourceOffset), 0);
    appendBlock(bytes, 44, std::vector<std::uint8_t>(44, 0x35), 0x11223344);
    appendBlock(bytes, 16, {0x8C, 0x0A, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06},
                0x55667788);
    return bytes;
}

int writeArchive(const std::vector<std::uint8_t>& bytes) {
    char path[] = "/tmp/siwadroid-forge-block-test-XXXXXX";
    const int fd = mkstemp(path);
    if (fd < 0) return -1;
    unlink(path);
    std::size_t completed = 0;
    while (completed < bytes.size()) {
        const ssize_t amount = pwrite(fd, bytes.data() + completed,
                                      bytes.size() - completed,
                                      static_cast<off_t>(completed));
        if (amount <= 0) {
            close(fd);
            return -1;
        }
        completed += static_cast<std::size_t>(amount);
    }
    return fd;
}

bool inspect(const std::vector<std::uint8_t>& bytes, const std::uint64_t size,
             siwadroid::assets::ForgeResourceBlockChain* report,
             std::string* error) {
    const int fd = writeArchive(bytes);
    if (fd < 0) return false;
    const bool ok = siwadroid::assets::inspectForgeResourceBlocks(
        fd, static_cast<std::uint64_t>(bytes.size()), kResourceOffset,
        size, report, error);
    close(fd);
    return ok;
}

bool expect(bool condition, const char* name) {
    if (!condition) {
        std::cerr << "FAIL: " << name << '\n';
        return false;
    }
    std::cout << "PASS: " << name << '\n';
    return true;
}

} // namespace

int main() {
    bool ok = true;
    auto archive = makeArchive();
    const std::uint64_t resourceSize =
        static_cast<std::uint64_t>(archive.size()) - kResourceOffset;
    siwadroid::assets::ForgeResourceBlockChain report{};
    std::string error;

    ok &= expect(inspect(archive, resourceSize, &report, &error),
                 "parses a concatenated v2 resource-block chain");
    ok &= expect(report.blockCount == 2 && report.blocks.size() == 2,
                 "counts both resource blocks");
    ok &= expect(report.blocks[0].decodedSize == 44 &&
                 report.blocks[0].storedSize == 44 &&
                 report.blocks[0].payloadKind == "equal-size (raw candidate)",
                 "identifies the equal-size first block without claiming it is raw");
    ok &= expect(report.blocks[1].payloadMarker0 == 0x8C &&
                 report.blocks[1].payloadMarker1 == 0x0A &&
                 report.blocks[1].payloadKind ==
                     "Oodle codec type 10 (Mermaid/Selkie)",
                 "identifies the observed Oodle codec-type marker");
    ok &= expect(report.totalDecodedBytes == 60 && report.totalStoredBytes == 52,
                 "totals stored and decoded sizes");

    auto badMagic = archive;
    badMagic[static_cast<std::size_t>(kResourceOffset + 31 + 44)] = 0;
    ok &= expect(!inspect(badMagic, resourceSize, &report, &error),
                 "rejects an invalid block signature");

    auto badVersion = archive;
    putU16(badVersion, static_cast<std::size_t>(kResourceOffset + 8), 3);
    ok &= expect(!inspect(badVersion, resourceSize, &report, &error),
                 "rejects an unsupported resource-block version");

    ok &= expect(!inspect(archive, resourceSize - 1, &report, &error),
                 "rejects a truncated payload");

    ok &= expect(!siwadroid::assets::inspectForgeResourceBlocks(
                     -1, static_cast<std::uint64_t>(archive.size()),
                     kResourceOffset, resourceSize, &report, &error),
                 "rejects an invalid file descriptor");

    return ok ? 0 : 1;
}

#include "assets/forge/forge_v28_index.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

constexpr std::size_t kFixtureSize = 0x904;

void putU32(std::vector<std::uint8_t>& bytes, const std::size_t offset,
            const std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) {
        bytes[offset + i] = static_cast<std::uint8_t>((value >> (i * 8U)) & 0xffU);
    }
}

void putU64(std::vector<std::uint8_t>& bytes, const std::size_t offset,
            const std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) {
        bytes[offset + i] = static_cast<std::uint8_t>((value >> (i * 8U)) & 0xffU);
    }
}

std::vector<std::uint8_t> makeFixture() {
    std::vector<std::uint8_t> bytes(kFixtureSize, 0);
    constexpr std::array<std::uint8_t, 9> signature{
        's', 'c', 'i', 'm', 'i', 't', 'a', 'r', 0
    };
    std::memcpy(bytes.data(), signature.data(), signature.size());
    putU32(bytes, 9, 28);

    putU32(bytes, 0x41A, 1);      // total files
    putU32(bytes, 0x43E, 0x500);  // chunk descriptor pointer

    putU32(bytes, 0x500, 1);                    // chunk file count
    putU64(bytes, 0x508, 0x600);                // offset table start
    putU64(bytes, 0x510, UINT64_MAX);           // single chunk terminator
    putU32(bytes, 0x520, 0x700);                // metadata table start
    putU32(bytes, 0x528, 0x900);                // data boundary

    putU64(bytes, 0x600, 0x900);  // resource offset
    putU64(bytes, 0x608, 42);     // resource id
    putU32(bytes, 0x610, 4);      // stored size

    putU32(bytes, 0x700, 4);      // metadata size
    putU64(bytes, 0x704, 0x1234);
    putU32(bytes, 0x728, 7);      // preserved unknown metadata field +40
    constexpr char name[] = "ACE_Egypt";
    std::memcpy(bytes.data() + 0x700 + 44, name, sizeof(name));
    bytes[0x900] = 0x10;
    bytes[0x901] = 0x20;
    bytes[0x902] = 0x30;
    bytes[0x903] = 0x40;
    return bytes;
}

int writeFixture(const std::vector<std::uint8_t>& bytes) {
    char path[] = "/tmp/siwadroid-forge-v28-test-XXXXXX";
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

bool parseFixture(const std::vector<std::uint8_t>& bytes,
                  siwadroid::assets::ForgeV28Inspection* inspection,
                  std::string* error) {
    const int fd = writeFixture(bytes);
    if (fd < 0) return false;
    const bool success = siwadroid::assets::inspectForgeV28(
        fd, static_cast<std::uint64_t>(bytes.size()), inspection, error);
    close(fd);
    return success;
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
    siwadroid::assets::ForgeV28Inspection inspection{};
    std::string error;

    const auto valid = makeFixture();
    ok &= expect(parseFixture(valid, &inspection, &error),
                 "parses a valid single-chunk v28 index");
    ok &= expect(inspection.entryCount == 1 && inspection.version == 28,
                 "reports version and entry count");
    ok &= expect(inspection.hasAceEgypt &&
                 inspection.aceEgypt.name == "ACE_Egypt" &&
                 inspection.aceEgypt.offset == 0x900 &&
                 inspection.aceEgypt.storedSize == 4,
                 "resolves ACE_Egypt resource metadata");
    ok &= expect(inspection.aceEgypt.metadataField40 == 7,
                 "preserves unknown metadata field without assigning meaning");

    auto badSignature = valid;
    badSignature[0] = 'x';
    ok &= expect(!parseFixture(badSignature, &inspection, &error),
                 "rejects an invalid Scimitar signature");

    auto badVersion = valid;
    putU32(badVersion, 9, 27);
    ok &= expect(!parseFixture(badVersion, &inspection, &error),
                 "rejects an unsupported Forge version");

    auto chained = valid;
    putU64(chained, 0x510, 0);
    ok &= expect(!parseFixture(chained, &inspection, &error),
                 "rejects an unsupported multi-chunk layout");

    auto mismatchedSize = valid;
    putU32(mismatchedSize, 0x700, 3);
    ok &= expect(!parseFixture(mismatchedSize, &inspection, &error),
                 "rejects inconsistent index and metadata sizes");

    auto outOfBounds = valid;
    putU64(outOfBounds, 0x600, 0x903);
    ok &= expect(!parseFixture(outOfBounds, &inspection, &error),
                 "rejects a resource range outside the archive");

    ok &= expect(!siwadroid::assets::inspectForgeV28(
                     -1, static_cast<std::uint64_t>(valid.size()),
                     &inspection, &error),
                 "rejects an invalid file descriptor");

    return ok ? 0 : 1;
}

#include "origins_forge_v28_index.h"

#include <algorithm>
#include <array>
#include <limits>
#include <utility>

namespace siwadroid::origins {
namespace {
constexpr std::array<std::uint8_t, 9> kSignature{'s','c','i','m','i','t','a','r',0};
constexpr std::uint64_t kHeaderOffset = 0x41a;
constexpr std::uint64_t kDescriptorPointerOffset = 0x43e;
constexpr std::size_t kIndexHeaderBytes = 28;
constexpr std::size_t kDescriptorBytes = 44;
constexpr std::uint64_t kOffsetRecordBytes = 20;
constexpr std::uint64_t kMetadataRecordBytes = 192;
constexpr std::uint32_t kMaxEntries = 1'000'000;
constexpr std::uint64_t kNoNextChunk = std::numeric_limits<std::uint64_t>::max();

bool fail(std::string* error, const char* message) {
    if (error) *error = message;
    return false;
}
bool inBounds(std::uint64_t size, std::uint64_t offset, std::uint64_t length) {
    return offset <= size && length <= size - offset;
}
std::uint32_t u32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) |
        (static_cast<std::uint32_t>(p[1]) << 8U) |
        (static_cast<std::uint32_t>(p[2]) << 16U) |
        (static_cast<std::uint32_t>(p[3]) << 24U);
}
std::uint64_t u64(const std::uint8_t* p) {
    return static_cast<std::uint64_t>(u32(p)) |
        (static_cast<std::uint64_t>(u32(p + 4U)) << 32U);
}
bool readExact(std::uint64_t fileSize, ForgeReadAt readAt, void* context,
               std::uint64_t offset, std::uint8_t* destination,
               std::size_t length, std::string* error) {
    if (!readAt || !destination) return fail(error, "Forge read callback or destination is null");
    if (!inBounds(fileSize, offset, length)) return fail(error, "Forge read range is outside archive bounds");
    if (!readAt(context, offset, destination, length)) return fail(error, "Forge random-access read failed");
    return true;
}
} // namespace

bool parseOriginsForgeV28Index(std::uint64_t fileSize, ForgeReadAt readAt,
                               void* context, ForgeV28Index* output,
                               std::string* error) {
    if (!output) return fail(error, "Forge index output is null");
    *output = {};
    if (fileSize < 0x442) return fail(error, "Forge archive is too small for v28 index headers");

    std::array<std::uint8_t, 64> header{};
    if (!readExact(fileSize, readAt, context, 0, header.data(), header.size(), error)) return false;
    if (!std::equal(kSignature.begin(), kSignature.end(), header.begin()))
        return fail(error, "Forge Scimitar signature is missing");
    if (u32(header.data() + 9U) != 28U)
        return fail(error, "Unsupported Forge version; expected v28");

    std::array<std::uint8_t, kIndexHeaderBytes> indexHeader{};
    if (!readExact(fileSize, readAt, context, kHeaderOffset,
                   indexHeader.data(), indexHeader.size(), error)) return false;
    const std::uint32_t count = u32(indexHeader.data());
    if (count == 0 || count > kMaxEntries) return fail(error, "Forge entry count is outside supported bounds");

    std::array<std::uint8_t, 4> pointerBytes{};
    if (!readExact(fileSize, readAt, context, kDescriptorPointerOffset,
                   pointerBytes.data(), pointerBytes.size(), error)) return false;
    const std::uint64_t descriptorOffset = u32(pointerBytes.data());
    if (!inBounds(fileSize, descriptorOffset, kDescriptorBytes))
        return fail(error, "Forge chunk descriptor is outside archive bounds");

    std::array<std::uint8_t, kDescriptorBytes> descriptor{};
    if (!readExact(fileSize, readAt, context, descriptorOffset,
                   descriptor.data(), descriptor.size(), error)) return false;
    const std::uint32_t chunkCount = u32(descriptor.data());
    const std::uint64_t offsetTable = u64(descriptor.data() + 8U);
    const std::uint64_t nextChunk = u64(descriptor.data() + 16U);
    const std::uint64_t metadataTable = u32(descriptor.data() + 32U);
    const std::uint64_t dataBoundary = u32(descriptor.data() + 40U);

    if (chunkCount != count) return fail(error, "Forge multi-chunk index layout is unsupported");
    if (nextChunk != kNoNextChunk) return fail(error, "Forge chained/multi-chunk index layout is unsupported");
    if (metadataTable <= offsetTable || dataBoundary <= metadataTable || dataBoundary > fileSize)
        return fail(error, "Forge index table boundaries are invalid");

    const std::uint64_t offsetBytes = static_cast<std::uint64_t>(count) * kOffsetRecordBytes;
    const std::uint64_t metadataBytes = static_cast<std::uint64_t>(count) * kMetadataRecordBytes;
    if (offsetBytes > metadataTable - offsetTable)
        return fail(error, "Forge offset table overlaps metadata table");
    if (metadataBytes > dataBoundary - metadataTable)
        return fail(error, "Forge metadata table exceeds declared data boundary");
    if (!inBounds(fileSize, offsetTable, offsetBytes) ||
        !inBounds(fileSize, metadataTable, metadataBytes))
        return fail(error, "Forge index table exceeds archive bounds");

    output->fileSize = fileSize;
    output->chunkDescriptorOffset = descriptorOffset;
    output->offsetTableOffset = offsetTable;
    output->metadataTableOffset = metadataTable;
    output->dataBoundary = dataBoundary;
    output->entryCount = count;
    if (error) error->clear();
    return true;
}

bool readOriginsForgeV28Entry(const ForgeV28Index& index, ForgeReadAt readAt,
                              void* context, std::uint32_t entryIndex,
                              ForgeV28Entry* output, std::string* error) {
    if (!output) return fail(error, "Forge entry output is null");
    *output = {};
    if (entryIndex >= index.entryCount) return fail(error, "Forge entry index is out of range");

    const std::uint64_t offsetAt = index.offsetTableOffset +
        static_cast<std::uint64_t>(entryIndex) * kOffsetRecordBytes;
    const std::uint64_t metadataAt = index.metadataTableOffset +
        static_cast<std::uint64_t>(entryIndex) * kMetadataRecordBytes;
    std::array<std::uint8_t, kOffsetRecordBytes> offsetRecord{};
    std::array<std::uint8_t, kMetadataRecordBytes> metadataRecord{};
    if (!readExact(index.fileSize, readAt, context, offsetAt,
                   offsetRecord.data(), offsetRecord.size(), error) ||
        !readExact(index.fileSize, readAt, context, metadataAt,
                   metadataRecord.data(), metadataRecord.size(), error)) return false;

    const std::uint64_t resourceOffset = u64(offsetRecord.data());
    const std::uint64_t resourceId = u64(offsetRecord.data() + 8U);
    const std::uint32_t storedSize = u32(offsetRecord.data() + 16U);
    if (storedSize != u32(metadataRecord.data()))
        return fail(error, "Forge entry size disagrees with metadata record");
    if (!inBounds(index.fileSize, resourceOffset, storedSize))
        return fail(error, "Forge resource payload range is outside archive bounds");

    const auto nameBegin = metadataRecord.begin() + 44;
    const auto nameEnd = metadataRecord.begin() + 171;
    const auto terminator = std::find(nameBegin, nameEnd, static_cast<std::uint8_t>(0));
    output->index = entryIndex;
    output->resourceOffset = resourceOffset;
    output->resourceId = resourceId;
    output->storedSize = storedSize;
    output->umac = u64(metadataRecord.data() + 4U);
    output->metadataField40 = u32(metadataRecord.data() + 40U);
    output->name.assign(reinterpret_cast<const char*>(metadataRecord.data() + 44U),
                        static_cast<std::size_t>(terminator - nameBegin));
    if (error) error->clear();
    return true;
}

bool visitOriginsForgeV28Entries(const ForgeV28Index& index, ForgeReadAt readAt,
                                 void* readContext, ForgeV28EntryVisitor visitor,
                                 void* visitorContext, std::string* error) {
    constexpr std::uint32_t kWindowEntries = 4096U;
    if (!readAt || !visitor) return fail(error, "Forge entry visitor or read callback is null");

    std::vector<std::uint8_t> offsetBytes;
    std::vector<std::uint8_t> metadataBytes;
    std::uint32_t first = 0;
    while (first < index.entryCount) {
        const std::uint32_t count = std::min(kWindowEntries, index.entryCount - first);
        const std::size_t offsetsLength = static_cast<std::size_t>(count) *
            static_cast<std::size_t>(kOffsetRecordBytes);
        const std::size_t metadataLength = static_cast<std::size_t>(count) *
            static_cast<std::size_t>(kMetadataRecordBytes);
        offsetBytes.resize(offsetsLength);
        metadataBytes.resize(metadataLength);

        const std::uint64_t offsetAt = index.offsetTableOffset +
            static_cast<std::uint64_t>(first) * kOffsetRecordBytes;
        const std::uint64_t metadataAt = index.metadataTableOffset +
            static_cast<std::uint64_t>(first) * kMetadataRecordBytes;
        if (!readExact(index.fileSize, readAt, readContext, offsetAt,
                       offsetBytes.data(), offsetBytes.size(), error) ||
            !readExact(index.fileSize, readAt, readContext, metadataAt,
                       metadataBytes.data(), metadataBytes.size(), error)) return false;

        for (std::uint32_t local = 0; local < count; ++local) {
            const auto* offsetRecord = offsetBytes.data() +
                static_cast<std::size_t>(local) * static_cast<std::size_t>(kOffsetRecordBytes);
            const auto* metadataRecord = metadataBytes.data() +
                static_cast<std::size_t>(local) * static_cast<std::size_t>(kMetadataRecordBytes);

            ForgeV28Entry entry{};
            entry.index = first + local;
            entry.resourceOffset = u64(offsetRecord);
            entry.resourceId = u64(offsetRecord + 8U);
            entry.storedSize = u32(offsetRecord + 16U);
            if (entry.storedSize != u32(metadataRecord))
                return fail(error, "Forge entry size disagrees with metadata record during table scan");
            if (!inBounds(index.fileSize, entry.resourceOffset, entry.storedSize))
                return fail(error, "Forge resource payload is outside archive bounds during table scan");
            entry.umac = u64(metadataRecord + 4U);
            entry.metadataField40 = u32(metadataRecord + 40U);

            const auto* nameBegin = metadataRecord + 44U;
            const auto* nameEnd = metadataRecord + 171U;
            const auto* terminator = std::find(nameBegin, nameEnd, static_cast<std::uint8_t>(0));
            entry.name.assign(reinterpret_cast<const char*>(nameBegin),
                              static_cast<std::size_t>(terminator - nameBegin));
            if (!visitor(visitorContext, entry)) {
                if (error) error->clear();
                return true;
            }
        }
        first += count;
    }
    if (error) error->clear();
    return true;
}

bool findOriginsForgeV28Entry(const ForgeV28Index& index, ForgeReadAt readAt,
                              void* context, std::string_view exactName,
                              ForgeV28Entry* output, std::string* error) {
    if (!output) return fail(error, "Forge entry output is null");
    if (exactName.empty()) return fail(error, "Forge exact-name lookup cannot use an empty name");
    bool found = false;
    ForgeV28Entry match{};
    for (std::uint32_t i = 0; i < index.entryCount; ++i) {
        ForgeV28Entry candidate{};
        if (!readOriginsForgeV28Entry(index, readAt, context, i, &candidate, error)) return false;
        if (candidate.name != exactName) continue;
        if (found) return fail(error, "Forge exact-name lookup is ambiguous; resource names are duplicated");
        match = std::move(candidate);
        found = true;
    }
    if (!found) return fail(error, "Forge resource name was not found");
    *output = std::move(match);
    if (error) error->clear();
    return true;
}

bool readOriginsForgeV28Resource(const ForgeV28Index& index,
                                 const ForgeV28Entry& entry,
                                 ForgeReadAt readAt, void* context,
                                 std::uint32_t maxBytes,
                                 std::vector<std::uint8_t>* output,
                                 std::string* error) {
    if (!output) return fail(error, "Forge resource output is null");
    output->clear();
    if (entry.index >= index.entryCount) return fail(error, "Forge entry does not belong to this index");
    ForgeV28Entry verified{};
    if (!readOriginsForgeV28Entry(index, readAt, context, entry.index, &verified, error)) return false;
    if (verified.resourceOffset != entry.resourceOffset || verified.resourceId != entry.resourceId ||
        verified.storedSize != entry.storedSize || verified.name != entry.name)
        return fail(error, "Forge entry metadata does not match selected archive index");
    if (entry.storedSize == 0 || entry.storedSize > maxBytes)
        return fail(error, "Forge resource exceeds caller read limit");
    if (!inBounds(index.fileSize, entry.resourceOffset, entry.storedSize))
        return fail(error, "Forge resource read exceeds archive bounds");

    std::vector<std::uint8_t> bytes(entry.storedSize);
    if (!readExact(index.fileSize, readAt, context, entry.resourceOffset,
                   bytes.data(), bytes.size(), error)) return false;
    *output = std::move(bytes);
    if (error) error->clear();
    return true;
}

} // namespace siwadroid::origins

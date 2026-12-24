#include "assets/forge/forge_v28_index.h"
#include "assets/forge/forge_resource_blocks.h"

#include <jni.h>

#include <cstdint>
#include <sstream>
#include <string>

namespace {

void appendResourceBlocks(std::ostringstream& report, const int fd,
                          const std::uint64_t fileSize, const char* label,
                          const siwadroid::assets::ForgeEntry& entry) {
    siwadroid::assets::ForgeResourceBlockChain chain{};
    std::string error;
    if (!siwadroid::assets::inspectForgeResourceBlocks(
            fd, fileSize, entry.offset, entry.storedSize, &chain, &error)) {
        report << "\n\n" << label << " block inspection: " << error;
        return;
    }

    report << "\n\n" << label << " resource blocks: " << chain.blockCount
           << " | stored=" << chain.totalStoredBytes
           << " | decoded=" << chain.totalDecodedBytes;
    constexpr std::size_t kDisplayedBlocks = 16;
    const std::size_t shown = chain.blocks.size() < kDisplayedBlocks
        ? chain.blocks.size() : kDisplayedBlocks;
    for (std::size_t i = 0; i < shown; ++i) {
        const auto& block = chain.blocks[i];
        report << "\n  block " << i
               << " @ " << block.headerOffset
               << " | v" << block.version
               << " | flag=" << static_cast<unsigned>(block.flags)
               << " | stored=" << block.storedSize
               << " | decoded=" << block.decodedSize
               << " | marker=0x" << std::hex
               << static_cast<unsigned>(block.payloadMarker0) << " 0x"
               << static_cast<unsigned>(block.payloadMarker1) << std::dec
               << " | " << block.payloadKind;
    }
    if (chain.blocks.size() > shown) {
        report << "\n  ... " << (chain.blocks.size() - shown)
               << " additional block headers not displayed";
    }
}

} // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_com_siwadroid_nativeapp_MainActivity_nativeInspectForge(
        JNIEnv* env, jobject, const jint fileDescriptor, const jlong fileSize) {
    std::string message;
    if (fileDescriptor < 0 || fileSize <= 0) {
        message = "ERROR: invalid Forge file descriptor or size";
        return env->NewStringUTF(message.c_str());
    }

    siwadroid::assets::ForgeV28Inspection inspection{};
    std::string error;
    const auto archiveSize = static_cast<std::uint64_t>(fileSize);
    const bool success = siwadroid::assets::inspectForgeV28(
        fileDescriptor, archiveSize, &inspection, &error);

    std::ostringstream report;
    if (!success) {
        report << "ERROR: " << error;
    } else {
        report << "Parsed Assassin's Creed Origins Forge v" << inspection.version
               << " index.\nEntries: " << inspection.entryCount
               << "\nData boundary: " << inspection.dataBoundary
               << "\nACE_Egypt: offset " << inspection.aceEgypt.offset
               << ", stored bytes " << inspection.aceEgypt.storedSize
               << ", resource ID " << inspection.aceEgypt.resourceId
               << "\n\nRelevant named resources:";
        for (const auto& entry : inspection.relevantEntries) {
            report << "\n" << entry.name
                   << " | offset=" << entry.offset
                   << " | size=" << entry.storedSize
                   << " | id=" << entry.resourceId;
        }

        appendResourceBlocks(report, fileDescriptor, archiveSize,
                             "ACE_Egypt", inspection.aceEgypt);
        if (inspection.hasStoneMesh) {
            appendResourceBlocks(report, fileDescriptor, archiveSize,
                                 "EGY_RUI_Block_Stone_02A", inspection.stoneMesh);
        }
        if (inspection.hasStoneMeshLod0) {
            appendResourceBlocks(report, fileDescriptor, archiveSize,
                                 "EGY_RUI_Block_Stone_02A_LOD0", inspection.stoneMeshLod0);
        }
        report << "\n\nInspection only. No game payload was decompressed, extracted or modified.";
    }

    message = report.str();
    return env->NewStringUTF(message.c_str());
}

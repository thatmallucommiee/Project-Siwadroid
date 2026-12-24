#include "assets/forge/forge_v28_index.h"

#include <jni.h>

#include <cstdint>
#include <sstream>
#include <string>
#include <unistd.h>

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
    const bool success = siwadroid::assets::inspectForgeV28(
        fileDescriptor, static_cast<std::uint64_t>(fileSize), &inspection, &error);
    close(fileDescriptor);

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
        report << "\n\nIndex metadata only. No game payload was decoded or extracted.";
    }

    message = report.str();
    return env->NewStringUTF(message.c_str());
}

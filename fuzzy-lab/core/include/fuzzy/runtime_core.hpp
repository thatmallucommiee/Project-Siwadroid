#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include <optional>
#include <string_view>

namespace fuzzy {

struct DeviceFeatureSet {
    std::uint32_t apiVersion = 0;
    bool dynamicRendering = false;
    bool synchronization2 = false;
    bool timelineSemaphore = false;
    bool descriptorIndexing = false;
    bool bufferDeviceAddress = false;
    bool textureCompressionBC = false;
    bool textureCompressionASTC_LDR = false;
    bool sparseBinding = false;
    bool geometryShader = false;
    bool tessellationShader = false;
    std::uint32_t maxImageDimension2D = 0;
    std::uint64_t deviceLocalHeapBytes = 0;
};

struct FeaturePlan {
    bool useDynamicRendering = false;
    bool useSynchronization2 = false;
    bool useTimelineSemaphore = false;
    bool useDescriptorIndexing = false;
    bool useBufferDeviceAddress = false;
    bool sampleBCTexturesDirectly = false;
    bool transcodeBCTexturesToASTC = false;
    bool enableSparseBinding = false;
    bool enableGeometryShader = false;
    bool enableTessellationShader = false;
};

inline FeaturePlan makeFeaturePlan(const DeviceFeatureSet& f) noexcept {
    FeaturePlan p{};
    p.useDynamicRendering = f.apiVersion >= 0x00403000u && f.dynamicRendering;
    p.useSynchronization2 = f.apiVersion >= 0x00403000u && f.synchronization2;
    p.useTimelineSemaphore = f.timelineSemaphore;
    p.useDescriptorIndexing = f.descriptorIndexing;
    p.useBufferDeviceAddress = f.bufferDeviceAddress;
    p.sampleBCTexturesDirectly = f.textureCompressionBC;
    p.transcodeBCTexturesToASTC = !f.textureCompressionBC && f.textureCompressionASTC_LDR;
    // These features are intentionally not enabled by this lab's current renderer.
    p.enableSparseBinding = false;
    p.enableGeometryShader = false;
    p.enableTessellationShader = false;
    return p;
}

inline std::optional<std::uint64_t> alignUp(std::uint64_t value,
                                            std::uint64_t alignment) noexcept {
    if (alignment == 0 || (alignment & (alignment - 1)) != 0) {
        return std::nullopt;
    }
    const std::uint64_t mask = alignment - 1;
    if (value > std::numeric_limits<std::uint64_t>::max() - mask) {
        return std::nullopt;
    }
    return (value + mask) & ~mask;
}

enum class MemoryClass : std::size_t {
    Geometry = 0,
    Textures,
    Upload,
    Pipelines,
    Other,
    Count
};

class MemoryBudget {
public:
    static constexpr std::uint64_t kMiB = 1024ull * 1024ull;
    static constexpr std::uint64_t kHardCap = 1536ull * kMiB;

    MemoryBudget(std::uint64_t deviceLocalBytes, std::uint64_t systemRamBytes) noexcept {
        const auto deviceCap = deviceLocalBytes == 0 ? kHardCap : deviceLocalBytes / 2;
        const auto systemCap = systemRamBytes == 0 ? kHardCap : systemRamBytes / 5;
        limit_ = std::min({deviceCap, systemCap, kHardCap});
    }

    bool reserve(MemoryClass kind, std::uint64_t bytes) noexcept {
        if (kind >= MemoryClass::Count || bytes == 0 || bytes > limit_ - used_) return false;
        const auto i = static_cast<std::size_t>(kind);
        if (bytes > std::numeric_limits<std::uint64_t>::max() - byClass_[i]) return false;
        byClass_[i] += bytes;
        used_ += bytes;
        return true;
    }

    bool release(MemoryClass kind, std::uint64_t bytes) noexcept {
        if (kind >= MemoryClass::Count || bytes == 0) return false;
        const auto i = static_cast<std::size_t>(kind);
        if (bytes > byClass_[i] || bytes > used_) return false;
        byClass_[i] -= bytes;
        used_ -= bytes;
        return true;
    }

    std::uint64_t limit() const noexcept { return limit_; }
    std::uint64_t used() const noexcept { return used_; }
    std::uint64_t remaining() const noexcept { return limit_ - used_; }
    std::uint64_t used(MemoryClass kind) const noexcept {
        return kind < MemoryClass::Count ? byClass_[static_cast<std::size_t>(kind)] : 0;
    }

private:
    std::uint64_t limit_ = 0;
    std::uint64_t used_ = 0;
    std::uint64_t byClass_[static_cast<std::size_t>(MemoryClass::Count)]{};
};

struct StreamSlice {
    std::uint64_t offset = 0;
    std::uint64_t size = 0;
    std::uint64_t retireFence = 0;
};

class UploadRing {
public:
    explicit UploadRing(std::uint64_t capacityBytes) noexcept : capacity_(capacityBytes) {}

    // Timeline-fence values must be non-decreasing in allocation order.
    std::optional<StreamSlice> reserve(std::uint64_t bytes, std::uint64_t alignment,
                                       std::uint64_t retireFence,
                                       std::uint64_t completedFence) noexcept {
        reclaim(completedFence);
        if (capacity_ == 0 || bytes == 0 || bytes > capacity_ ||
            alignment == 0 || (alignment & (alignment - 1)) != 0 ||
            (capacity_ % alignment) != 0 || retireFence < lastRetireFence_) {
            return std::nullopt;
        }

        auto aligned = alignUp(head_, alignment);
        if (!aligned) return std::nullopt;
        std::uint64_t candidate = *aligned;
        const std::uint64_t inPage = candidate % capacity_;
        if (bytes > capacity_ - inPage) {
            const std::uint64_t toNextPage = capacity_ - inPage;
            if (candidate > std::numeric_limits<std::uint64_t>::max() - toNextPage) {
                return std::nullopt;
            }
            aligned = alignUp(candidate + toNextPage, alignment);
            if (!aligned) return std::nullopt;
            candidate = *aligned;
        }
        if (candidate > std::numeric_limits<std::uint64_t>::max() - bytes) return std::nullopt;
        const std::uint64_t end = candidate + bytes;
        if (end - tail_ > capacity_) return std::nullopt;

        pending_.push_back({candidate, end, retireFence});
        head_ = end;
        lastRetireFence_ = retireFence;
        return StreamSlice{candidate % capacity_, bytes, retireFence};
    }

    void reclaim(std::uint64_t completedFence) noexcept {
        while (!pending_.empty() && pending_.front().fence <= completedFence) {
            tail_ = pending_.front().end;
            pending_.pop_front();
        }
        if (pending_.empty()) tail_ = head_;
    }

    std::uint64_t capacity() const noexcept { return capacity_; }
    std::uint64_t bytesInFlight() const noexcept { return head_ - tail_; }

private:
    struct Pending {
        std::uint64_t begin;
        std::uint64_t end;
        std::uint64_t fence;
    };
    std::uint64_t capacity_ = 0;
    std::uint64_t head_ = 0;
    std::uint64_t tail_ = 0;
    std::uint64_t lastRetireFence_ = 0;
    std::deque<Pending> pending_;
};

struct ReadWindow {
    std::uint64_t offset = 0;
    std::uint64_t size = 0;
};

inline std::optional<ReadWindow> makeReadWindow(std::uint64_t fileSize,
                                                 std::uint64_t offset,
                                                 std::uint64_t maxBytes) noexcept {
    if (offset > fileSize || maxBytes == 0) return std::nullopt;
    return ReadWindow{offset, std::min(fileSize - offset, maxBytes)};
}

struct PipelineIdentity {
    std::uint32_t vendorId = 0;
    std::uint32_t deviceId = 0;
    std::uint32_t driverVersion = 0;
    std::uint32_t apiVersion = 0;
    std::uint32_t rendererAbi = 0;
    std::uint64_t shaderSetHash = 0;

    bool operator==(const PipelineIdentity&) const noexcept = default;
};

inline std::uint64_t pipelineIdentityHash(const PipelineIdentity& i) noexcept {
    // Stable FNV-1a over explicitly serialized scalar fields.
    const std::uint32_t words[] = {i.vendorId, i.deviceId, i.driverVersion,
                                   i.apiVersion, i.rendererAbi};
    std::uint64_t h = 14695981039346656037ull;
    auto mix = [&h](std::uint8_t b) { h = (h ^ b) * 1099511628211ull; };
    for (const auto word : words) {
        for (unsigned s = 0; s != 32; s += 8) mix(static_cast<std::uint8_t>(word >> s));
    }
    for (unsigned s = 0; s != 64; s += 8)
        mix(static_cast<std::uint8_t>(i.shaderSetHash >> s));
    return h;
}

} // namespace fuzzy

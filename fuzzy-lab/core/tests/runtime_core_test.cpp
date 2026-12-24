#include "fuzzy/runtime_core.hpp"

#include <cassert>
#include <cstdint>
#include <limits>

int main() {
    using namespace fuzzy;

    DeviceFeatureSet mali{};
    mali.apiVersion = 0x00403000u;
    mali.dynamicRendering = true;
    mali.synchronization2 = true;
    mali.textureCompressionBC = false;
    mali.textureCompressionASTC_LDR = true;
    mali.sparseBinding = false;
    mali.geometryShader = false;
    mali.tessellationShader = false;
    const FeaturePlan plan = makeFeaturePlan(mali);
    assert(plan.useDynamicRendering);
    assert(plan.useSynchronization2);
    assert(plan.transcodeBCTexturesToASTC);
    assert(!plan.sampleBCTexturesDirectly);
    assert(!plan.enableSparseBinding);
    assert(!plan.enableGeometryShader);
    assert(!plan.enableTessellationShader);

    DeviceFeatureSet older{};
    older.apiVersion = 0x00402000u;
    older.dynamicRendering = true;
    older.synchronization2 = true;
    const FeaturePlan olderPlan = makeFeaturePlan(older);
    assert(!olderPlan.useDynamicRendering);
    assert(!olderPlan.useSynchronization2);

    assert(alignUp(65537, 65536).value() == 131072);
    assert(!alignUp(12, 0));
    assert(!alignUp(std::numeric_limits<std::uint64_t>::max(), 65536));

    MemoryBudget budget(2ull * MemoryBudget::kMiB, 8ull * MemoryBudget::kMiB);
    assert(budget.limit() == MemoryBudget::kMiB);
    assert(budget.reserve(MemoryClass::Textures, 512ull * 1024));
    assert(budget.reserve(MemoryClass::Geometry, 256ull * 1024));
    assert(!budget.reserve(MemoryClass::Other, 512ull * 1024));
    assert(budget.release(MemoryClass::Textures, 512ull * 1024));
    assert(!budget.release(MemoryClass::Textures, 1));
    assert(budget.used() == 256ull * 1024);

    UploadRing ring(256ull * 1024);
    auto first = ring.reserve(64ull * 1024, 64ull * 1024, 1, 0);
    assert(first && first->offset == 0);
    auto second = ring.reserve(64ull * 1024, 64ull * 1024, 2, 0);
    assert(second && second->offset == 64ull * 1024);
    auto third = ring.reserve(192ull * 1024, 64ull * 1024, 3, 0);
    assert(!third); // must not overwrite in-flight bytes
    ring.reclaim(1);
    third = ring.reserve(128ull * 1024, 64ull * 1024, 3, 1);
    assert(third && third->offset == 128ull * 1024);
    assert(ring.bytesInFlight() == 192ull * 1024);

    auto read = makeReadWindow(1000, 900, 4096);
    assert(read && read->size == 100);
    assert(!makeReadWindow(1000, 1001, 32));
    assert(!makeReadWindow(1000, 0, 0));

    PipelineIdentity a{0x13B5, 0x720, 1, 0x00403000, 7, 0x1234567890abcdefull};
    PipelineIdentity b = a;
    assert(a == b);
    assert(pipelineIdentityHash(a) == pipelineIdentityHash(b));
    b.driverVersion++;
    assert(!(a == b));
    assert(pipelineIdentityHash(a) != pipelineIdentityHash(b));

    return 0;
}

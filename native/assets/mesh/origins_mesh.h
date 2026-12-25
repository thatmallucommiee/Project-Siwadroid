#pragma once

#include "assets/mesh/static_mesh.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace siwadroid::assets {

// Parses a decompressed Assassin's Creed Origins MESH resource. The initial
// implementation deliberately supports the verified 20-byte vertex layout
// found in the supplied Egypt stone LOD0-LOD3 resources.
bool parseOriginsMeshResource(const std::vector<std::uint8_t>& bytes,
                              StaticMesh* mesh, std::string* error);

} // namespace siwadroid::assets

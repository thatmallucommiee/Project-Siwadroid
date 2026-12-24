#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace siwadroid::assets {
struct StaticMeshVertex { float position[3]{}; float normal[3]{}; float uv[2]{}; };
struct StaticMesh { std::vector<StaticMeshVertex> vertices; std::vector<std::uint32_t> indices; };
// SWDMESH1 is an engine-owned interchange format for a future verified Origins converter.
// It is not an Origins Forge decoder.
bool readStaticMesh(int fd, std::uint64_t fileSize, std::uint64_t offset,
                    std::uint64_t size, StaticMesh* result, std::string* error);
bool validateStaticMesh(const StaticMesh& mesh, std::string* error);
} // namespace siwadroid::assets

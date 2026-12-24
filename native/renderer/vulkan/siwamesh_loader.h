#pragma once
#include <android/asset_manager.h>
#include <cstdint>
#include <string>
#include <vector>
namespace siwadroid {
struct SiwaMeshVertex { float position[3]; float color[3]; float uv[2]; };
struct SiwaMeshData { std::vector<SiwaMeshVertex> vertices; std::vector<std::uint32_t> indices; };
bool loadSiwaMeshAsset(AAssetManager* assets, const char* path, SiwaMeshData* mesh, std::string* error);
}

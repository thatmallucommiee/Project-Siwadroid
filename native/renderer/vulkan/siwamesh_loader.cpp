#include "renderer/vulkan/siwamesh_loader.h"
#include <cmath>
#include <cstring>
#include <memory>
#include <utility>
namespace siwadroid {
namespace {
constexpr std::uint32_t kMaxVertices=1000000U, kMaxIndices=3000000U;
std::uint16_t read16(const std::uint8_t* p){return static_cast<std::uint16_t>(p[0]) | static_cast<std::uint16_t>(p[1])<<8U;}
std::uint32_t read32(const std::uint8_t* p){return static_cast<std::uint32_t>(p[0]) | static_cast<std::uint32_t>(p[1])<<8U | static_cast<std::uint32_t>(p[2])<<16U | static_cast<std::uint32_t>(p[3])<<24U;}
}
bool loadSiwaMeshAsset(AAssetManager* assets,const char* path,SiwaMeshData* mesh,std::string* error){
 auto fail=[&](const char* message){if(error)*error=message;return false;};
 if(!assets||!path||!mesh)return fail("SiwaMesh asset manager, path, or output is null");
 AAsset* raw=AAssetManager_open(assets,path,AASSET_MODE_BUFFER);
 if(!raw)return fail("SiwaMesh asset could not be opened");
 std::unique_ptr<AAsset,decltype(&AAsset_close)> asset(raw,AAsset_close);
 const off64_t length=AAsset_getLength64(asset.get());
 constexpr std::uint64_t header=16, vertexBytes=32, indexBytes=4;
 constexpr std::uint64_t maxBytes=header+static_cast<std::uint64_t>(kMaxVertices)*vertexBytes+static_cast<std::uint64_t>(kMaxIndices)*indexBytes;
 if(length<16||static_cast<std::uint64_t>(length)>maxBytes)return fail("SiwaMesh file length is outside supported bounds");
 std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
 const int bytesRead=AAsset_read(asset.get(),bytes.data(),bytes.size());
 if(bytesRead<0||static_cast<off64_t>(bytesRead)!=length)return fail("SiwaMesh asset read was incomplete");
 if(std::memcmp(bytes.data(),"SDM1",4)!=0||read16(bytes.data()+4)!=1||read16(bytes.data()+6)!=0)return fail("Unsupported SiwaMesh signature, version, or flags");
 const std::uint32_t vc=read32(bytes.data()+8),ic=read32(bytes.data()+12);
 if(vc==0||vc>kMaxVertices||ic==0||ic>kMaxIndices||ic%3U!=0U)return fail("SiwaMesh counts are outside supported bounds");
 const std::uint64_t expected=header+static_cast<std::uint64_t>(vc)*vertexBytes+static_cast<std::uint64_t>(ic)*indexBytes;
 if(expected!=bytes.size())return fail("SiwaMesh payload length does not match header");
 SiwaMeshData decoded;decoded.vertices.reserve(vc);decoded.indices.reserve(ic);
 for(std::uint32_t i=0;i<vc;++i){
  float v[8]{};std::memcpy(v,bytes.data()+header+static_cast<std::size_t>(i)*vertexBytes,vertexBytes);
  for(float f:v)if(!std::isfinite(f))return fail("SiwaMesh contains non-finite vertex data");
  decoded.vertices.push_back({{v[0],v[1],v[2]},{0.35F+0.65F*std::fabs(v[3]),0.35F+0.65F*std::fabs(v[4]),0.35F+0.65F*std::fabs(v[5])},{v[6],v[7]}});
 }
 const std::size_t offset=static_cast<std::size_t>(header+static_cast<std::uint64_t>(vc)*vertexBytes);
 for(std::uint32_t i=0;i<ic;++i){auto index=read32(bytes.data()+offset+static_cast<std::size_t>(i)*4U);if(index>=vc)return fail("SiwaMesh index is outside vertex array");decoded.indices.push_back(index);}
 *mesh=std::move(decoded);if(error)error->clear();return true;
}
}
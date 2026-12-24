#include "assets/mesh/static_mesh.h"
#include <array>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>
#include <sys/types.h>
#include <unistd.h>
namespace siwadroid::assets { namespace {
constexpr std::array<std::uint8_t,8> kMagic{'S','W','D','M','E','S','H','1'};
constexpr std::uint32_t kVersion=1, kStride=32, kMaxVertices=4'000'000, kMaxIndices=12'000'000;
constexpr std::uint64_t kHeader=32;
std::uint32_t u32(const std::uint8_t* p){return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8U)|(std::uint32_t(p[2])<<16U)|(std::uint32_t(p[3])<<24U);}
float f32(const std::uint8_t* p){const auto bits=u32(p);float v=0;std::memcpy(&v,&bits,4);return v;}
bool add(std::uint64_t a,std::uint64_t b,std::uint64_t* o){if(!o||b>UINT64_MAX-a)return false;*o=a+b;return true;}
bool mul(std::uint64_t a,std::uint64_t b,std::uint64_t* o){if(!o||(a&&b>UINT64_MAX/a))return false;*o=a*b;return true;}
bool readExact(int fd,std::uint64_t total,std::uint64_t off,void* dst,std::size_t len,std::string* err){
 if(!dst||off>total||std::uint64_t(len)>total-off){if(err)*err="Static-mesh read exceeds file bounds";return false;}
 const auto max=std::uint64_t(std::numeric_limits<off_t>::max());
 if(off>max||std::uint64_t(len)>max-off){if(err)*err="Static-mesh offset exceeds platform range";return false;}
 auto* out=static_cast<std::uint8_t*>(dst);std::size_t done=0;
 while(done<len){auto n=pread(fd,out+done,len-done,static_cast<off_t>(off+done));if(n<0&&errno==EINTR)continue;
 if(n<=0){if(err)*err=n==0?"Unexpected end of static mesh":"Static-mesh read failed (errno "+std::to_string(errno)+")";return false;}done+=std::size_t(n);}
 return true;
}
}
bool validateStaticMesh(const StaticMesh& m,std::string* e){
 if(m.vertices.empty()||m.indices.empty()){if(e)*e="Mesh must contain vertices and indices";return false;}
 if(m.vertices.size()>kMaxVertices||m.indices.size()>kMaxIndices){if(e)*e="Mesh exceeds geometry safety limits";return false;}
 if(m.indices.size()%3U){if(e)*e="Index count is not a triangle-list multiple";return false;}
 for(const auto& v:m.vertices){
  for(float x:v.position)if(!std::isfinite(x)){if(e)*e="Non-finite vertex position";return false;}
  float n2=0;for(float x:v.normal){if(!std::isfinite(x)){if(e)*e="Non-finite vertex normal";return false;}n2+=x*x;}
  if(n2<1.0e-12F){if(e)*e="Zero-length vertex normal";return false;}
  for(float x:v.uv)if(!std::isfinite(x)){if(e)*e="Non-finite texture coordinate";return false;}
 }
 for(auto i:m.indices)if(i>=m.vertices.size()){if(e)*e="Index outside vertex array";return false;}
 return true;
}
bool readStaticMesh(int fd,std::uint64_t total,std::uint64_t off,std::uint64_t size,StaticMesh* out,std::string* e){
 if(fd<0||!out){if(e)*e="Invalid static-mesh reader arguments";return false;}*out={};
 if(off>total||size>total-off||size<kHeader){if(e)*e="Mesh range is empty or outside file bounds";return false;}
 std::array<std::uint8_t,kHeader> h{};if(!readExact(fd,total,off,h.data(),h.size(),e))return false;
 for(std::size_t i=0;i<kMagic.size();++i)if(h[i]!=kMagic[i]){if(e)*e="Invalid SWDMESH1 signature";return false;}
 auto version=u32(h.data()+8), vc=u32(h.data()+12), ic=u32(h.data()+16), stride=u32(h.data()+20);
 if(version!=kVersion||stride!=kStride){if(e)*e="Unsupported mesh version or vertex stride";return false;}
 if(!vc||vc>kMaxVertices||!ic||ic>kMaxIndices||ic%3U){if(e)*e="Invalid mesh vertex/index counts";return false;}
 std::uint64_t vb=0,ib=0,expected=kHeader,vo=0,io=0;
 if(!mul(vc,kStride,&vb)||!mul(ic,4,&ib)||!add(expected,vb,&expected)||!add(expected,ib,&expected)||expected!=size){if(e)*e="Mesh payload size does not match declared counts";return false;}
 if(!add(off,kHeader,&vo)||!add(vo,vb,&io)){if(e)*e="Mesh payload offset overflow";return false;}
 std::vector<std::uint8_t> vbytes(static_cast<std::size_t>(vb)), ibytes(static_cast<std::size_t>(ib));
 if(!readExact(fd,total,vo,vbytes.data(),vbytes.size(),e)||!readExact(fd,total,io,ibytes.data(),ibytes.size(),e))return false;
 out->vertices.resize(vc);
 for(std::uint32_t i=0;i<vc;++i){const auto* p=vbytes.data()+std::size_t(i)*kStride;auto& v=out->vertices[i];
  for(std::size_t a=0;a<3;++a){v.position[a]=f32(p+a*4);v.normal[a]=f32(p+(a+3)*4);}
  for(std::size_t a=0;a<2;++a)v.uv[a]=f32(p+(a+6)*4);
 }
 out->indices.resize(ic);for(std::uint32_t i=0;i<ic;++i)out->indices[i]=u32(ibytes.data()+std::size_t(i)*4);
 if(!validateStaticMesh(*out,e)){*out={};return false;}return true;
}
} // namespace siwadroid::assets

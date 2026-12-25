#include "assets/mesh/origins_mesh.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace {
void put16(std::vector<std::uint8_t>& b,std::uint16_t v){b.push_back(v&255U);b.push_back((v>>8U)&255U);}
void put32(std::vector<std::uint8_t>& b,std::uint32_t v){for(int i=0;i<4;++i)b.push_back((v>>(i*8))&255U);}
void putI16(std::vector<std::uint8_t>& b,std::int16_t v){std::uint16_t x=0;std::memcpy(&x,&v,2);put16(b,x);}
void putI32(std::vector<std::uint8_t>& b,std::int32_t v){std::uint32_t x=0;std::memcpy(&x,&v,4);put32(b,x);}
std::vector<std::uint8_t> fixture(){
 std::vector<std::uint8_t>b;
 put32(b,0x415D9568U);put32(b,0);put32(b,4);b.insert(b.end(),{'T','E','S','T'});
 put32(b,0xFC9E1595U);b.resize(b.size()+22,0);
 putI32(b,20);putI32(b,0);putI32(b,0);b.resize(b.size()+29,0);
 put32(b,1);b.resize(b.size()+16,0);putI32(b,0);putI32(b,0);
 putI32(b,60);
 for(int i=0;i<3;++i){putI16(b,static_cast<std::int16_t>(i*100));putI16(b,0);putI16(b,0);putI16(b,1);putI16(b,0);putI16(b,32767);putI16(b,0);putI16(b,0);putI16(b,0);putI16(b,0);}
 b.resize(b.size()+8,0);putI32(b,6);put16(b,0);put16(b,1);put16(b,2);
 putI32(b,0);putI32(b,0);putI32(b,0);b.resize(b.size()+18,0);
 put32(b,1);put16(b,7);b.resize(b.size()+18,0);putI32(b,3);b.resize(b.size()+4,0);putI32(b,1);putI32(b,0);
 return b;
}
}
int main(){
 auto bytes=fixture();siwadroid::assets::StaticMesh mesh;std::string error;
 assert(siwadroid::assets::parseOriginsMeshResource(bytes,&mesh,&error));
 assert(mesh.vertices.size()==3);assert(mesh.indices.size()==3);
 assert(mesh.indices[0]==0&&mesh.indices[1]==1&&mesh.indices[2]==2);
 auto bad=bytes;bad[0]=0;
 assert(!siwadroid::assets::parseOriginsMeshResource(bad,&mesh,&error));
 std::cout<<"Origins mesh parser tests passed\n";
}

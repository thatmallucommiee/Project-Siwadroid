#include "assets/mesh/static_mesh.h"
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <vector>
#include <unistd.h>
namespace {
void u32(std::vector<std::uint8_t>& b,std::size_t o,std::uint32_t v){for(unsigned i=0;i<4;++i)b[o+i]=std::uint8_t(v>>(i*8U));}
void f32(std::vector<std::uint8_t>& b,std::size_t o,float v){std::uint32_t x=0;std::memcpy(&x,&v,4);u32(b,o,x);}
std::vector<std::uint8_t> fixture(){std::vector<std::uint8_t>b(32+3*32+12,0);const std::array<std::uint8_t,8>m{'S','W','D','M','E','S','H','1'};std::memcpy(b.data(),m.data(),8);u32(b,8,1);u32(b,12,3);u32(b,16,3);u32(b,20,32);
 const std::array<std::array<float,8>,3> vs{{{{-1,-1,0,0,0,1,0,0}},{{1,-1,0,0,0,1,1,0}},{{0,1,0,0,0,1,.5F,1}}}};
 for(std::size_t i=0;i<3;++i)for(std::size_t j=0;j<8;++j)f32(b,32+i*32+j*4,vs[i][j]);
 u32(b,128,0);u32(b,132,1);u32(b,136,2);return b;}
int temp(const std::vector<std::uint8_t>& b){char p[]="/tmp/swdmesh-XXXXXX";int fd=mkstemp(p);if(fd<0)return -1;unlink(p);std::size_t n=0;while(n<b.size()){auto w=write(fd,b.data()+n,b.size()-n);if(w<=0){close(fd);return -1;}n+=std::size_t(w);}return fd;}
bool check(bool c,const char* s){std::cout<<(c?"PASS: ":"FAIL: ")<<s<<'\n';return c;}
}
int main(){bool ok=true;auto b=fixture();auto fd=temp(b);if(fd<0)return 2;siwadroid::assets::StaticMesh mesh;std::string err;
 ok&=check(siwadroid::assets::readStaticMesh(fd,b.size(),0,b.size(),&mesh,&err),"reads SWDMESH1 triangle");close(fd);
 ok&=check(mesh.vertices.size()==3&&mesh.indices.size()==3,"preserves vertex/index arrays");
 auto bad=b;u32(bad,136,3);fd=temp(bad);if(fd<0)return 2;ok&=check(!siwadroid::assets::readStaticMesh(fd,bad.size(),0,bad.size(),&mesh,&err),"rejects out-of-range index");close(fd);
 bad=b;f32(bad,32,std::numeric_limits<float>::quiet_NaN());fd=temp(bad);if(fd<0)return 2;ok&=check(!siwadroid::assets::readStaticMesh(fd,bad.size(),0,bad.size(),&mesh,&err),"rejects non-finite position");close(fd);
 ok&=check(!siwadroid::assets::readStaticMesh(-1,b.size(),0,b.size(),&mesh,&err),"rejects invalid descriptor");
 ok&=check(!siwadroid::assets::readStaticMesh(0,b.size(),b.size()-4,32,&mesh,&err),"rejects out-of-range container");
 return ok?0:1;}

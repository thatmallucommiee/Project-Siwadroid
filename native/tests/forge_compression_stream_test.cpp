#include "assets/forge/forge_compression_stream.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#include <fcntl.h>
#include <unistd.h>

namespace {
constexpr std::uint8_t magic[8]{0x33,0xAA,0xFB,0x57,0x99,0xFA,0x04,0x10};
void put16(std::vector<std::uint8_t>& b, std::size_t p, std::uint16_t v) {
    b[p]=static_cast<std::uint8_t>(v); b[p+1]=static_cast<std::uint8_t>(v>>8U);
}
void put32(std::vector<std::uint8_t>& b, std::size_t p, std::uint32_t v) {
    for(unsigned i=0;i<4;++i)b[p+i]=static_cast<std::uint8_t>(v>>(8U*i));
}
void appendSection(std::vector<std::uint8_t>& b,
                   const std::vector<std::pair<std::uint32_t,std::uint32_t>>& chunks) {
    const auto start=b.size();
    b.resize(start+19+chunks.size()*8,0);
    std::memcpy(b.data()+start,magic,8);
    put16(b,start+8,2);
    b[start+10]=8;
    put32(b,start+11,0x80040000U);
    put32(b,start+15,static_cast<std::uint32_t>(chunks.size()));
    for(std::size_t i=0;i<chunks.size();++i) {
        put32(b,start+19+i*8,chunks[i].first);
        put32(b,start+23+i*8,chunks[i].second);
    }
    for(std::size_t i=0;i<chunks.size();++i) {
        const auto compressed=chunks[i].second;
        const auto p=b.size();
        b.resize(p+compressed+4,0x5A);
        put32(b,p+compressed,0xA1B2C300U+static_cast<std::uint32_t>(i));
    }
}
int makeFd(const std::vector<std::uint8_t>& b) {
    char name[]="/tmp/siwadroid-compression-test-XXXXXX";
    int fd=mkstemp(name); if(fd<0)return -1; unlink(name);
    std::size_t done=0;
    while(done<b.size()){const auto n=pwrite(fd,b.data()+done,b.size()-done,static_cast<off_t>(done));if(n<=0){close(fd);return -1;}done+=static_cast<std::size_t>(n);}
    return fd;
}
bool expect(bool ok,const char* label){if(!ok)std::cerr<<"FAIL: "<<label<<'\n';else std::cout<<"PASS: "<<label<<'\n';return ok;}
}
int main(){
    bool ok=true;
    std::vector<std::uint8_t> bytes;
    appendSection(bytes,{{262144,1200},{4096,80}});
    appendSection(bytes,{{8192,256}});
    int fd=makeFd(bytes);
    siwadroid::assets::ForgeCompressionStream report{};
    std::string error;
    const bool parsed=siwadroid::assets::inspectForgeCompressionStream(fd,bytes.size(),0,bytes.size(),&report,&error);
    ok &= expect(parsed,"parses concatenated Origins-era Kraken sections");
    ok &= expect(report.sections.size()==2 && report.sections[0].blockCount==2 &&
                 report.sections[1].blockCount==1,"retains each section and chunk boundary");
    ok &= expect(report.decodedBytes==274432 && report.compressedBytes==1536,
                 "sums decoded and compressed chunk sizes");
    ok &= expect(report.sections[0].chunks[0].trailer==0xA1B2C300U,
                 "preserves opaque four-byte chunk trailer");
    close(fd);

    auto bad=bytes; bad[10]=7; fd=makeFd(bad);
    ok &= expect(!siwadroid::assets::inspectForgeCompressionStream(fd,bad.size(),0,bad.size(),&report,&error),
                 "rejects unsupported codec");
    close(fd);

    bad=bytes; put32(bad,15,0xFFFFFFFFU); fd=makeFd(bad);
    ok &= expect(!siwadroid::assets::inspectForgeCompressionStream(fd,bad.size(),0,bad.size(),&report,&error),
                 "rejects hostile chunk count");
    close(fd);

    bad=bytes; bad.pop_back(); fd=makeFd(bad);
    ok &= expect(!siwadroid::assets::inspectForgeCompressionStream(fd,bad.size(),0,bad.size(),&report,&error),
                 "rejects truncated final chunk trailer");
    close(fd);
    return ok?0:1;
}

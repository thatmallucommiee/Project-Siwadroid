#include "origins_forge_v28_index.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

using namespace siwadroid::origins;
namespace {
constexpr std::size_t kDescriptor = 0x500;
constexpr std::size_t kOffsetTable = 0x600;
constexpr std::size_t kMetadataTable = 0x700;
constexpr std::size_t kDataBoundary = 0x880;

void put32(std::vector<std::uint8_t>& b, std::size_t o, std::uint32_t v) {
    for (unsigned s=0; s<32; s+=8) b.at(o+s/8)=static_cast<std::uint8_t>(v>>s);
}
void put64(std::vector<std::uint8_t>& b, std::size_t o, std::uint64_t v) {
    for (unsigned s=0; s<64; s+=8) b.at(o+s/8)=static_cast<std::uint8_t>(v>>s);
}
bool readMemory(void* context, std::uint64_t offset, std::uint8_t* dst, std::size_t length) {
    const auto& b=*static_cast<const std::vector<std::uint8_t>*>(context);
    if (offset>b.size() || length>b.size()-static_cast<std::size_t>(offset)) return false;
    std::copy_n(b.data()+static_cast<std::size_t>(offset),length,dst);
    return true;
}
std::vector<std::uint8_t> makeArchive() {
    std::vector<std::uint8_t> b(0x1000,0);
    const std::uint8_t sig[]={'s','c','i','m','i','t','a','r',0};
    std::copy(std::begin(sig),std::end(sig),b.begin());
    put32(b,9,28);
    put32(b,0x41a,2);
    put32(b,0x43e,static_cast<std::uint32_t>(kDescriptor));
    put32(b,kDescriptor,2);
    put64(b,kDescriptor+8,kOffsetTable);
    put64(b,kDescriptor+16,UINT64_MAX);
    put32(b,kDescriptor+32,static_cast<std::uint32_t>(kMetadataTable));
    put32(b,kDescriptor+40,static_cast<std::uint32_t>(kDataBoundary));

    put64(b,kOffsetTable,0x900);
    put64(b,kOffsetTable+8,0x1122334455667788ULL);
    put32(b,kOffsetTable+16,12);
    put64(b,kOffsetTable+20,0x920);
    put64(b,kOffsetTable+28,0x8877665544332211ULL);
    put32(b,kOffsetTable+36,24);

    put32(b,kMetadataTable,12);
    put64(b,kMetadataTable+4,0x1020304050607080ULL);
    put32(b,kMetadataTable+40,7);
    const std::string name="EGY_RUI_Block_Stone_02A";
    std::copy(name.begin(),name.end(),b.begin()+static_cast<std::ptrdiff_t>(kMetadataTable+44));
    put32(b,kMetadataTable+192,24);
    put64(b,kMetadataTable+196,0x8877665544332211ULL);
    put32(b,kMetadataTable+232,9);
    const std::string name2="Egypt_Test_Texture";
    std::copy(name2.begin(),name2.end(),b.begin()+static_cast<std::ptrdiff_t>(kMetadataTable+236));
    for (std::size_t i=0;i<12;++i) b[0x900+i]=static_cast<std::uint8_t>(i+1);
    for (std::size_t i=0;i<24;++i) b[0x920+i]=static_cast<std::uint8_t>(0xa0+i);
    return b;
}
bool check(bool ok,const char* label) {
    if (!ok) std::cerr<<"FAIL: "<<label<<'\n';
    return ok;
}
struct VisitResults {
    std::uint32_t count{};
    std::vector<std::string> names;
};
bool collectEntry(void* context,const ForgeV28Entry& entry) {
    auto* results=static_cast<VisitResults*>(context);
    ++results->count;
    results->names.push_back(entry.name);
    return true;
}
bool stopAfterFirst(void* context,const ForgeV28Entry&) {
    auto* results=static_cast<VisitResults*>(context);
    ++results->count;
    return false;
}
}
int main() {
    auto bytes=makeArchive();
    ForgeV28Index index{};
    ForgeV28Entry entry{};
    std::vector<std::uint8_t> payload;
    std::string error;

    if (!check(parseOriginsForgeV28Index(bytes.size(),readMemory,&bytes,&index,&error),
               "valid v28 index parses")) { std::cerr<<error<<'\n'; return 1; }
    if (!check(index.entryCount==2 && index.offsetTableOffset==kOffsetTable &&
               index.metadataTableOffset==kMetadataTable && index.dataBoundary==kDataBoundary,
               "index offsets and entry count")) return 1;

    VisitResults visited{};
    if (!check(visitOriginsForgeV28Entries(index,readMemory,&bytes,
               collectEntry,&visited,&error),"batched entry visitor runs")) return 1;
    if (!check(visited.count==2 && visited.names[0]=="EGY_RUI_Block_Stone_02A" &&
               visited.names[1]=="Egypt_Test_Texture","batched visitor decodes every name")) return 1;
    VisitResults stopped{};
    if (!check(visitOriginsForgeV28Entries(index,readMemory,&bytes,
               stopAfterFirst,&stopped,&error),"visitor supports early stop")) return 1;
    if (!check(stopped.count==1,"visitor stops after requested entry")) return 1;
    if (!check(findOriginsForgeV28Entry(index,readMemory,&bytes,"EGY_RUI_Block_Stone_02A",&entry,&error),
               "exact resource lookup")) { std::cerr<<error<<'\n'; return 1; }
    if (!check(entry.index==0 && entry.resourceOffset==0x900 &&
               entry.resourceId==0x1122334455667788ULL && entry.storedSize==12 &&
               entry.umac==0x1020304050607080ULL && entry.metadataField40==7,
               "resource metadata decoded")) return 1;
    if (!check(readOriginsForgeV28Resource(index,entry,readMemory,&bytes,64,&payload,&error),
               "bounded resource read")) return 1;
    if (!check(payload.size()==12 && payload.front()==1 && payload.back()==12,
               "resource payload matches source")) return 1;
    if (!check(!readOriginsForgeV28Resource(index,entry,readMemory,&bytes,11,&payload,&error),
               "caller memory cap enforced")) return 1;
    if (!check(!findOriginsForgeV28Entry(index,readMemory,&bytes,"missing",&entry,&error),
               "missing name rejected")) return 1;

    auto bad=bytes; bad[0]='x';
    if (!check(!parseOriginsForgeV28Index(bad.size(),readMemory,&bad,&index,&error),
               "bad signature rejected")) return 1;
    bad=bytes; put32(bad,9,27);
    if (!check(!parseOriginsForgeV28Index(bad.size(),readMemory,&bad,&index,&error),
               "wrong version rejected")) return 1;
    bad=bytes; put32(bad,kDescriptor,1);
    if (!check(!parseOriginsForgeV28Index(bad.size(),readMemory,&bad,&index,&error),
               "chunk count mismatch rejected")) return 1;
    bad=bytes; put64(bad,kDescriptor+16,0x700);
    if (!check(!parseOriginsForgeV28Index(bad.size(),readMemory,&bad,&index,&error),
               "multi-chunk archive rejected")) return 1;
    bad=bytes; put32(bad,kMetadataTable,13);
    if (!check(parseOriginsForgeV28Index(bad.size(),readMemory,&bad,&index,&error),
               "index metadata remains lazily validated")) return 1;
    if (!check(!readOriginsForgeV28Entry(index,readMemory,&bad,0,&entry,&error),
               "entry metadata size mismatch rejected")) return 1;

    bad=bytes;
    const std::string duplicateName="EGY_RUI_Block_Stone_02A";
    std::copy(duplicateName.begin(),duplicateName.end(),
              bad.begin()+static_cast<std::ptrdiff_t>(kMetadataTable+192+44));
    if (!check(!findOriginsForgeV28Entry(index,readMemory,&bad,"EGY_RUI_Block_Stone_02A",&entry,&error),
               "duplicate exact resource names rejected")) return 1;

    std::cout<<"Origins Forge v28 index tests passed.\n";
    return 0;
}

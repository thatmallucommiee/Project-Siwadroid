#include "havok_tagfile.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

using siwadroid::havok::TagfileInfo;
using siwadroid::havok::TagfileLayout;
using siwadroid::havok::inspectTagfile;
using siwadroid::havok::parseTagfileLayout;
using siwadroid::havok::findTagfileField;

namespace {
std::vector<std::uint8_t> section(const char* signature,
                                  const std::vector<std::uint8_t>& payload,
                                  std::uint8_t flags) {
    const std::uint32_t size = static_cast<std::uint32_t>(payload.size() + 8U);
    std::vector<std::uint8_t> out(8U + payload.size());
    out[0] = static_cast<std::uint8_t>(((flags & 0x03U) << 6U) | ((size >> 24U) & 0x3fU));
    out[1] = static_cast<std::uint8_t>(size >> 16U);
    out[2] = static_cast<std::uint8_t>(size >> 8U);
    out[3] = static_cast<std::uint8_t>(size);
    std::copy_n(signature, 4, reinterpret_cast<char*>(out.data() + 4U));
    std::copy(payload.begin(), payload.end(), out.begin() + 8);
    return out;
}
void append(std::vector<std::uint8_t>& into, const std::vector<std::uint8_t>& part) {
    into.insert(into.end(), part.begin(), part.end());
}
void packed(std::vector<std::uint8_t>& out, std::uint64_t value) {
    if (value <= 0x7fU) {
        out.push_back(static_cast<std::uint8_t>(value));
    } else if (value <= 0x3fffU) {
        out.push_back(static_cast<std::uint8_t>(0x80U | (value >> 8U)));
        out.push_back(static_cast<std::uint8_t>(value));
    } else if (value <= 0x1fffffU) {
        out.push_back(static_cast<std::uint8_t>(0xc0U | (value >> 16U)));
        out.push_back(static_cast<std::uint8_t>(value >> 8U));
        out.push_back(static_cast<std::uint8_t>(value));
    } else {
        std::cerr << "test packed integer is too large\n";
        std::abort();
    }
}
void le32(std::vector<std::uint8_t>& out,std::uint32_t value) {
    for(unsigned shift=0;shift<32;shift+=8) out.push_back(static_cast<std::uint8_t>(value>>shift));
}
void appendFloat(std::vector<std::uint8_t>& out,float value) {
    std::uint32_t bits=0;
    std::memcpy(&bits,&value,sizeof(bits));
    le32(out,bits);
}
bool check(bool condition, const char* label) {
    if (!condition) std::cerr << "FAIL: " << label << '\n';
    return condition;
}
std::vector<std::uint8_t> makeTagfile() {
    const std::vector<std::uint8_t> sdk{'2','0','1','6','0','2','0','0'};
    std::vector<std::uint8_t> data;
    le32(data,42); // Root.value
    le32(data,2);  // Root.vertices -> ITEM 2
    for(unsigned i=0;i<12;++i) data.push_back(0); // remaining hkArray slot bytes
    data.push_back(0x00); data.push_back(0x3c); // binary16 1.0
    data.push_back(0); data.push_back(0); // Root alignment padding
    appendFloat(data,1.0F); appendFloat(data,2.0F); appendFloat(data,3.0F);
    appendFloat(data,4.0F); appendFloat(data,5.0F); appendFloat(data,6.0F);
    appendFloat(data,7.0F); appendFloat(data,8.0F); appendFloat(data,9.0F);

    const std::vector<std::uint8_t> typeStrings{
        0,'R','o','o','t',0,'i','n','t','3','2',0,
        'h','k','A','r','r','a','y',0,'t',0,
        'V','e','r','t','e','x',0,'f','l','o','a','t','3','2',0,
        'h','a','l','f',0
    };
    const std::vector<std::uint8_t> fieldStrings{
        0,'v','a','l','u','e',0,'v','e','r','t','i','c','e','s',0,
        'x',0,'y',0,'z',0,'w','e','i','g','h','t',0
    };

    std::vector<std::uint8_t> typeNames;
    packed(typeNames,7); // null, Root, int32, hkArray<Vertex>, Vertex, float32, half
    packed(typeNames,1); packed(typeNames,0); // Root
    packed(typeNames,2); packed(typeNames,0); // int32
    packed(typeNames,3); packed(typeNames,1); // hkArray<T>
    packed(typeNames,4); packed(typeNames,4); // T=Vertex
    packed(typeNames,5); packed(typeNames,0); // Vertex
    packed(typeNames,6); packed(typeNames,0); // float32
    packed(typeNames,7); packed(typeNames,0); // half

    std::vector<std::uint8_t> typeBodies;
    packed(typeBodies,1); // Root
    packed(typeBodies,0); // parent
    packed(typeBodies,1U|8U|32U); // format, size/alignment, fields
    packed(typeBodies,7); // class format
    packed(typeBodies,24); // Root size
    packed(typeBodies,4); // Root alignment
    packed(typeBodies,3); // three fields
    packed(typeBodies,1); packed(typeBodies,0x20); packed(typeBodies,0); packed(typeBodies,2);
    packed(typeBodies,2); packed(typeBodies,0x20); packed(typeBodies,4); packed(typeBodies,3);
    packed(typeBodies,6); packed(typeBodies,0x20); packed(typeBodies,20); packed(typeBodies,6);

    packed(typeBodies,2); // int32
    packed(typeBodies,0);
    packed(typeBodies,1U|8U);
    packed(typeBodies,2U|(32U<<10U));
    packed(typeBodies,4);
    packed(typeBodies,4);

    packed(typeBodies,3); // hkArray<Vertex>
    packed(typeBodies,0);
    packed(typeBodies,1U|2U|8U);
    packed(typeBodies,8); // dynamic array format
    packed(typeBodies,4); // subtype Vertex
    packed(typeBodies,16); // 64-bit hkArray slot
    packed(typeBodies,8);

    packed(typeBodies,4); // Vertex struct
    packed(typeBodies,0);
    packed(typeBodies,1U|8U|32U);
    packed(typeBodies,7);
    packed(typeBodies,12);
    packed(typeBodies,4);
    packed(typeBodies,3);
    packed(typeBodies,3); packed(typeBodies,0x20); packed(typeBodies,0); packed(typeBodies,5);
    packed(typeBodies,4); packed(typeBodies,0x20); packed(typeBodies,4); packed(typeBodies,5);
    packed(typeBodies,5); packed(typeBodies,0x20); packed(typeBodies,8); packed(typeBodies,5);

    packed(typeBodies,5); // float32
    packed(typeBodies,0);
    packed(typeBodies,1U|8U);
    packed(typeBodies,0x174605);
    packed(typeBodies,4);
    packed(typeBodies,4);

    packed(typeBodies,6); // half
    packed(typeBodies,0);
    packed(typeBodies,1U|8U);
    packed(typeBodies,0x74605);
    packed(typeBodies,2);
    packed(typeBodies,2);

    std::vector<std::uint8_t> typeChildren;
    append(typeChildren,section("TSTR",typeStrings,1));
    append(typeChildren,section("FSTR",fieldStrings,1));
    append(typeChildren,section("TNAM",typeNames,1));
    append(typeChildren,section("TBOD",typeBodies,1));

    std::vector<std::uint8_t> itemTable(12,0); // null item
    itemTable.insert(itemTable.end(),{1,0,0,0x10}); // item 1: Root object
    le32(itemTable,0); le32(itemTable,1);
    itemTable.insert(itemTable.end(),{4,0,0,0x20}); // item 2: three Vertex elements
    le32(itemTable,24); le32(itemTable,3);
    std::vector<std::uint8_t> indexChildren;
    append(indexChildren,section("ITEM",itemTable,1));

    std::vector<std::uint8_t> rootChildren;
    append(rootChildren,section("SDKV",sdk,1));
    append(rootChildren,section("DATA",data,1));
    append(rootChildren,section("TYPE",typeChildren,0));
    append(rootChildren,section("INDX",indexChildren,0));
    return section("TAG0",rootChildren,0);
}
}

int main() {
    const auto bytes = makeTagfile();
    TagfileInfo info{};
    std::string error;
    if (!check(inspectTagfile(bytes, &info, &error), "valid Havok tagfile parses")) {
        std::cerr << error << '\n';
        return 1;
    }
    if (!check(info.sdkVersion == std::array<char,8>{'2','0','1','6','0','2','0','0'},
               "SDKV version is recovered")) return 1;
    if (!check(info.supportedSdkVersion, "2016.2 SDK version is supported")) return 1;
    if (!check(info.typeSectionCount == 1 && info.dataSectionCount == 1 &&
               info.itemSectionCount == 1 && info.patchSectionCount == 0,
               "required sections counted")) return 1;
    if (!check(info.typeStringSectionCount == 1 && info.typeBodySectionCount == 1,
               "type-name and type-body sections counted")) return 1;
    if (!check(info.sectionCount == 10, "all root and child sections counted")) return 1;

    TagfileLayout layout{};
    if (!check(parseTagfileLayout(bytes,&layout,&error),"type and item metadata parse")) {
        std::cerr << error << '\n';
        return 1;
    }
    if (!check(layout.types.size()==7 && layout.items.size()==3,"type and item counts recovered")) return 1;
    if (!check(layout.types[1].name=="Root" && layout.types[1].fields.size()==2,
               "Root class and field metadata recovered")) return 1;
    if (!check(layout.types[4].name=="Vertex" && layout.types[4].fields.size()==3,
               "Vertex class and field metadata recovered")) return 1;
    if (!check(layout.items[1].typeIndex==1 && layout.items[1].count==1 &&
               layout.items[1].kind==0x10 && layout.items[2].typeIndex==4 &&
               layout.items[2].count==3 && layout.items[2].kind==0x20,
               "root object and Vertex run items recovered")) return 1;

    siwadroid::havok::TagfileField rootField{};
    if (!check(findTagfileField(layout,1,"value",&rootField,&error),
               "field lookup succeeds")) return 1;
    if (!check(rootField.typeIndex==2,"field lookup returns matching type")) return 1;

    siwadroid::havok::TagfileValueRef rootValue{};
    if (!check(siwadroid::havok::locateTagfileItemField(
                   layout,bytes,1,"value",&rootValue,&error),
               "object field location resolves into DATA")) return 1;
    std::uint64_t integerValue=0;
    if (!check(siwadroid::havok::readTagfileUnsigned(
                   layout,bytes,rootValue,&integerValue,&error),
               "typed integer field reads")) return 1;
    if (!check(integerValue==42,"typed integer field value matches DATA")) return 1;
    siwadroid::havok::TagfileValueRef halfValue{};
    if (!check(siwadroid::havok::locateTagfileItemField(
                   layout,bytes,1,"weight",&halfValue,&error),
               "binary16 field location resolves")) return 1;
    float halfFloat=0.0F;
    if (!check(siwadroid::havok::readTagfileFloat(
                   layout,bytes,halfValue,&halfFloat,&error),
               "binary16 field converts to float")) return 1;
    if (!check(halfFloat==1.0F,"binary16 1.0 converts exactly")) return 1;

    siwadroid::havok::TagfileArrayRef vertices{};
    if (!check(siwadroid::havok::readTagfileArrayField(
                   layout,bytes,1,"vertices",&vertices,&error),
               "dynamic Havok array reference resolves")) {
        std::cerr << error << '\n';
        return 1;
    }
    if (!check(vertices.itemIndex==2 && vertices.elementTypeIndex==4 &&
               vertices.count==3,"Havok array count and element type recovered")) return 1;

    siwadroid::havok::TagfileValueRef secondVertex{};
    if (!check(siwadroid::havok::locateTagfileArrayElement(
                   layout,vertices,1,&secondVertex,&error),
               "Havok array element offset resolves")) return 1;
    siwadroid::havok::TagfileValueRef secondVertexY{};
    if (!check(siwadroid::havok::locateTagfileArrayElementField(
                   layout,bytes,vertices,1,"y",&secondVertexY,&error),
               "Havok array-struct member resolves")) {
        std::cerr << error << '\n';
        return 1;
    }
    float secondY=0.0F;
    if (!check(siwadroid::havok::readTagfileFloat(
                   layout,bytes,secondVertexY,&secondY,&error),
               "Havok array-struct float reads")) {
        std::cerr << error << '\n';
        return 1;
    }
    if (!check(secondY==5.0F,"Havok array-struct float value matches DATA")) return 1;

    auto bad = bytes;
    bad[0] = 0; bad[1] = 0; bad[2] = 0; bad[3] = 7;
    if (!check(!inspectTagfile(bad, &info, &error), "undersized root rejected")) return 1;
    bad = bytes;
    bad[0] = 0; bad[1] = 0; bad[2] = 0; bad[3] = 8;
    if (!check(!inspectTagfile(bad, &info, &error), "root too short for tagfile rejected")) return 1;
    bad = bytes;
    bad[12] = 'X';
    if (!check(!inspectTagfile(bad, &info, &error), "invalid child section rejected")) return 1;

    bad = bytes;
    const std::string unsupported = "20240100";
    const auto where = std::search(bad.begin(), bad.end(), "20160200", "20160200" + 8);
    if (where == bad.end()) return 1;
    std::copy(unsupported.begin(), unsupported.end(), where);
    if (!check(inspectTagfile(bad, &info, &error), "unknown SDK remains structurally parseable")) return 1;
    if (!check(!info.supportedSdkVersion, "unknown SDK reported as unsupported")) return 1;

    std::cout << "Havok TAG0 array-struct tests passed.\n";
    return 0;
}

#include "havok_tagfile.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <string_view>
#include <utility>

namespace siwadroid::havok {
namespace {
constexpr std::size_t kHeaderBytes = 8;
constexpr std::uint32_t kMaxSections = 4096;
constexpr std::uint32_t kMaxTypes = 1'000'000;
constexpr std::uint32_t kMaxItems = 4'000'000;
constexpr unsigned kMaxDepth = 8;

struct SectionView {
    std::size_t offset{};
    std::size_t size{};
    std::uint8_t flags{};
    std::array<char, 4> signature{};
    std::span<const std::uint8_t> payload;
};

bool fail(std::string* error, const char* message) {
    if (error) *error = message;
    return false;
}
std::uint32_t beSize(const std::uint8_t* p) {
    return (static_cast<std::uint32_t>(p[0] & 0x3fU) << 24U) |
           (static_cast<std::uint32_t>(p[1]) << 16U) |
           (static_cast<std::uint32_t>(p[2]) << 8U) |
           static_cast<std::uint32_t>(p[3]);
}
std::uint32_t le32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}
bool readSection(std::span<const std::uint8_t> bytes, std::size_t base,
                 std::size_t offset, SectionView* out, std::string* error) {
    if (!out) return fail(error, "Havok section output is null");
    if (offset > bytes.size() || bytes.size() - offset < kHeaderBytes)
        return fail(error, "Havok section header is truncated");
    const auto* h = bytes.data() + offset;
    const std::uint32_t size = beSize(h);
    if (size < kHeaderBytes) return fail(error, "Havok section size is smaller than its header");
    if (size > bytes.size() - offset) return fail(error, "Havok section exceeds its parent range");
    out->offset = base + offset;
    out->size = size;
    out->flags = static_cast<std::uint8_t>(h[0] >> 6U);
    std::copy_n(reinterpret_cast<const char*>(h + 4U), 4, out->signature.begin());
    out->payload = bytes.subspan(offset + kHeaderBytes, size - kHeaderBytes);
    return true;
}
bool parseChildren(std::span<const std::uint8_t> bytes, std::size_t base,
                   std::vector<SectionView>* out, std::string* error) {
    if (!out) return fail(error, "Havok child-section output is null");
    out->clear();
    std::size_t cursor = 0;
    while (cursor < bytes.size()) {
        SectionView child{};
        if (!readSection(bytes, base, cursor, &child, error)) return false;
        if (out->size() >= kMaxSections) return fail(error, "Havok section count exceeds safety limit");
        out->push_back(child);
        cursor += child.size;
    }
    return cursor == bytes.size() || fail(error, "Havok child sections do not consume their parent exactly");
}
bool collectSections(const SectionView& parent, unsigned depth, TagfileInfo* info,
                     std::uint32_t* count, unsigned* sdkCount, std::string* error) {
    if (depth > kMaxDepth) return fail(error, "Havok section nesting exceeds safety limit");
    std::vector<SectionView> children;
    if (!parseChildren(parent.payload, parent.offset + kHeaderBytes, &children, error)) return false;
    for (const auto& s : children) {
        if (*count >= kMaxSections) return fail(error, "Havok section count exceeds safety limit");
        ++*count;
        if (s.signature == std::array<char,4>{'T','Y','P','E'} ||
            s.signature == std::array<char,4>{'T','C','R','F'}) ++info->typeSectionCount;
        if (s.signature == std::array<char,4>{'D','A','T','A'}) ++info->dataSectionCount;
        if (s.signature == std::array<char,4>{'I','T','E','M'}) ++info->itemSectionCount;
        if (s.signature == std::array<char,4>{'P','T','C','H'}) ++info->patchSectionCount;
        if (s.signature == std::array<char,4>{'T','S','T','R'} ||
            s.signature == std::array<char,4>{'T','S','T','1'}) ++info->typeStringSectionCount;
        if (s.signature == std::array<char,4>{'T','B','O','D'} ||
            s.signature == std::array<char,4>{'T','B','D','Y'}) ++info->typeBodySectionCount;
        if (s.signature == std::array<char,4>{'S','D','K','V'}) {
            ++*sdkCount;
            if (*sdkCount != 1 || s.payload.size() != info->sdkVersion.size())
                return fail(error, "Havok SDKV section is duplicated or has an invalid size");
            std::copy(s.payload.begin(), s.payload.end(), info->sdkVersion.begin());
        }
        if (s.flags == 0 && !collectSections(s, depth + 1, info, count, sdkCount, error))
            return false;
    }
    return true;
}
bool supportedSdk(const std::array<char,8>& v) {
    return v == std::array<char,8>{'2','0','1','5','0','1','0','0'} ||
           v == std::array<char,8>{'2','0','1','6','0','2','0','0'} ||
           v == std::array<char,8>{'2','0','1','8','0','1','0','0'};
}

struct Cursor {
    std::span<const std::uint8_t> bytes;
    std::size_t pos{};
    bool take(std::size_t n, const std::uint8_t** out) {
        if (!out || pos > bytes.size() || n > bytes.size() - pos) return false;
        *out = bytes.data() + pos;
        pos += n;
        return true;
    }
    bool packed(std::uint64_t* out) {
        const std::uint8_t* p = nullptr;
        if (!take(1, &p) || !out) return false;
        const std::uint8_t first = *p;
        unsigned remain = 0;
        std::uint8_t mask = 0;
        if (first <= 0x7fU) { remain=0; mask=0x7fU; }
        else if (first <= 0xbfU) { remain=1; mask=0x3fU; }
        else if (first <= 0xdfU) { remain=2; mask=0x1fU; }
        else if (first <= 0xe7U) { remain=3; mask=7U; }
        else if (first <= 0xefU) { remain=4; mask=7U; }
        else if (first <= 0xf7U) { remain=7; mask=7U; }
        else if (first == 0xf8U) { remain=5; mask=0; }
        else if (first == 0xf9U) { remain=8; mask=0; }
        else return false;
        if (remain > 8 || pos > bytes.size() || remain > bytes.size() - pos) return false;
        std::uint64_t value = first & mask;
        for (unsigned i=0;i<remain;++i) value=(value<<8U)|bytes[pos++];
        *out=value;
        return true;
    }
    bool index(std::uint32_t* out) {
        std::uint64_t value=0;
        if(!packed(&value)||value>UINT32_MAX||!out) return false;
        *out=static_cast<std::uint32_t>(value);
        return true;
    }
    bool zerosToEnd() {
        for(;pos<bytes.size();++pos) if(bytes[pos]!=0) return false;
        return true;
    }
};
bool required(const std::vector<SectionView>& sections, std::string_view first,
              std::string_view alternative, SectionView* out, std::string* error) {
    if (!out) return fail(error,"Havok required-section output is null");
    bool found=false;
    for(const auto& s:sections) {
        const std::string_view sig(s.signature.data(),4);
        if(sig!=first && sig!=alternative) continue;
        if(found) return fail(error,"Havok required section is duplicated");
        *out=s; found=true;
    }
    return found || fail(error,"Havok required section is missing");
}
bool stringTable(const SectionView& section,std::vector<std::string>* out,std::string* error) {
    if(!out) return fail(error,"Havok string-table output is null");
    out->clear();
    if(section.payload.empty()||section.payload.back()!=0)
        return fail(error,"Havok string table is not NUL terminated");
    std::size_t start=0;
    for(std::size_t i=0;i+1<section.payload.size();++i) {
        if(section.payload[i]==0) {
            out->emplace_back(reinterpret_cast<const char*>(section.payload.data()+start),i-start);
            start=i+1;
        }
    }
    if(start<section.payload.size()-1)
        out->emplace_back(reinterpret_cast<const char*>(section.payload.data()+start),
                          section.payload.size()-1-start);
    return true;
}
bool stringAt(const std::vector<std::string>& table,std::uint32_t index,
              std::string* out,std::string* error) {
    if(!out||index>=table.size()) return fail(error,"Havok string index is out of bounds");
    *out=table[index];
    return true;
}
bool parseTypeTable(const SectionView& typeSection,std::vector<TagfileType>* out,
                    std::string* error) {
    if(!out||typeSection.flags!=0) return fail(error,"Havok TYPE section must be a container");
    std::vector<SectionView> children;
    if(!parseChildren(typeSection.payload,typeSection.offset+kHeaderBytes,&children,error)) return false;
    for(const auto& s:children) {
        const std::string_view sig(s.signature.data(),4);
        const bool known=sig=="TPTR"||sig=="TSTR"||sig=="TST1"||sig=="TNAM"||
            sig=="TNA1"||sig=="FSTR"||sig=="FST1"||sig=="TBOD"||sig=="TBDY"||
            sig=="THSH"||sig=="TPAD";
        if(!known) return fail(error,"Unknown Havok TYPE child section");
        if((sig=="TPTR"||sig=="TPAD")&&
           std::any_of(s.payload.begin(),s.payload.end(),[](auto b){return b!=0;}))
            return fail(error,"Nonzero Havok TYPE padding or pointer table");
    }
    SectionView tstrings{}, fstrings{}, names{}, bodies{};
    if(!required(children,"TSTR","TST1",&tstrings,error)||
       !required(children,"FSTR","FST1",&fstrings,error)||
       !required(children,"TNAM","TNA1",&names,error)||
       !required(children,"TBOD","TBDY",&bodies,error)) return false;
    std::vector<std::string> typeNames,fieldNames;
    if(!stringTable(tstrings,&typeNames,error)||!stringTable(fstrings,&fieldNames,error)) return false;

    Cursor namesCursor{names.payload};
    std::uint32_t typeCount=0;
    if(!namesCursor.index(&typeCount)||typeCount<2||typeCount>kMaxTypes)
        return fail(error,"Havok type count is outside safety bounds");
    out->assign(typeCount,TagfileType{});
    for(std::uint32_t i=1;i<typeCount;++i) {
        std::uint32_t nameIndex=0,paramCount=0;
        if(!namesCursor.index(&nameIndex)||!stringAt(typeNames,nameIndex,&(*out)[i].name,error)||
           !namesCursor.index(&paramCount)||paramCount>typeCount)
            return fail(error,"Malformed Havok type name/parameter list");
        for(std::uint32_t p=0;p<paramCount;++p) {
            std::uint32_t paramName=0; std::uint64_t paramValue=0; std::string ignored;
            if(!namesCursor.index(&paramName)||!stringAt(typeNames,paramName,&ignored,error)||
               !namesCursor.packed(&paramValue))
                return fail(error,"Malformed Havok type template parameters");
        }
    }
    if(!namesCursor.zerosToEnd()) return fail(error,"Nonzero padding after Havok type names");

    Cursor bodyCursor{bodies.payload};
    std::vector<bool> seen(typeCount,false);
    while(bodyCursor.pos<bodyCursor.bytes.size()) {
        std::uint32_t index=0;
        if(!bodyCursor.index(&index)) return fail(error,"Malformed Havok type-body index");
        if(index==0) continue;
        if(index>=typeCount||seen[index]) return fail(error,"Havok type-body index is duplicate or out of range");
        seen[index]=true;
        auto& t=(*out)[index];
        std::uint64_t flags=0;
        if(!bodyCursor.index(&t.parent)||!bodyCursor.packed(&flags)||flags>127)
            return fail(error,"Malformed Havok type-body header or flags");
        t.flags=flags;
        if(flags&1U) { if(!bodyCursor.packed(&t.format)) return fail(error,"Truncated Havok type format"); t.hasFormat=true; }
        if(flags&2U) { if(!bodyCursor.index(&t.subtype)) return fail(error,"Truncated Havok subtype"); t.hasSubtype=true; }
        if(flags&4U) { std::uint64_t version=0; if(!bodyCursor.packed(&version)) return fail(error,"Truncated Havok type version"); }
        if(flags&8U) {
            if(!bodyCursor.index(&t.size)) return fail(error,"Truncated Havok type size");
            std::uint64_t alignment=0;
            if(!bodyCursor.packed(&alignment)||alignment>0xffffU) return fail(error,"Invalid Havok type alignment");
            t.alignment=static_cast<std::uint32_t>(alignment&0x0fffU);
            t.hasSize=true;
        }
        if(flags&16U) { std::uint64_t typeFlags=0; if(!bodyCursor.packed(&typeFlags)||typeFlags>UINT32_MAX) return fail(error,"Invalid Havok type flags"); }
        if(flags&32U) {
            std::uint64_t counts=0;
            if(!bodyCursor.packed(&counts)) return fail(error,"Truncated Havok member count");
            const std::uint64_t members=counts&0xffffU;
            if(members>bodyCursor.bytes.size()/4U) return fail(error,"Havok member count exceeds bounds");
            t.fields.reserve(static_cast<std::size_t>(members));
            for(std::uint64_t m=0;m<members;++m) {
                std::uint32_t nameIndex=0,offset=0,fieldType=0;
                std::uint64_t fieldFlags=0;
                TagfileField field;
                if(!bodyCursor.index(&nameIndex)||!stringAt(fieldNames,nameIndex,&field.name,error)||
                   !bodyCursor.packed(&fieldFlags)||!bodyCursor.index(&offset)||!bodyCursor.index(&fieldType))
                    return fail(error,"Malformed Havok field declaration");
                if((fieldFlags&0x20U)==0||(fieldFlags&~0x27ULL)!=0)
                    return fail(error,"Unknown Havok field declaration flags");
                field.flags=fieldFlags; field.offset=offset; field.typeIndex=fieldType;
                t.fields.push_back(std::move(field));
            }
        }
        if(flags&64U) {
            std::uint32_t interfaces=0;
            if(!bodyCursor.index(&interfaces)||interfaces>typeCount)
                return fail(error,"Invalid Havok interface count");
            for(std::uint32_t n=0;n<interfaces;++n) {
                std::uint32_t typeIndex=0; std::uint64_t interfaceFlags=0;
                if(!bodyCursor.index(&typeIndex)||!bodyCursor.packed(&interfaceFlags))
                    return fail(error,"Malformed Havok interface declaration");
            }
        }
    }
    for(std::uint32_t i=1;i<typeCount;++i) {
        const auto& t=(*out)[i];
        if(t.parent>=typeCount||(t.hasSubtype&&t.subtype>=typeCount))
            return fail(error,"Havok type parent or subtype index is out of bounds");
        for(const auto& field:t.fields)
            if(field.typeIndex==0||field.typeIndex>=typeCount)
                return fail(error,"Havok field type index is out of bounds");
    }
    return true;
}
bool inheritedTypeSize(const std::vector<TagfileType>& types,std::uint32_t index,
                       std::uint32_t* size) {
    if(!size||index==0||index>=types.size()) return false;
    for(std::size_t depth=0;depth<types.size();++depth) {
        const auto& type=types[index];
        if(type.hasSize) { *size=type.size; return true; }
        if(type.parent==0||type.parent>=types.size()) return false;
        index=type.parent;
    }
    return false;
}
bool parseItems(const SectionView& indexSection,const SectionView& dataSection,
                const std::vector<TagfileType>& types,std::vector<TagfileItem>* out,
                std::string* error) {
    if(!out||indexSection.flags!=0) return fail(error,"Havok INDX section must be a container");
    std::vector<SectionView> children;
    if(!parseChildren(indexSection.payload,indexSection.offset+kHeaderBytes,&children,error)) return false;
    SectionView itemSection{};
    if(!required(children,"ITEM","",&itemSection,error)) return false;
    if(itemSection.payload.empty()||itemSection.payload.size()%12U!=0)
        return fail(error,"Havok ITEM table has a partial record");
    const std::size_t count=itemSection.payload.size()/12U;
    if(count<2||count>kMaxItems) return fail(error,"Havok ITEM count is outside safety bounds");
    out->clear(); out->reserve(count);
    for(std::size_t i=0;i<count;++i) {
        const auto* p=itemSection.payload.data()+i*12U;
        const std::uint32_t typeIndex=static_cast<std::uint32_t>(p[0])|
            (static_cast<std::uint32_t>(p[1])<<8U)|(static_cast<std::uint32_t>(p[2])<<16U);
        const std::uint8_t kind=p[3];
        const std::uint32_t offset=le32(p+4U), elements=le32(p+8U);
        if(typeIndex>=types.size()) return fail(error,"Havok ITEM type index is out of bounds");
        if(i==0) {
            if(typeIndex!=0||kind!=0||offset!=0||elements!=0)
                return fail(error,"Havok null ITEM record is malformed");
        } else if(typeIndex==0||(kind!=0x10U&&kind!=0x20U)) {
            return fail(error,"Havok ITEM kind/type is unsupported");
        }
        if(i>0) {
            std::uint32_t stride=0;
            if(!inheritedTypeSize(types,typeIndex,&stride))
                return fail(error,"Havok ITEM type has no serialized size");
            const std::uint64_t extent=static_cast<std::uint64_t>(stride)*elements;
            if(offset>dataSection.payload.size()||extent>dataSection.payload.size()-offset)
                return fail(error,"Havok ITEM range exceeds DATA");
        }
        out->push_back({typeIndex,kind,offset,elements});
    }
    return true;
}
} // namespace

bool inspectTagfile(std::span<const std::uint8_t> bytes,
                    TagfileInfo* output, std::string* error) {
    if (!output) return fail(error, "Havok tagfile output is null");
    *output = {};
    SectionView root{};
    if (!readSection(bytes, 0, 0, &root, error)) return false;
    if (root.size != bytes.size() || root.signature != std::array<char,4>{'T','A','G','0'} ||
        root.flags != 0) return fail(error, "Havok root must be one complete TAG0 container");
    std::uint32_t seen = 1;
    unsigned sdkCount = 0;
    if (!collectSections(root, 0, output, &seen, &sdkCount, error)) { *output={}; return false; }
    output->sectionCount = seen;
    if (sdkCount != 1 || output->typeSectionCount == 0 || output->dataSectionCount == 0 ||
        output->itemSectionCount == 0)
        return fail(error, "Havok TAG0 file is missing SDKV, TYPE/TCRF, DATA, or INDX/ITEM sections");
    output->supportedSdkVersion = supportedSdk(output->sdkVersion);
    if (error) error->clear();
    return true;
}

bool parseTagfileLayout(std::span<const std::uint8_t> bytes,
                        TagfileLayout* output, std::string* error) {
    if(!output) return fail(error,"Havok tagfile layout output is null");
    *output={};
    if(!inspectTagfile(bytes,&output->info,error)) return false;
    SectionView root{};
    if(!readSection(bytes,0,0,&root,error)) return false;
    std::vector<SectionView> rootChildren;
    if(!parseChildren(root.payload,root.offset+kHeaderBytes,&rootChildren,error)) return false;
    SectionView typeSection{},dataSection{},indexSection{};
    if(!required(rootChildren,"TYPE","TCRF",&typeSection,error)) return false;
    if(typeSection.signature==std::array<char,4>{'T','C','R','F'})
        return fail(error,"Havok TCRF external compendium is required but not supplied");
    if(!required(rootChildren,"DATA","",&dataSection,error)||
       !required(rootChildren,"INDX","",&indexSection,error)) return false;
    if(!parseTypeTable(typeSection,&output->types,error)||
       !parseItems(indexSection,dataSection,output->types,&output->items,error)) {
        *output={}; return false;
    }
    output->dataOffset=dataSection.offset+kHeaderBytes;
    output->dataSize=dataSection.payload.size();
    if(error) error->clear();
    return true;
}

bool findTagfileField(const TagfileLayout& layout,std::uint32_t typeIndex,
                      const std::string& name,TagfileField* output,std::string* error) {
    if(!output||typeIndex==0||typeIndex>=layout.types.size())
        return fail(error,"Havok field lookup type is out of bounds");
    std::uint32_t current=typeIndex;
    for(std::size_t steps=0;steps<layout.types.size();++steps) {
        const auto& type=layout.types[current];
        for(const auto& field:type.fields) {
            if(field.name==name) { *output=field; if(error)error->clear(); return true; }
        }
        if(type.parent==0) break;
        if(type.parent>=layout.types.size()) return fail(error,"Havok inheritance parent is out of bounds");
        current=type.parent;
    }
    return fail(error,"Havok field was not found in class or its parents");
}

namespace {
bool inheritedFormat(const TagfileLayout& layout,std::uint32_t index,std::uint64_t* format) {
    if(!format||index==0||index>=layout.types.size()) return false;
    for(std::size_t depth=0;depth<layout.types.size();++depth) {
        const auto& type=layout.types[index];
        if(type.hasFormat) { *format=type.format; return true; }
        if(type.parent==0||type.parent>=layout.types.size()) return false;
        index=type.parent;
    }
    return false;
}
bool inheritedSubtype(const TagfileLayout& layout,std::uint32_t index,std::uint32_t* subtype) {
    if(!subtype||index==0||index>=layout.types.size()) return false;
    for(std::size_t depth=0;depth<layout.types.size();++depth) {
        const auto& type=layout.types[index];
        if(type.hasSubtype) { *subtype=type.subtype; return true; }
        if(type.parent==0||type.parent>=layout.types.size()) return false;
        index=type.parent;
    }
    return false;
}
bool boundedTypeBytes(const TagfileLayout& layout,std::span<const std::uint8_t> data,
                      std::uint32_t typeIndex,std::size_t offset,std::size_t* size,
                      std::string* error) {
    std::uint32_t typeSize=0;
    if(!inheritedTypeSize(layout.types,typeIndex,&typeSize)||!size)
        return fail(error,"Havok value type has no serialized size");
    if(offset>data.size()||typeSize>data.size()-offset)
        return fail(error,"Havok value bytes exceed DATA bounds");
    if(offset<layout.dataOffset||offset-layout.dataOffset>layout.dataSize||
       typeSize>layout.dataSize-(offset-layout.dataOffset))
        return fail(error,"Havok value is outside the DATA section");
    *size=typeSize;
    return true;
}
bool readReferenceIndex(const TagfileLayout& layout,std::span<const std::uint8_t> data,
                        const TagfileValueRef& value,std::uint32_t* index,
                        std::string* error) {
    std::size_t size=0;
    if(!index||!boundedTypeBytes(layout,data,value.typeIndex,value.offset,&size,error)) return false;
    if(size<4) return fail(error,"Havok reference slot is smaller than four bytes");
    const std::uint32_t result=le32(data.data()+value.offset);
    if(std::any_of(data.begin()+static_cast<std::ptrdiff_t>(value.offset+4U),
                   data.begin()+static_cast<std::ptrdiff_t>(value.offset+size),
                   [](std::uint8_t byte){return byte!=0;}))
        return fail(error,"Havok reference slot contains nonzero padding");
    if(result>=layout.items.size()) return fail(error,"Havok reference item index is out of bounds");
    *index=result;
    return true;
}
} // namespace

bool locateTagfileItemField(const TagfileLayout& layout,
                            std::span<const std::uint8_t> data,
                            std::uint32_t itemIndex,const std::string& name,
                            TagfileValueRef* output,std::string* error) {
    if(!output||itemIndex==0||itemIndex>=layout.items.size())
        return fail(error,"Havok object item index is out of bounds");
    const auto& item=layout.items[itemIndex];
    if(item.kind!=0x10U||item.count==0)
        return fail(error,"Havok item is not an object");
    TagfileField field{};
    if(!findTagfileField(layout,item.typeIndex,name,&field,error)) return false;
    std::uint32_t objectSize=0,fieldSize=0;
    if(!inheritedTypeSize(layout.types,item.typeIndex,&objectSize)||
       !inheritedTypeSize(layout.types,field.typeIndex,&fieldSize))
        return fail(error,"Havok class or member has no serialized size");
    if(field.offset>objectSize||fieldSize>objectSize-field.offset)
        return fail(error,"Havok member exceeds its declaring object size");
    const std::uint64_t absolute=static_cast<std::uint64_t>(layout.dataOffset)+item.offset+field.offset;
    if(absolute>std::numeric_limits<std::size_t>::max())
        return fail(error,"Havok member offset exceeds address space");
    const auto at=static_cast<std::size_t>(absolute);
    std::size_t checked=0;
    if(!boundedTypeBytes(layout,data,field.typeIndex,at,&checked,error)) return false;
    output->typeIndex=field.typeIndex;
    output->offset=at;
    if(error) error->clear();
    return true;
}

bool readTagfileUnsigned(const TagfileLayout& layout,
                         std::span<const std::uint8_t> data,
                         const TagfileValueRef& value,std::uint64_t* output,
                         std::string* error) {
    if(!output) return fail(error,"Havok integer output is null");
    std::uint64_t format=0;
    if(!inheritedFormat(layout,value.typeIndex,&format))
        return fail(error,"Havok value has no reflected format");
    const std::uint64_t kind=format&15U;
    const std::uint64_t bits=format>>10U;
    if((kind!=2U&&kind!=4U)||(bits!=8U&&bits!=16U&&bits!=32U&&bits!=64U))
        return fail(error,"Havok value is not an 8/16/32/64-bit integer");
    const std::size_t byteCount=static_cast<std::size_t>(bits/8U);
    std::size_t checked=0;
    if(!boundedTypeBytes(layout,data,value.typeIndex,value.offset,&checked,error)) return false;
    std::uint64_t result=0;
    for(std::size_t i=0;i<byteCount;++i)
        result|=static_cast<std::uint64_t>(data[value.offset+i])<<(i*8U);
    *output=result;
    if(error) error->clear();
    return true;
}

bool readTagfileFloat(const TagfileLayout& layout,
                      std::span<const std::uint8_t> data,
                      const TagfileValueRef& value,float* output,
                      std::string* error) {
    if(!output) return fail(error,"Havok float output is null");
    std::uint64_t format=0;
    if(!inheritedFormat(layout,value.typeIndex,&format))
        return fail(error,"Havok value has no reflected format");
    std::size_t checked=0;
    if(!boundedTypeBytes(layout,data,value.typeIndex,value.offset,&checked,error)) return false;
    if(format==0x174605U) {
        if(checked<4U) return fail(error,"Havok float32 slot is truncated");
        const std::uint32_t bits=le32(data.data()+value.offset);
        std::memcpy(output,&bits,sizeof(bits));
    } else if(format==0x74605U) {
        if(checked<2U) return fail(error,"Havok half slot is truncated");
        const std::uint16_t half=static_cast<std::uint16_t>(data[value.offset]) |
            static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[value.offset+1U])<<8U);
        const std::uint32_t sign=static_cast<std::uint32_t>(half&0x8000U)<<16U;
        std::uint32_t exponent=(half>>10U)&0x1fU;
        std::uint32_t mantissa=half&0x03ffU;
        std::uint32_t bits=0;
        if(exponent==0U) {
            if(mantissa==0U) {
                bits=sign;
            } else {
                int unbiased=-14;
                while((mantissa&0x0400U)==0U) {
                    mantissa<<=1U;
                    --unbiased;
                }
                mantissa&=0x03ffU;
                const auto floatExponent=static_cast<std::uint32_t>(unbiased+127);
                bits=sign|(floatExponent<<23U)|(mantissa<<13U);
            }
        } else if(exponent==0x1fU) {
            bits=sign|0x7f800000U|(mantissa<<13U);
        } else {
            exponent=exponent-15U+127U;
            bits=sign|(exponent<<23U)|(mantissa<<13U);
        }
        std::memcpy(output,&bits,sizeof(bits));
    } else {
        return fail(error,"Havok value is not a supported float32 or Havok half");
    }
    if(error) error->clear();
    return true;
}

bool readTagfileArrayField(const TagfileLayout& layout,
                           std::span<const std::uint8_t> data,
                           std::uint32_t itemIndex,const std::string& name,
                           TagfileArrayRef* output,std::string* error) {
    if(!output) return fail(error,"Havok array output is null");
    TagfileValueRef value{};
    if(!locateTagfileItemField(layout,data,itemIndex,name,&value,error)) return false;
    std::uint64_t format=0;
    if(!inheritedFormat(layout,value.typeIndex,&format)||(format&15U)!=8U)
        return fail(error,"Havok member is not an array");
    if((format&32U)!=0) return fail(error,"Havok inline fixed arrays are not supported by this accessor");
    std::uint32_t subtype=0,reference=0;
    if(!inheritedSubtype(layout,value.typeIndex,&subtype)||subtype==0||subtype>=layout.types.size())
        return fail(error,"Havok array has no valid element type");
    if(!readReferenceIndex(layout,data,value,&reference,error)) return false;
    if(reference==0) {
        *output={0,subtype,0};
        if(error) error->clear();
        return true;
    }
    const auto& item=layout.items[reference];
    if(item.kind!=0x20U||item.typeIndex!=subtype)
        return fail(error,"Havok array reference does not point to a matching run item");
    *output={reference,subtype,item.count};
    if(error) error->clear();
    return true;
}

bool locateTagfileArrayElement(const TagfileLayout& layout,
                               const TagfileArrayRef& array,
                               std::uint32_t elementIndex,
                               TagfileValueRef* output,std::string* error) {
    if(!output||array.itemIndex==0||array.itemIndex>=layout.items.size())
        return fail(error,"Havok array item index is out of bounds");
    const auto& item=layout.items[array.itemIndex];
    if(item.kind!=0x20U||elementIndex>=array.count||elementIndex>=item.count||
       item.typeIndex!=array.elementTypeIndex)
        return fail(error,"Havok array element index or type is invalid");
    std::uint32_t stride=0;
    if(!inheritedTypeSize(layout.types,array.elementTypeIndex,&stride))
        return fail(error,"Havok array element type has no serialized size");
    const std::uint64_t absolute=static_cast<std::uint64_t>(layout.dataOffset)+item.offset+
        static_cast<std::uint64_t>(elementIndex)*stride;
    if(absolute>std::numeric_limits<std::size_t>::max())
        return fail(error,"Havok array element offset exceeds address space");
    output->typeIndex=array.elementTypeIndex;
    output->offset=static_cast<std::size_t>(absolute);
    if(error) error->clear();
    return true;
}

bool locateTagfileArrayElementField(const TagfileLayout& layout,
                                    std::span<const std::uint8_t> data,
                                    const TagfileArrayRef& array,
                                    std::uint32_t elementIndex,
                                    const std::string& fieldName,
                                    TagfileValueRef* output,std::string* error) {
    if(!output) return fail(error,"Havok array-element field output is null");
    TagfileValueRef element{};
    if(!locateTagfileArrayElement(layout,array,elementIndex,&element,error)) return false;
    TagfileField field{};
    if(!findTagfileField(layout,array.elementTypeIndex,fieldName,&field,error)) return false;

    std::uint32_t objectSize=0,fieldSize=0;
    if(!inheritedTypeSize(layout.types,array.elementTypeIndex,&objectSize) ||
       !inheritedTypeSize(layout.types,field.typeIndex,&fieldSize))
        return fail(error,"Havok array element or field has no serialized size");
    if(field.offset>objectSize||fieldSize>objectSize-field.offset)
        return fail(error,"Havok array-element field exceeds object bounds");

    if(element.offset>std::numeric_limits<std::size_t>::max()-field.offset)
        return fail(error,"Havok array-element field offset overflows address space");
    const std::size_t absolute=element.offset+field.offset;
    std::size_t checked=0;
    if(!boundedTypeBytes(layout,data,field.typeIndex,absolute,&checked,error)) return false;
    output->typeIndex=field.typeIndex;
    output->offset=absolute;
    if(error) error->clear();
    return true;
}

} // namespace siwadroid::havok

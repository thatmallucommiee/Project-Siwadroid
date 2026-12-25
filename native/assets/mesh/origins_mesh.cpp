#include "assets/mesh/origins_mesh.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace siwadroid::assets {
namespace {
constexpr std::uint32_t kMeshIdentifier = 0x415D9568U;
constexpr std::uint32_t kCompiledMeshIdentifier = 0xFC9E1595U;
constexpr std::uint32_t kMaxSubmeshes = 4096U;
constexpr std::uint32_t kMaxVertices = 4'000'000U;
constexpr std::uint32_t kMaxFaces = 4'000'000U;

class Reader {
public:
    explicit Reader(const std::vector<std::uint8_t>& data) : data_(data) {}
    std::size_t position() const { return pos_; }
    bool seek(std::size_t p) { if (p > data_.size()) return false; pos_ = p; return true; }
    bool skip(std::size_t n) { if (n > data_.size() - pos_) return false; pos_ += n; return true; }
    bool u16(std::uint16_t* v) {
        if (!v || data_.size() - pos_ < 2) return false;
        *v = std::uint16_t(data_[pos_]) | (std::uint16_t(data_[pos_+1]) << 8U); pos_ += 2; return true;
    }
    bool i16(std::int16_t* v) { std::uint16_t x=0; if(!u16(&x)) return false; std::memcpy(v,&x,2); return true; }
    bool u32(std::uint32_t* v) {
        if (!v || data_.size() - pos_ < 4) return false;
        *v = std::uint32_t(data_[pos_]) | (std::uint32_t(data_[pos_+1])<<8U) |
             (std::uint32_t(data_[pos_+2])<<16U) | (std::uint32_t(data_[pos_+3])<<24U);
        pos_ += 4; return true;
    }
    bool i32(std::int32_t* v) { std::uint32_t x=0; if(!u32(&x)) return false; std::memcpy(v,&x,4); return true; }
private:
    const std::vector<std::uint8_t>& data_;
    std::size_t pos_{0};
};

bool fail(std::string* error, const char* message) {
    if (error) *error = message;
    return false;
}
bool checkedRange(std::size_t offset, std::uint64_t count, std::uint64_t stride,
                  std::size_t size, std::size_t* end) {
    if (stride != 0 && count > std::numeric_limits<std::uint64_t>::max()/stride) return false;
    const std::uint64_t bytes=count*stride;
    if (offset > size || bytes > size-offset) return false;
    *end=offset+static_cast<std::size_t>(bytes); return true;
}
struct Submesh { std::uint32_t faceOffset; std::uint32_t vertexOffset; };
}

bool parseOriginsMeshResource(const std::vector<std::uint8_t>& bytes,
                              StaticMesh* mesh, std::string* error) {
    if (mesh == nullptr) return fail(error, "Output mesh pointer is null");
    *mesh = {};
    if (bytes.size() < 16) return fail(error, "Origins mesh resource is too small");

    Reader reader(bytes);
    std::uint32_t identifier=0, declaredSize=0, nameSize=0;
    if (!reader.u32(&identifier) || !reader.u32(&declaredSize) || !reader.u32(&nameSize))
        return fail(error, "Truncated Origins mesh resource header");
    if (identifier != kMeshIdentifier) return fail(error, "Resource identifier is not MESH");
    if (declaredSize == 0 || declaredSize > bytes.size())
        return fail(error, "Declared Origins mesh size is outside the decoded resource");
    if (nameSize == 0 || nameSize > 1024 || !reader.skip(nameSize))
        return fail(error, "Invalid or truncated Origins mesh resource name");

    // Locate the compiled-mesh section by its resource identifier. The
    // surrounding mesh metadata varies between model classes.
    std::size_t compiledOffset=bytes.size();
    for (std::size_t i=reader.position(); i+4<=bytes.size(); ++i) {
        const std::uint32_t v=std::uint32_t(bytes[i]) |
            (std::uint32_t(bytes[i+1])<<8U) | (std::uint32_t(bytes[i+2])<<16U) |
            (std::uint32_t(bytes[i+3])<<24U);
        if (v==kCompiledMeshIdentifier) { compiledOffset=i; break; }
    }
    if (compiledOffset==bytes.size()) return fail(error, "COMPILED_MESH section was not found");
    if (!reader.seek(compiledOffset+4) || !reader.skip(22))
        return fail(error, "Truncated COMPILED_MESH prefix");

    std::int32_t vertexTableSize=0, unknown1=0, unknown2=0;
    if (!reader.i32(&vertexTableSize) || !reader.i32(&unknown1) || !reader.i32(&unknown2) ||
        !reader.skip(29))
        return fail(error, "Truncated compiled-mesh descriptor");
    if (vertexTableSize==8 || vertexTableSize==16) vertexTableSize=unknown1;
    if (vertexTableSize!=20)
        return fail(error, "Unsupported Origins vertex layout (only verified 20-byte layout is enabled)");

    std::uint32_t submeshCount=0;
    if (!reader.u32(&submeshCount) || submeshCount==0 || submeshCount>kMaxSubmeshes)
        return fail(error, "Invalid Origins submesh count");
    std::vector<Submesh> submeshes;
    submeshes.reserve(submeshCount);
    for (std::uint32_t i=0;i<submeshCount;++i) {
        std::int32_t face=0, vertex=0;
        if (!reader.skip(16) || !reader.i32(&face) || !reader.i32(&vertex) || face<0 || vertex<0)
            return fail(error, "Truncated or invalid Origins submesh table");
        submeshes.push_back({static_cast<std::uint32_t>(face),static_cast<std::uint32_t>(vertex)});
    }

    std::int32_t blockSize=0;
    if (unknown2!=0) {
        if (!reader.i32(&blockSize) || blockSize<0 || !reader.skip(static_cast<std::size_t>(blockSize)))
            return fail(error, "Invalid optional compiled-mesh metadata block");
    }
    std::int32_t vertexBytes=0;
    if (!reader.i32(&vertexBytes) || vertexBytes<0) return fail(error, "Invalid vertex buffer size");
    const std::size_t vertexOffset=reader.position();
    if (!reader.skip(static_cast<std::size_t>(vertexBytes))) return fail(error, "Vertex buffer exceeds resource");
    if (unknown2==0) {
        if (!reader.skip(8)) return fail(error, "Truncated empty vertex-weight section");
    } else {
        if (!reader.i32(&blockSize) || blockSize<0 || !reader.skip(static_cast<std::size_t>(blockSize)))
            return fail(error, "Invalid vertex-weight section");
    }

    std::int32_t faceBytes=0;
    if (!reader.i32(&faceBytes) || faceBytes<0) return fail(error, "Invalid face buffer size");
    const std::size_t faceOffset=reader.position();
    if (!reader.skip(static_cast<std::size_t>(faceBytes))) return fail(error, "Face buffer exceeds resource");
    for (int i=0;i<3;++i) {
        if (!reader.i32(&blockSize) || blockSize<0 || !reader.skip(static_cast<std::size_t>(blockSize)))
            return fail(error, "Invalid trailing compiled-mesh metadata block");
    }
    if (!reader.skip(18)) return fail(error, "Truncated mesh-data prefix");

    std::uint32_t meshCount=0;
    if (!reader.u32(&meshCount) || meshCount==0 || meshCount!=submeshCount)
        return fail(error, "Mesh-data count does not match submesh table");
    std::uint64_t totalVertices=0, totalFaces=0;
    struct Part { std::uint32_t vertices, faces; std::int32_t id; };
    std::vector<Part> parts;
    parts.reserve(meshCount);
    for (std::uint32_t i=0;i<meshCount;++i) {
        std::uint16_t id=0; std::int32_t vc=0,fc=0,texture=0;
        if (!reader.u16(&id) || !reader.skip(18) || !reader.i32(&vc) ||
            !reader.skip(4) || !reader.i32(&fc) || !reader.i32(&texture) ||
            vc<=0 || fc<=0)
            return fail(error, "Invalid per-submesh mesh-data record");
        totalVertices+=static_cast<std::uint32_t>(vc);
        totalFaces+=static_cast<std::uint32_t>(fc);
        if (totalVertices>kMaxVertices || totalFaces>kMaxFaces)
            return fail(error, "Origins mesh exceeds geometry safety limits");
        (void)texture;
        parts.push_back({static_cast<std::uint32_t>(vc),static_cast<std::uint32_t>(fc),id});
    }

    std::size_t vertexEnd=0, faceEnd=0;
    if (!checkedRange(vertexOffset,static_cast<std::uint64_t>(vertexBytes),1,bytes.size(),&vertexEnd) ||
        !checkedRange(faceOffset,static_cast<std::uint64_t>(faceBytes),1,bytes.size(),&faceEnd))
        return fail(error, "Origins geometry buffer range overflow");
    mesh->vertices.reserve(static_cast<std::size_t>(totalVertices));
    mesh->indices.reserve(static_cast<std::size_t>(totalFaces*3U));

    std::uint32_t baseVertex=0;
    for (std::size_t partIndex=0;partIndex<parts.size();++partIndex) {
        const Part& part=parts[partIndex];
        const Submesh& sub=submeshes[partIndex];
        const std::uint64_t vertexStart64=static_cast<std::uint64_t>(vertexOffset)+
            static_cast<std::uint64_t>(sub.vertexOffset)*20U;
        const std::uint64_t faceStart64=static_cast<std::uint64_t>(faceOffset)+
            static_cast<std::uint64_t>(sub.faceOffset)*2U;
        std::size_t vertexStart=0, faceStart=0, end=0;
        if (vertexStart64>bytes.size() || faceStart64>bytes.size())
            return fail(error, "Submesh buffer offset exceeds resource");
        vertexStart=static_cast<std::size_t>(vertexStart64);
        faceStart=static_cast<std::size_t>(faceStart64);
        if (!checkedRange(vertexStart,part.vertices,20,vertexEnd,&end) ||
            end>vertexEnd || !checkedRange(faceStart,static_cast<std::uint64_t>(part.faces)*3U,2,faceEnd,&end) ||
            end>faceEnd)
            return fail(error, "Submesh geometry range exceeds its buffer");

        for (std::uint32_t v=0;v<part.vertices;++v) {
            Reader vr(bytes);
            if (!vr.seek(vertexStart+static_cast<std::size_t>(v)*20U))
                return fail(error, "Invalid vertex cursor");
            std::int16_t x=0,y=0,z=0,scale=0,nx=0,ny=0,nz=0,pad=0,u=0,w=0;
            if (!vr.i16(&x)||!vr.i16(&y)||!vr.i16(&z)||!vr.i16(&scale)||
                !vr.i16(&nx)||!vr.i16(&ny)||!vr.i16(&nz)||!vr.i16(&pad)||
                !vr.i16(&u)||!vr.i16(&w))
                return fail(error, "Truncated Origins vertex record");
            if (scale==0) return fail(error, "Origins vertex has a zero position scale");
            (void)pad;
            StaticMeshVertex out{};
            out.position[0]=static_cast<float>(y)/static_cast<float>(scale);
            out.position[1]=static_cast<float>(z)/static_cast<float>(scale);
            out.position[2]=static_cast<float>(x)/static_cast<float>(scale);
            float nxF=static_cast<float>(nx), nyF=static_cast<float>(ny), nzF=static_cast<float>(nz);
            const float length=std::sqrt(nxF*nxF+nyF*nyF+nzF*nzF);
            if (length>1.0e-8F) {
                out.normal[0]=nxF/length; out.normal[1]=nyF/length; out.normal[2]=nzF/length;
            } else {
                out.normal[1]=1.0F;
            }
            out.uv[0]=static_cast<float>(u)/32768.0F;
            out.uv[1]=static_cast<float>(w)/32768.0F;
            mesh->vertices.push_back(out);
        }
        for (std::uint32_t f=0;f<part.faces;++f) {
            Reader fr(bytes);
            if (!fr.seek(faceStart+static_cast<std::size_t>(f)*6U))
                return fail(error, "Invalid face cursor");
            std::uint16_t a=0,b=0,c=0;
            if (!fr.u16(&a)||!fr.u16(&b)||!fr.u16(&c))
                return fail(error, "Truncated Origins face record");
            if (a==b || b==c || a==c) continue;
            if (a>=part.vertices || b>=part.vertices || c>=part.vertices)
                return fail(error, "Origins face index exceeds its submesh vertex range");
            mesh->indices.push_back(baseVertex+a);
            mesh->indices.push_back(baseVertex+b);
            mesh->indices.push_back(baseVertex+c);
        }
        baseVertex+=part.vertices;
    }
    if (!validateStaticMesh(*mesh,error)) { *mesh={}; return false; }
    return true;
}
} // namespace siwadroid::assets

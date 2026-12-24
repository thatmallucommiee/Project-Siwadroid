"""Bounded SiwaMesh v1 reader/writer and Wavefront OBJ converter."""
from __future__ import annotations
import argparse, math, struct
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable

MAGIC=b"SDM1"; VERSION=1
HEADER=struct.Struct("<4sHHII"); VERTEX=struct.Struct("<8f"); INDEX=struct.Struct("<I")
MAX_VERTICES=1_000_000; MAX_INDICES=3_000_000

@dataclass(frozen=True)
class Mesh:
    vertices: tuple[tuple[float,float,float,float,float,float,float,float], ...]
    indices: tuple[int, ...]

def _finite(values: Iterable[float]) -> bool:
    return all(math.isfinite(v) for v in values)

def encode(mesh: Mesh) -> bytes:
    vc,ic=len(mesh.vertices),len(mesh.indices)
    if not vc or vc>MAX_VERTICES: raise ValueError("vertex count is outside supported bounds")
    if not ic or ic>MAX_INDICES or ic%3: raise ValueError("index count must be a bounded, non-zero multiple of three")
    if any(len(v)!=8 or not _finite(v) for v in mesh.vertices): raise ValueError("vertices must contain eight finite float values")
    if any(i<0 or i>=vc for i in mesh.indices): raise ValueError("mesh index is outside the vertex array")
    out=bytearray(HEADER.pack(MAGIC,VERSION,0,vc,ic))
    for v in mesh.vertices: out.extend(VERTEX.pack(*v))
    for i in mesh.indices: out.extend(INDEX.pack(i))
    return bytes(out)

def decode(data: bytes) -> Mesh:
    if len(data)<HEADER.size: raise ValueError("truncated SiwaMesh header")
    magic,version,flags,vc,ic=HEADER.unpack_from(data)
    if magic!=MAGIC or version!=VERSION or flags!=0: raise ValueError("unsupported SiwaMesh signature, version, or flags")
    if not vc or vc>MAX_VERTICES: raise ValueError("vertex count is outside supported bounds")
    if not ic or ic>MAX_INDICES or ic%3: raise ValueError("index count must be a bounded, non-zero multiple of three")
    expected=HEADER.size+vc*VERTEX.size+ic*INDEX.size
    if len(data)!=expected: raise ValueError("SiwaMesh payload length does not match its header")
    vertices=tuple(VERTEX.unpack_from(data,HEADER.size+i*VERTEX.size) for i in range(vc))
    if any(not _finite(v) for v in vertices): raise ValueError("mesh contains non-finite vertex data")
    offset=HEADER.size+vc*VERTEX.size
    indices=tuple(INDEX.unpack_from(data,offset+i*INDEX.size)[0] for i in range(ic))
    if any(i>=vc for i in indices): raise ValueError("mesh index is outside the vertex array")
    return Mesh(vertices,indices)

def _obj_index(token: str,count: int,kind: str) -> int:
    value=int(token)
    if value==0: raise ValueError(f"OBJ {kind} index zero is invalid")
    result=value-1 if value>0 else count+value
    if result<0 or result>=count: raise ValueError(f"OBJ {kind} index is out of range")
    return result

def convert_obj(text: str) -> Mesh:
    positions=[]; texcoords=[]; normals=[]; vertices=[]; indices=[]; lookup={}
    def add(ref,face_normal):
        fields=ref.split("/")
        if len(fields)>3 or not fields[0]: raise ValueError("invalid OBJ face reference")
        pi=_obj_index(fields[0],len(positions),"position")
        ti=_obj_index(fields[1],len(texcoords),"texture") if len(fields)>1 and fields[1] else None
        ni=_obj_index(fields[2],len(normals),"normal") if len(fields)>2 and fields[2] else None
        key=(pi,ti,ni,0 if ni is not None else len(indices)//3)
        if key not in lookup:
            p=positions[pi]; uv=texcoords[ti] if ti is not None else (0.0,0.0)
            n=normals[ni] if ni is not None else face_normal
            lookup[key]=len(vertices); vertices.append((*p,*n,*uv))
        return lookup[key]
    for line_no,raw in enumerate(text.splitlines(),1):
        line=raw.partition("#")[0].strip()
        if not line: continue
        parts=line.split()
        try:
            if parts[0]=="v":
                if len(parts)<4: raise ValueError("position needs three coordinates")
                v=tuple(map(float,parts[1:4]))
                if not _finite(v): raise ValueError("non-finite position")
                positions.append(v)
            elif parts[0]=="vt":
                if len(parts)<3: raise ValueError("texture coordinate needs two values")
                v=tuple(map(float,parts[1:3]))
                if not _finite(v): raise ValueError("non-finite texture coordinate")
                texcoords.append(v)
            elif parts[0]=="vn":
                if len(parts)<4: raise ValueError("normal needs three coordinates")
                v=tuple(map(float,parts[1:4]))
                if not _finite(v): raise ValueError("non-finite normal")
                normals.append(v)
            elif parts[0]=="f":
                refs=parts[1:]
                if len(refs)<3: raise ValueError("face needs at least three vertices")
                fp=[]
                for ref in refs:
                    f=ref.split("/")
                    if not f[0]: raise ValueError("face position is missing")
                    fp.append(positions[_obj_index(f[0],len(positions),"position")])
                a,b,c=fp[:3]; ab=tuple(b[i]-a[i] for i in range(3)); ac=tuple(c[i]-a[i] for i in range(3))
                cross=(ab[1]*ac[2]-ab[2]*ac[1],ab[2]*ac[0]-ab[0]*ac[2],ab[0]*ac[1]-ab[1]*ac[0])
                length=math.sqrt(sum(v*v for v in cross))
                normal=tuple(v/length for v in cross) if length>1e-12 else (0.0,1.0,0.0)
                face=[add(ref,normal) for ref in refs]
                for i in range(1,len(face)-1): indices.extend((face[0],face[i],face[i+1]))
        except (ValueError,IndexError) as exc:
            raise ValueError(f"OBJ line {line_no}: {exc}") from exc
    mesh=Mesh(tuple(vertices),tuple(indices)); encode(mesh); return mesh

def main() -> int:
    parser=argparse.ArgumentParser(description="Convert Wavefront OBJ to SiwaMesh v1")
    parser.add_argument("input",type=Path); parser.add_argument("output",type=Path); args=parser.parse_args()
    mesh=convert_obj(args.input.read_text(encoding="utf-8")); payload=encode(mesh); args.output.write_bytes(payload)
    print(f"Wrote {args.output}: {len(mesh.vertices)} vertices, {len(mesh.indices)} indices, {len(payload)} bytes")
    return 0
if __name__=="__main__": raise SystemExit(main())

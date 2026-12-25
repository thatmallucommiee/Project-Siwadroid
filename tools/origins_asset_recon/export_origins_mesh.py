#!/usr/bin/env python3
"""Export geometry from decoded Assassin's Creed Origins Mesh resources.

The parser follows the Origins-specific block layout documented by the
Blacksmith 1.6-era Origins importer. It is intentionally bounded and rejects
unknown vertex strides or inconsistent ranges rather than guessing.
"""
import argparse
import json
import struct
from pathlib import Path

MESH_HASH = 0x415D9568
COMPILED_MESH_HASH = 0xFC9E1595
SUPPORTED_STRIDES = {12, 16, 20, 24, 28, 32, 36, 40, 44, 48}


class MeshFormatError(ValueError):
    pass


def _i32(data, offset):
    if offset < 0 or offset + 4 > len(data):
        raise MeshFormatError(f"int32 read out of bounds at 0x{offset:X}")
    return struct.unpack_from("<i", data, offset)[0]


def _u32(data, offset):
    if offset < 0 or offset + 4 > len(data):
        raise MeshFormatError(f"uint32 read out of bounds at 0x{offset:X}")
    return struct.unpack_from("<I", data, offset)[0]


def parse_origins_mesh(data):
    """Return validated submesh vertex/triangle data from one decoded resource."""
    if len(data) < 16 or _u32(data, 0) != MESH_HASH:
        raise MeshFormatError("resource does not start with the Origins Mesh hash")
    name_size = _i32(data, 8)
    if name_size < 0 or 12 + name_size + 10 > len(data):
        raise MeshFormatError("invalid Origins resource name/header length")

    marker = struct.pack("<I", COMPILED_MESH_HASH)
    compiled_offset = data.find(marker)
    if compiled_offset < 0:
        raise MeshFormatError("CompiledMesh marker not found")

    cursor = compiled_offset + 4 + 22
    if cursor + 12 + 29 + 4 > len(data):
        raise MeshFormatError("truncated CompiledMesh header")
    declared_stride, unknown1, unknown2 = struct.unpack_from("<iii", data, cursor)
    cursor += 12 + 29

    submesh_count = _i32(data, cursor)
    cursor += 4
    if not 0 < submesh_count <= 128:
        raise MeshFormatError(f"unsafe/invalid submesh count: {submesh_count}")

    entries = []
    for index in range(submesh_count):
        cursor += 16
        face_offset = _i32(data, cursor)
        vertex_offset = _i32(data, cursor + 4)
        cursor += 8
        if face_offset < 0 or vertex_offset < 0:
            raise MeshFormatError(f"negative buffer offset in submesh {index}")
        entries.append((face_offset, vertex_offset))

    if unknown2:
        size = _i32(data, cursor)
        cursor += 4
        if size < 0 or cursor + size > len(data):
            raise MeshFormatError("invalid optional pre-vertex block")
        cursor += size

    vertex_size = _i32(data, cursor)
    cursor += 4
    if vertex_size < 0 or cursor + vertex_size > len(data):
        raise MeshFormatError("vertex buffer exceeds resource bounds")
    vertex_base = cursor
    cursor += vertex_size

    if unknown2 == 0:
        cursor += 8
    else:
        size = _i32(data, cursor)
        cursor += 4
        if size < 0 or cursor + size > len(data):
            raise MeshFormatError("invalid vertex-weight block")
        cursor += size

    face_size = _i32(data, cursor)
    cursor += 4
    if face_size < 0 or cursor + face_size > len(data):
        raise MeshFormatError("face buffer exceeds resource bounds")
    face_base = cursor
    cursor += face_size

    trailing_sizes = []
    for _ in range(3):
        size = _i32(data, cursor)
        cursor += 4
        if size < 0 or cursor + size > len(data):
            raise MeshFormatError("invalid trailing mesh block")
        trailing_sizes.append(size)
        cursor += size

    cursor += 18
    mesh_data_count = _u32(data, cursor)
    cursor += 4
    if mesh_data_count != submesh_count:
        raise MeshFormatError(
            f"mesh-data count {mesh_data_count} != submesh count {submesh_count}"
        )

    stride = declared_stride if declared_stride not in (8, 16) else unknown1
    if stride not in SUPPORTED_STRIDES:
        raise MeshFormatError(f"unsupported Origins vertex stride: {stride}")

    meshes = []
    total_vertices = 0
    for index in range(mesh_data_count):
        if cursor + 34 > len(data):
            raise MeshFormatError(f"truncated mesh-data record {index}")
        mesh_id = struct.unpack_from("<h", data, cursor)[0]
        cursor += 20
        vertex_count = _i32(data, cursor)
        cursor += 8
        face_count = _i32(data, cursor)
        cursor += 4
        texture_index = _i32(data, cursor)
        cursor += 4

        if not 0 <= vertex_count <= 2_000_000:
            raise MeshFormatError(f"invalid vertex count in submesh {index}")
        if not 0 <= face_count <= 2_000_000:
            raise MeshFormatError(f"invalid face count in submesh {index}")

        face_offset, vertex_offset = entries[index]
        vertex_start = vertex_base + vertex_offset * stride
        vertex_end = vertex_start + vertex_count * stride
        if vertex_start < vertex_base or vertex_end > vertex_base + vertex_size:
            raise MeshFormatError(f"vertex range outside buffer in submesh {index}")

        vertices = []
        for vertex_index in range(vertex_count):
            offset = vertex_start + vertex_index * stride
            x, y, z = struct.unpack_from("<hhh", data, offset)
            if stride in (16, 20, 28):
                scale = struct.unpack_from("<h", data, offset + 6)[0]
                if scale == 0:
                    raise MeshFormatError("zero vertex position scale")
                x, y, z = x / scale, y / scale, z / scale
            # Match the axis mapping used by the Origins reference importer.
            vertices.append((float(y), float(z), float(x)))

        face_start = face_base + face_offset * 2
        face_end = face_start + face_count * 6
        if face_start < face_base or face_end > face_base + face_size:
            raise MeshFormatError(f"face range outside buffer in submesh {index}")

        faces = []
        for face_index in range(face_count):
            a, b, c = struct.unpack_from("<HHH", data, face_start + face_index * 6)
            if max(a, b, c) >= vertex_count:
                raise MeshFormatError(
                    f"face index outside submesh {index} vertex range: {(a, b, c)}"
                )
            if a != b and b != c and a != c:
                faces.append((
                    a + total_vertices + 1,
                    b + total_vertices + 1,
                    c + total_vertices + 1,
                ))

        meshes.append({
            "id": mesh_id,
            "vertices": vertices,
            "faces": faces,
            "declared_faces": face_count,
            "texture_index": texture_index,
        })
        total_vertices += vertex_count
        # The per-submesh metadata is interleaved with the shared vertex/index
        # buffers; the cursor remains at the next metadata record.
    return {
        "vertex_stride": stride,
        "vertex_buffer_bytes": vertex_size,
        "face_buffer_bytes": face_size,
        "trailing_block_sizes": trailing_sizes,
        "meshes": meshes,
    }


def write_obj(parsed, destination, label):
    lines = [
        f"# Assassin's Creed Origins extracted mesh: {label}",
        f"# Vertex stride: {parsed['vertex_stride']}",
        f"# Submeshes: {len(parsed['meshes'])}",
    ]
    for index, mesh in enumerate(parsed["meshes"]):
        lines.append("")
        lines.append(f"o submesh_{index}_id_{mesh['id']}")
        lines.extend("v %.9g %.9g %.9g" % vertex for vertex in mesh["vertices"])
        lines.extend("f %d %d %d" % face for face in mesh["faces"])
    destination = Path(destination)
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return destination


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path, help="decoded block-001 resource")
    parser.add_argument("-o", "--output", type=Path, help="output OBJ path")
    args = parser.parse_args()
    parsed = parse_origins_mesh(args.input.read_bytes())
    output = args.output or args.input.with_suffix(".obj")
    write_obj(parsed, output, args.input.stem)
    print(json.dumps({
        "output": str(output),
        "vertex_stride": parsed["vertex_stride"],
        "submeshes": len(parsed["meshes"]),
        "vertices": sum(len(mesh["vertices"]) for mesh in parsed["meshes"]),
        "triangles": sum(len(mesh["faces"]) for mesh in parsed["meshes"]),
        "declared_face_counts": [mesh["declared_faces"] for mesh in parsed["meshes"]],
    }, indent=2))


if __name__ == "__main__":
    main()

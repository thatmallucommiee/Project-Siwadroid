import struct
import unittest

from export_origins_mesh import MeshFormatError, parse_origins_mesh


def fixture_mesh(bad_index=False):
    data = bytearray(0x30)
    name = b"fixture"
    struct.pack_into("<III", data, 0, 0x415D9568, 0, len(name))
    data[12:12 + len(name)] = name

    compiled = len(data)
    data += struct.pack("<I", 0xFC9E1595)
    data += bytes(22)
    data += struct.pack("<iii", 20, 0, 0)
    data += bytes(29)
    data += struct.pack("<i", 1)  # submesh count
    data += bytes(16)             # pointer/header bytes
    data += struct.pack("<ii", 0, 0)  # face offset, vertex offset

    vertices = bytearray()
    for x, y, z in ((10, 20, 30), (40, 50, 60), (70, 80, 90)):
        vertices += struct.pack("<hhhh", x, y, z, 1)
        vertices += bytes(4)
        vertices += struct.pack("<hh", 0, 0)
    data += struct.pack("<i", len(vertices))
    data += vertices
    data += bytes(8)  # absent vertex-weight block marker
    indices = (0, 1, 9 if bad_index else 2)
    faces = struct.pack("<HHH", *indices)
    data += struct.pack("<i", len(faces))
    data += faces
    data += struct.pack("<iii", 0, 0, 0)
    data += bytes(18)
    data += struct.pack("<I", 1)
    data += struct.pack("<h", 7) + bytes(18)
    data += struct.pack("<i", 3) + bytes(4)
    data += struct.pack("<i", 1)  # one face
    data += struct.pack("<i", 0)  # texture index
    return bytes(data)


class OriginsMeshExportTests(unittest.TestCase):
    def test_parses_geometry_and_axis_mapping(self):
        parsed = parse_origins_mesh(fixture_mesh())
        self.assertEqual(parsed["vertex_stride"], 20)
        self.assertEqual(len(parsed["meshes"]), 1)
        mesh = parsed["meshes"][0]
        self.assertEqual(len(mesh["vertices"]), 3)
        self.assertEqual(mesh["vertices"][0], (20.0, 30.0, 10.0))
        self.assertEqual(mesh["faces"], [(1, 2, 3)])

    def test_rejects_out_of_range_face_index(self):
        with self.assertRaises(MeshFormatError):
            parse_origins_mesh(fixture_mesh(bad_index=True))


if __name__ == "__main__":
    unittest.main()

import struct
import unittest
from tools.asset_pipeline.siwamesh import HEADER, convert_obj, decode, encode

TRIANGLE="v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\nf 1/1 2/2 3/3\n"

class SiwaMeshTests(unittest.TestCase):
    def test_obj_round_trip_and_generated_normal(self):
        mesh=convert_obj(TRIANGLE); self.assertEqual(decode(encode(mesh)),mesh)
        self.assertEqual(mesh.indices,(0,1,2)); self.assertEqual(mesh.vertices[0][3:6],(0.0,0.0,1.0))
    def test_negative_indices_and_polygon_triangulation(self):
        mesh=convert_obj("v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf -4 -3 -2 -1\n")
        self.assertEqual(len(mesh.indices),6)
    def test_rejects_invalid_obj_index(self):
        with self.assertRaisesRegex(ValueError,"line 4"): convert_obj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 4\n")
    def test_rejects_truncated_payload(self):
        with self.assertRaisesRegex(ValueError,"payload length"): decode(encode(convert_obj(TRIANGLE))[:-1])
    def test_rejects_out_of_range_binary_index(self):
        data=bytearray(encode(convert_obj(TRIANGLE))); struct.pack_into("<I",data,HEADER.size+3*32,99)
        with self.assertRaisesRegex(ValueError,"outside"): decode(bytes(data))
    def test_rejects_non_finite_vertex(self):
        data=bytearray(encode(convert_obj(TRIANGLE))); struct.pack_into("<f",data,HEADER.size,float("nan"))
        with self.assertRaisesRegex(ValueError,"non-finite"): decode(bytes(data))
    def test_rejects_unsupported_header(self):
        data=bytearray(encode(convert_obj(TRIANGLE))); data[4]=2
        with self.assertRaisesRegex(ValueError,"unsupported"): decode(bytes(data))

if __name__=="__main__": unittest.main()

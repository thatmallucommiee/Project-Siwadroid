import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from decode_forge_v28_v2 import MARKER, UnsupportedResource, decode_v2_resource


def make_resource(chunks, codec=8):
    payload = bytearray(MARKER + struct.pack("<HBHHI", 2, codec, 0, 0, len(chunks)))
    for decoded, stored in chunks:
        payload.extend(struct.pack("<II", decoded, len(stored)))
    for _, stored in chunks:
        payload.extend(bytes(4))
        payload.extend(stored)
    return bytes(payload)


class FakeOodle:
    def decode(self, stored, decoded_size):
        return b"D" * decoded_size


class OriginsBulkDecodeTests(unittest.TestCase):
    def test_copies_equal_sized_raw_chunk(self):
        resource = make_resource([(4, b"DATA")])
        decoded, meta = decode_v2_resource(resource, FakeOodle())
        self.assertEqual(decoded, b"DATA")
        self.assertEqual(meta["raw_chunks"], 1)
        self.assertEqual(meta["oodle_chunks"], 0)

    def test_routes_mermaid_chunk_to_decoder(self):
        resource = make_resource([(7, bytes((0x8c, 0x0a)) + b"MERMAID")])
        decoded, meta = decode_v2_resource(resource, FakeOodle())
        self.assertEqual(decoded, b"D" * 7)
        self.assertEqual(meta["oodle_chunks"], 1)

    def test_supports_contiguous_wrapper_chain(self):
        resource = make_resource([(3, b"one")]) + make_resource([(3, b"two")])
        decoded, meta = decode_v2_resource(resource, FakeOodle())
        self.assertEqual(decoded, b"onetwo")
        self.assertEqual(meta["containers"], 2)

    def test_rejects_unknown_codec(self):
        with self.assertRaisesRegex(UnsupportedResource, "unsupported codec"):
            decode_v2_resource(make_resource([(3, b"abc")], codec=4), FakeOodle())

    def test_rejects_non_mermaid_size_mismatch(self):
        with self.assertRaisesRegex(UnsupportedResource, "unequal stored/decoded"):
            decode_v2_resource(make_resource([(5, b"abc")]), FakeOodle())

    def test_rejects_truncated_table(self):
        with self.assertRaises(UnsupportedResource):
            decode_v2_resource(MARKER + struct.pack("<HBHHI", 2, 8, 0, 0, 4), FakeOodle())


if __name__ == "__main__":
    unittest.main()

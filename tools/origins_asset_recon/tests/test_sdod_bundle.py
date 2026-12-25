import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from sdod_bundle import (
    BundleError,
    parse_bundle_bytes,
    _fnv1a64,
)

HEADER = struct.Struct("<4sIII")
RECORD = struct.Struct("<HHIIIIIQ")


def make_bundle(name="EGY_RUI_Block_Stone_02A_LOD0", payload=b"\x01\x02\x03"):
    encoded_name = name.encode("utf-8")
    header = HEADER.pack(b"SDOD", 1, 1, 0)
    record = RECORD.pack(
        len(encoded_name), 0, 0, 1, 8, len(payload), len(payload),
        _fnv1a64(payload),
    )
    return header + record + encoded_name + payload


class DecodedBundleTests(unittest.TestCase):
    def test_valid_bundle_round_trips_metadata_and_payload(self):
        chunks = parse_bundle_bytes(make_bundle())
        self.assertEqual(len(chunks), 1)
        chunk = chunks[0]
        self.assertEqual(chunk.resource_name, "EGY_RUI_Block_Stone_02A_LOD0")
        self.assertEqual(chunk.wrapper_index, 0)
        self.assertEqual(chunk.chunk_index, 1)
        self.assertEqual(chunk.codec_type, 8)
        self.assertEqual(chunk.data, b"\x01\x02\x03")
        self.assertEqual(chunk.decoded_size, 3)

    def test_bad_magic_is_rejected(self):
        with self.assertRaisesRegex(BundleError, "signature"):
            parse_bundle_bytes(b"NOPE" + make_bundle()[4:])

    def test_truncated_record_is_rejected(self):
        with self.assertRaisesRegex(BundleError, "truncated"):
            parse_bundle_bytes(make_bundle()[:-1])

    def test_checksum_mismatch_is_rejected(self):
        data = bytearray(make_bundle())
        data[-1] ^= 0xFF
        with self.assertRaisesRegex(BundleError, "checksum"):
            parse_bundle_bytes(bytes(data))

    def test_trailing_bytes_are_rejected(self):
        with self.assertRaisesRegex(BundleError, "trailing"):
            parse_bundle_bytes(make_bundle() + b"extra")

    def test_unsupported_version_is_rejected(self):
        data = bytearray(make_bundle())
        struct.pack_into("<I", data, 4, 99)
        with self.assertRaisesRegex(BundleError, "unsupported"):
            parse_bundle_bytes(bytes(data))


if __name__ == "__main__":
    unittest.main()

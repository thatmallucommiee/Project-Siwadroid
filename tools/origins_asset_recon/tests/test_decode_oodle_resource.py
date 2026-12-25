import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from decode_oodle_resource import (
    HEADER_SIZE, MAGIC, ResourceError, parse_resource, resource_from_probe,
    process_resource,
)


def make_block(decoded, payload, checksum=0, stored_size=None):
    h = bytearray(HEADER_SIZE)
    h[:8] = MAGIC
    h[8:10] = (2).to_bytes(2, "little")
    h[10] = 8
    h[19:23] = decoded.to_bytes(4, "little")
    h[23:27] = (len(payload) if stored_size is None else stored_size).to_bytes(4, "little")
    h[27:31] = checksum.to_bytes(4, "little")
    return bytes(h) + payload


class ResourceParserTests(unittest.TestCase):
    def test_two_block_resource_and_oodle_marker(self):
        raw = bytes(range(44))
        compressed = bytes([0x8C, 0x0A]) + bytes(range(2, 18))
        blocks = parse_resource(make_block(44, raw) + make_block(54, compressed))
        self.assertEqual(len(blocks), 2)
        self.assertEqual(blocks[0]["kind"], "raw-candidate")
        self.assertEqual(blocks[1]["kind"], "oodle-type-10")
        self.assertEqual(blocks[1]["decoded_size"], 54)
        self.assertEqual(blocks[1]["payload"][:2], bytes([0x8C, 0x0A]))

    def test_rejects_bad_magic(self):
        data = bytearray(make_block(4, b"abcd"))
        data[0] = 0
        with self.assertRaises(ResourceError):
            parse_resource(bytes(data))

    def test_rejects_truncated_payload(self):
        with self.assertRaises(ResourceError):
            parse_resource(make_block(8, b"abcd", stored_size=8))

    def test_rejects_trailing_short_header(self):
        with self.assertRaises(ResourceError):
            parse_resource(make_block(4, b"abcd") + b"tail")

    def test_rejects_decoded_size_over_limit(self):
        with self.assertRaises(ResourceError):
            parse_resource(make_block(100, b"abcd"), max_output=99)

    def test_probe_json_exact_name_and_size(self):
        raw = make_block(4, b"data")
        with tempfile.TemporaryDirectory() as td:
            p = Path(td) / "probe.json"
            p.write_text(json.dumps({"resources": [{
                "name": "sample", "stored_size": len(raw),
                "bytes_read": len(raw), "full_payload_hex": raw.hex()
            }]}))
            self.assertEqual(resource_from_probe(p, "sample"), raw)
            with self.assertRaises(ResourceError):
                resource_from_probe(p, "missing")

    def test_raw_blocks_are_extracted_without_oodle(self):
        data = make_block(4, b"data")
        with tempfile.TemporaryDirectory() as td:
            report = process_resource(data, Path(td), None, 1024)
            self.assertEqual(report["blocks"][0]["status"], "copied-raw-candidate")
            self.assertEqual((Path(td) / "block-000.decoded.bin").read_bytes(), b"data")


if __name__ == "__main__":
    unittest.main()

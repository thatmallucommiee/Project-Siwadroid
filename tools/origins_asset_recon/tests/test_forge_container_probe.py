import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import forge_container_probe as probe


def make_resource(payload: bytes, *, offsets=None):
    item = {
        "name": "Synthetic_LOD0", "entry_index": 7, "resource_id": 1234,
        "stored_size": len(payload), "bytes_read": len(payload),
        "full_payload_hex": payload.hex(),
    }
    if offsets is not None:
        item["custom_prefix_offsets"] = offsets
    return item


def make_report(resources):
    return {"schema": probe.EXPECTED_SCHEMA, "source_file": "synthetic.forge", "resources": resources}


def make_v2_container(codec_type: int, blocks: list[tuple[int, bytes]]) -> bytes:
    header = probe.MARKER + struct.pack("<HBHHI", 2, codec_type, 0, 0x8004, len(blocks))
    table = b"".join(struct.pack("<II", decoded_size, len(stored)) for decoded_size, stored in blocks)
    data = b"".join(b"\x11\x22\x33\x44" + stored for _, stored in blocks)
    return header + table + data


class ForgeContainerProbeTests(unittest.TestCase):
    def test_parses_two_contiguous_v2_wrappers_and_oodle_hint(self):
        first = make_v2_container(8, [(44, b"a" * 44)])
        second = make_v2_container(8, [(54927, b"b" * 35549)])
        payload = first + second
        result = probe.probe_report(make_report([make_resource(payload, offsets=[0, len(first)])]))
        resource = result["resources"][0]
        chain = resource["container_chain"]
        self.assertEqual(resource["marker_count"], 2)
        self.assertTrue(resource["reported_marker_offsets_match_detected"])
        self.assertTrue(chain["complete"])
        self.assertEqual(len(chain["sections"]), 2)
        self.assertEqual(chain["sections"][0]["codec_type_byte"], 8)
        self.assertEqual(chain["sections"][0]["codec_name_hint"], "oodle")
        self.assertEqual(chain["sections"][0]["chunks"][0]["stored_size"], 44)
        self.assertEqual(chain["sections"][1]["chunks"][0]["decoded_size"], 54927)
        self.assertEqual(chain["sections"][1]["chunks"][0]["stored_size"], 35549)
        self.assertEqual(chain["sections"][1]["chunks"][0]["data_offset"], len(first) + 31)

    def test_byte_reversed_marker_is_reported_but_not_parsed(self):
        payload = b"prefix" + probe.REVERSED_MARKER + b"\x02\x00rest"
        result = probe.probe_report(make_report([make_resource(payload)]))
        hit = result["resources"][0]["markers"][0]
        self.assertEqual(hit["marker_byte_order"], "byte-reversed")
        self.assertFalse(result["resources"][0]["container_chain"]["complete"])
        self.assertEqual(result["resources"][0]["container_chain"]["sections"], [])

    def test_no_marker_is_valid_and_reported_as_zero(self):
        payload = b"not a container header"
        result = probe.probe_report(make_report([make_resource(payload, offsets=[])]))
        resource = result["resources"][0]
        self.assertEqual(resource["marker_count"], 0)
        self.assertTrue(resource["reported_marker_offsets_match_detected"])
        self.assertFalse(resource["container_chain"]["complete"])

    def test_rejects_wrong_schema(self):
        with self.assertRaisesRegex(probe.ContainerProbeError, "report schema"):
            probe.probe_report({"schema": "other", "resources": []})

    def test_rejects_truncated_payload_accounting(self):
        item = make_resource(probe.MARKER + b"\x02\x00")
        item["bytes_read"] += 1
        with self.assertRaisesRegex(probe.ContainerProbeError, "bytes_read"):
            probe.probe_report(make_report([item]))

    def test_rejects_invalid_hex(self):
        item = make_resource(b"abc")
        item.update(full_payload_hex="0g", stored_size=1, bytes_read=1)
        with self.assertRaisesRegex(probe.ContainerProbeError, "hexadecimal"):
            probe.probe_report(make_report([item]))

    def test_rejects_boolean_as_numeric_metadata(self):
        item = make_resource(b"abc")
        item["entry_index"] = True
        with self.assertRaisesRegex(probe.ContainerProbeError, "entry_index"):
            probe.probe_report(make_report([item]))

    def test_rejects_excessive_resource_payload(self):
        item = make_resource(b"x" * (probe.MAX_RESOURCE_BYTES + 1))
        with self.assertRaisesRegex(probe.ContainerProbeError, "per-resource"):
            probe.probe_report(make_report([item]))

    def test_rejects_truncated_chunk_data(self):
        payload = make_v2_container(8, [(16, b"abc")])[:-1]
        with self.assertRaisesRegex(probe.ContainerProbeError, "exceeds payload bounds"):
            probe.probe_report(make_report([make_resource(payload)]))

    def test_rejects_invalid_chunk_count(self):
        payload = bytearray(make_v2_container(8, [(4, b"data")]))
        struct.pack_into("<I", payload, 15, probe.MAX_CHUNKS_PER_CONTAINER + 1)
        with self.assertRaisesRegex(probe.ContainerProbeError, "chunk count"):
            probe.probe_report(make_report([make_resource(bytes(payload))]))


if __name__ == "__main__":
    unittest.main()

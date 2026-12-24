import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import forge_container_probe as probe


def make_resource(payload: bytes, *, offsets=None):
    item = {
        "name": "Synthetic_LOD0",
        "entry_index": 7,
        "resource_id": 1234,
        "stored_size": len(payload),
        "bytes_read": len(payload),
        "full_payload_hex": payload.hex(),
    }
    if offsets is not None:
        item["custom_prefix_offsets"] = offsets
    return item


def make_report(resources):
    return {
        "schema": probe.EXPECTED_SCHEMA,
        "source_file": "synthetic.forge",
        "read_mode": "synthetic test fixture",
        "resources": resources,
    }


class ForgeContainerProbeTests(unittest.TestCase):
    def test_detects_two_version_two_markers_without_inventing_codec(self):
        prefix = probe.MARKER + bytes.fromhex("02 00") + b"opaque-header"
        payload = prefix + b"x" * (75 - len(prefix)) + prefix + b"tail"
        result = probe.probe_report(make_report([make_resource(payload, offsets=[0, 75])]))
        resource = result["resources"][0]
        self.assertEqual(resource["marker_count"], 2)
        self.assertTrue(resource["reported_marker_offsets_match_detected"])
        self.assertEqual(
            [hit["version_little_endian_diagnostic"] for hit in resource["markers"]],
            [2, 2],
        )
        self.assertEqual(
            [hit["classification"] for hit in resource["markers"]],
            ["version-2-observed-no-decoder"] * 2,
        )
        self.assertTrue(any("codec selector" in text for text in result["limitations"]))

    def test_detects_byte_reversed_marker_without_interpreting_version(self):
        payload = b"prefix" + probe.REVERSED_MARKER + b"\x02\x00rest"
        result = probe.probe_report(make_report([make_resource(payload)]))
        hit = result["resources"][0]["markers"][0]
        self.assertEqual(hit["marker_byte_order"], "byte-reversed")
        self.assertIsNone(hit["version_little_endian_diagnostic"])
        self.assertEqual(hit["classification"], "version-not-interpreted-for-reversed-marker")

    def test_no_marker_is_valid_and_reported_as_zero(self):
        payload = b"not a container header"
        result = probe.probe_report(make_report([make_resource(payload, offsets=[])]))
        self.assertEqual(result["resources"][0]["marker_count"], 0)
        self.assertTrue(result["resources"][0]["reported_marker_offsets_match_detected"])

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
        item["full_payload_hex"] = "0g"
        item["stored_size"] = 1
        item["bytes_read"] = 1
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


if __name__ == "__main__":
    unittest.main()

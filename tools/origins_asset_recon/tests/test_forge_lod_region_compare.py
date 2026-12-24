import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import forge_lod_region_compare as compare
import forge_lod_probe as probe


class ForgeLodRegionCompareTests(unittest.TestCase):
    def fixture(self, root: Path):
        archive = root / "DataPC_ACE_Egypt.forge"
        marker = probe.CUSTOM_PREFIX
        names = ["LOD_A", "LOD_B"]
        payloads = [
            marker + b"\x01\x02" + marker + b"\x10\x20" + b"LOD_A\x00" + b"POST\x01\x02",
            marker + b"\x03\x04" + marker + b"\x10\x21" + b"LOD_B\x00" + b"POST\x01\x03",
        ]
        data = b"ARCHIVE!"
        entries = []
        for i, payload in enumerate(payloads):
            entries.append({"index": i, "name": names[i], "offset": len(data),
                            "stored_size": len(payload), "resource_id": i + 1})
            data += payload
        archive.write_bytes(data)
        index = root / "index.json"
        index.write_text(json.dumps({
            "schema": probe.EXPECTED_SCHEMA, "source_file": archive.name,
            "file_size": len(data), "version": 28, "entries": entries
        }), encoding="utf-8")
        return archive, index, names, payloads

    def test_compares_marker_to_name_and_post_name_regions(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index, names, _ = self.fixture(Path(tmp))
            result = compare.compare_regions(archive, index, names, 8)
            self.assertEqual([r["marker_to_name_length"] for r in result["resources"]], [10, 10])
            self.assertEqual(result["resources"][0]["marker_to_name_hex"],
                             (probe.CUSTOM_PREFIX + b"\x10\x20").hex())
            self.assertEqual(result["resources"][0]["post_name_hex"], b"POST\x01\x02".hex())
            self.assertEqual(result["post_name_byte_agreement"]["identical_ranges"],
                             [{"start": 0, "end_exclusive": 5, "length": 5}])

    def test_rejects_missing_second_marker(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index, names, _ = self.fixture(Path(tmp))
            report = json.loads(index.read_text(encoding="utf-8"))
            data = bytearray(archive.read_bytes())
            entry = report["entries"][0]
            start = entry["offset"] + len(probe.CUSTOM_PREFIX) + 2
            data[start:start + len(probe.CUSTOM_PREFIX)] = b"X" * len(probe.CUSTOM_PREFIX)
            archive.write_bytes(data)
            report["file_size"] = len(data)
            index.write_text(json.dumps(report), encoding="utf-8")
            with self.assertRaisesRegex(compare.CompareError, "at least two markers"):
                compare.compare_regions(archive, index, names)

    def test_rejects_excessive_post_name_length(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index, names, _ = self.fixture(Path(tmp))
            with self.assertRaisesRegex(compare.CompareError, "between 0"):
                compare.compare_regions(archive, index, names, compare.MAX_POST_NAME_BYTES + 1)


if __name__ == "__main__":
    unittest.main()

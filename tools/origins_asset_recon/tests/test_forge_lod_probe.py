import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import forge_lod_probe as probe


class ForgeLodProbeTests(unittest.TestCase):
    def fixture(self, root: Path):
        archive = root / "DataPC_ACE_Egypt.forge"
        payloads = [
            bytes.fromhex("33 aa fb 57 99 fa 04 10") + b"COMMON-A-123456",
            bytes.fromhex("33 aa fb 57 99 fa 04 10") + b"COMMON-B-123456",
        ]
        offsets = []
        data = b"ARCHIVE!"
        for payload in payloads:
            offsets.append(len(data))
            data += payload
        archive.write_bytes(data)
        names = ["LOD_A", "LOD_B"]
        report = {
            "schema": probe.EXPECTED_SCHEMA,
            "source_file": archive.name,
            "file_size": archive.stat().st_size,
            "version": 28,
            "entries": [
                {"index": i, "name": names[i], "offset": offsets[i],
                 "stored_size": len(payloads[i]), "resource_id": 100 + i}
                for i in range(2)
            ],
        }
        index = root / "index.json"
        index.write_text(json.dumps(report), encoding="utf-8")
        return archive, index, names

    def test_compares_prefixes_and_reports_exact_custom_magic(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index, names = self.fixture(Path(tmp))
            before = archive.read_bytes()
            result = probe.probe_lods(archive, index, names, 32)
            self.assertEqual(len(result["resources"]), 2)
            self.assertEqual(result["resources"][0]["custom_prefix_offsets"], [0])
            self.assertEqual(result["cross_resource_byte_agreement"]["identical_ranges"][0],
                             {"start": 0, "end_exclusive": 8, "length": 8})
            self.assertEqual(archive.read_bytes(), before)

    def test_rejects_missing_name(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index, _ = self.fixture(Path(tmp))
            with self.assertRaisesRegex(probe.ProbeError, "expected exactly one"):
                probe.probe_lods(archive, index, ["missing"], 32)

    def test_rejects_archive_size_mismatch(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index, names = self.fixture(Path(tmp))
            report = json.loads(index.read_text(encoding="utf-8"))
            report["file_size"] += 1
            index.write_text(json.dumps(report), encoding="utf-8")
            with self.assertRaisesRegex(probe.ProbeError, "does not match"):
                probe.probe_lods(archive, index, names, 32)

    def test_rejects_invalid_prefix_limit(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index, names = self.fixture(Path(tmp))
            with self.assertRaisesRegex(probe.ProbeError, "prefix_bytes"):
                probe.probe_lods(archive, index, names, 0)


if __name__ == "__main__":
    unittest.main()

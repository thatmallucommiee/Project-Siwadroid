import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import forge_lod_full_probe as probe


class ForgeLodFullProbeTests(unittest.TestCase):
    def fixture(self, root: Path):
        archive = root / "DataPC_ACE_Egypt.forge"
        payloads = [
            bytes.fromhex("33 aa fb 57 99 fa 04 10") + b"STONE-LOD0-" + bytes(range(32)),
            bytes.fromhex("33 aa fb 57 99 fa 04 10") + b"STONE-LOD1-" + bytes(range(31, -1, -1)),
        ]
        offsets = []
        content = b"ARCHIVE!"
        for payload in payloads:
            offsets.append(len(content))
            content += payload
        archive.write_bytes(content)
        names = ["LOD0", "LOD1"]
        index = root / "index.json"
        index.write_text(json.dumps({
            "schema": probe.EXPECTED_SCHEMA,
            "source_file": archive.name,
            "file_size": archive.stat().st_size,
            "version": 28,
            "entries": [
                {"index": i, "name": names[i], "offset": offsets[i],
                 "stored_size": len(payloads[i]), "resource_id": 10 + i}
                for i in range(2)
            ],
        }), encoding="utf-8")
        return archive, index, names, payloads

    def test_reads_complete_payloads_and_reports_hashes(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index, names, payloads = self.fixture(Path(tmp))
            before = archive.read_bytes()
            result = probe.probe_full_payloads(archive, index, names)
            self.assertEqual(result["resources_total_bytes"], sum(map(len, payloads)))
            self.assertEqual(result["resources"][0]["stored_size"], len(payloads[0]))
            self.assertEqual(len(result["resources"][0]["sha256"]), 64)
            self.assertEqual(result["resources"][0]["custom_prefix_offsets"], [0])
            self.assertEqual(archive.read_bytes(), before)

    def test_pairwise_comparison_reports_common_header(self):
        a = b"HEADER-A"
        b = b"HEADER-B"
        result = probe.pairwise_comparison(a, b)
        self.assertEqual(result["common_prefix_bytes"], 7)
        self.assertEqual(result["identical_byte_count"], 7)
        self.assertEqual(result["different_byte_count"], 1)

    def test_rejects_missing_name(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index, _, _ = self.fixture(Path(tmp))
            with self.assertRaisesRegex(probe.ProbeError, "expected exactly one"):
                probe.probe_full_payloads(archive, index, ["missing"])

    def test_rejects_archive_size_mismatch(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index, names, _ = self.fixture(Path(tmp))
            report = json.loads(index.read_text(encoding="utf-8"))
            report["file_size"] += 1
            index.write_text(json.dumps(report), encoding="utf-8")
            with self.assertRaisesRegex(probe.ProbeError, "does not match"):
                probe.probe_full_payloads(archive, index, names)

    def test_rejects_oversized_resource(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index, names, _ = self.fixture(Path(tmp))
            report = json.loads(index.read_text(encoding="utf-8"))
            report["entries"][0]["stored_size"] = probe.MAX_RESOURCE_BYTES + 1
            index.write_text(json.dumps(report), encoding="utf-8")
            with self.assertRaisesRegex(probe.ProbeError, "safety limit|invalid archive range"):
                probe.probe_full_payloads(archive, index, names)


if __name__ == "__main__":
    unittest.main()

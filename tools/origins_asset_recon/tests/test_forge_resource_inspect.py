import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import forge_resource_inspect as inspector


class ForgeResourceInspectTests(unittest.TestCase):
    def make_fixture(self, root: Path, payload: bytes = b"DDS " + b"\x00" * 60):
        archive = root / "DataPC.forge"
        prefix = b"fixture-prefix"
        archive.write_bytes(prefix + payload + b"archive-tail")
        index = root / "index.json"
        report = {
            "schema": "siwadroid.origins-forge-index.v1",
            "source_file": archive.name,
            "file_size": archive.stat().st_size,
            "version": 28,
            "entries": [{
                "index": 6,
                "resource_id": 50,
                "name": "Default Textured Material Template",
                "offset": len(prefix),
                "stored_size": len(payload),
                "umac": "0xf4a7e6f5e2f8d004",
                "metadata_field_40": 0,
            }],
        }
        index.write_text(json.dumps(report), encoding="utf-8")
        return archive, index

    def test_reads_bounded_prefix_and_identifies_exact_signature(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index = self.make_fixture(Path(tmp))
            before = archive.read_bytes()

            result = inspector.inspect_resource(
                archive, index, entry_index=6, preview_bytes=16
            )

            self.assertEqual(result["entry"]["name"], "Default Textured Material Template")
            self.assertEqual(result["preview"]["bytes_read"], 16)
            self.assertEqual(result["preview"]["exact_signature_hints"], ["dds-texture"])
            self.assertEqual(result["preview"]["hex"], "44 44 53 20 " + "00 " * 11 + "00")
            self.assertEqual(archive.read_bytes(), before)

    def test_selects_by_exact_name(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index = self.make_fixture(Path(tmp))
            result = inspector.inspect_resource(
                archive, index, name="Default Textured Material Template"
            )
            self.assertEqual(result["entry"]["index"], 6)

    def test_rejects_unknown_name(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index = self.make_fixture(Path(tmp))
            with self.assertRaisesRegex(inspector.ResourceInspectError, "no indexed resource"):
                inspector.inspect_resource(archive, index, name="not present")

    def test_rejects_out_of_archive_resource_range(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index = self.make_fixture(Path(tmp))
            report = json.loads(index.read_text(encoding="utf-8"))
            report["entries"][0]["offset"] = archive.stat().st_size - 2
            report["entries"][0]["stored_size"] = 50
            index.write_text(json.dumps(report), encoding="utf-8")

            with self.assertRaisesRegex(inspector.ResourceInspectError, "outside the archive"):
                inspector.inspect_resource(archive, index, entry_index=6)

    def test_rejects_archive_size_mismatch(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index = self.make_fixture(Path(tmp))
            report = json.loads(index.read_text(encoding="utf-8"))
            report["file_size"] += 1
            index.write_text(json.dumps(report), encoding="utf-8")

            with self.assertRaisesRegex(inspector.ResourceInspectError, "archive size mismatch"):
                inspector.inspect_resource(archive, index, entry_index=6)

    def test_rejects_excessive_preview_length(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index = self.make_fixture(Path(tmp))
            with self.assertRaisesRegex(inspector.ResourceInspectError, "preview size"):
                inspector.inspect_resource(
                    archive, index, entry_index=6,
                    preview_bytes=inspector.MAX_PREVIEW_BYTES + 1
                )

    def test_rejects_ambiguous_or_missing_selector(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index = self.make_fixture(Path(tmp))
            with self.assertRaisesRegex(inspector.ResourceInspectError, "select exactly one"):
                inspector.inspect_resource(archive, index)
            with self.assertRaisesRegex(inspector.ResourceInspectError, "select exactly one"):
                inspector.inspect_resource(
                    archive, index, entry_index=6,
                    name="Default Textured Material Template"
                )


if __name__ == "__main__":
    unittest.main()

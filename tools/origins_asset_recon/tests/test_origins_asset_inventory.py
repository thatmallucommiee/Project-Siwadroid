import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import origins_asset_inventory as inventory


class OriginsInventoryTests(unittest.TestCase):
    def test_extension_categories(self):
        self.assertEqual(inventory.classify_extension(".forge"), "game-archive-candidate")
        self.assertEqual(inventory.classify_extension(".DDS"), "texture-file")
        self.assertEqual(inventory.classify_extension(".wem"), "audio-stream-candidate")

    def test_signature_hints(self):
        self.assertEqual(inventory.detect_signature(b"DDS " + b"\x00" * 8), "dds-texture")
        self.assertEqual(inventory.detect_signature(b"\x28\xb5\x2f\xfd" + b"\x00"), "zstandard-frame")
        self.assertEqual(inventory.detect_signature(b"unknown"), "unidentified")

    def test_read_only_inventory_and_optional_hash(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "Origins"
            (root / "Data").mkdir(parents=True)
            (root / "ACOrigins.exe").write_bytes(b"MZ" + b"\x00" * 30)
            (root / "Data" / "DataPC.forge").write_bytes(b"FORGE" + b"\x00" * 64)
            (root / "Data" / "albedo.dds").write_bytes(b"DDS " + b"\x00" * 24)

            report = inventory.build_inventory(root, include_hashes=True)

            self.assertEqual(report["summary"]["file_count"], 3)
            self.assertIn("acorigins.exe", report["game_executable_markers_found"])
            forge = next(item for item in report["files"] if item["extension"] == ".forge")
            self.assertEqual(forge["category"], "game-archive-candidate")
            self.assertEqual(len(forge["sha256"]), 64)
            self.assertEqual(forge["signature_hint"], "unidentified")
            self.assertTrue((root / "Data" / "DataPC.forge").exists())


if __name__ == "__main__":
    unittest.main()

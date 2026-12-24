import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import siwadroid_forge_toolkit as toolkit


class StandaloneForgeToolkitTests(unittest.TestCase):
    def fixture(self, root):
        archive = root / "DataPC_ACE_Egypt.forge"
        marker = toolkit.CUSTOM_PREFIX
        names = [f"TEST_Mesh_LOD{i}" for i in range(4)]
        data = b"ARCHIVE!"
        entries = []
        for index, name in enumerate(names):
            embedded = name.replace("TEST_Mesh", "TESTMesh").encode()
            # HEAD is deliberately fused to the identifier, as seen in the
            # legacy regression fixture. A trailing marker must not be chosen.
            payload = marker + b"HEAD" + embedded + b"\0POST" + marker + bytes([index])
            entries.append({
                "index": index, "name": name, "offset": len(data),
                "stored_size": len(payload), "resource_id": index + 1,
            })
            data += payload
        archive.write_bytes(data)
        index_path = root / "index.json"
        index_path.write_text(json.dumps({
            "schema": toolkit.EXPECTED_SCHEMA,
            "source_file": archive.name,
            "file_size": len(data),
            "version": 28,
            "entries": entries,
        }), encoding="utf-8")
        return archive, index_path, names

    def test_standalone_batch_matches_exact_suffix_and_keeps_read_only(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index_path, names = self.fixture(Path(tmp))
            index = toolkit.read_index(index_path, archive)
            records = toolkit.compare_resources(archive, index, names, 8)
            self.assertEqual(len(records), 4)
            self.assertEqual(records[0]["embedded_name"], "TESTMesh_LOD0")
            self.assertEqual(records[0]["marker_to_name_length"], len(toolkit.CUSTOM_PREFIX) + 4)
            self.assertEqual(bytes.fromhex(records[0]["post_name_hex"]), b"POST" + toolkit.CUSTOM_PREFIX[:4])

    def test_standalone_rejects_missing_second_marker(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive, index_path, names = self.fixture(Path(tmp))
            index = toolkit.read_index(index_path, archive)
            data = bytearray(archive.read_bytes())
            entry = index["entries"][0]
            marker_offset = entry["offset"] + len(toolkit.CUSTOM_PREFIX) + 4 + len(b"TESTMesh_LOD0") + 1 + len(b"POST")
            data[marker_offset:marker_offset + len(toolkit.CUSTOM_PREFIX)] = b"X" * len(toolkit.CUSTOM_PREFIX)
            archive.write_bytes(data)
            index["file_size"] = len(data)
            with self.assertRaisesRegex(toolkit.ToolkitError, "at least two markers"):
                toolkit.compare_resources(archive, index, names[:1], 8)


if __name__ == "__main__":
    unittest.main()

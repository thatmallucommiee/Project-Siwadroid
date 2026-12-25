import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from decode_oodle_resource import (
    HEADER_SIZE, MAGIC, ResourceError, parse_resource, resource_from_probe,
    process_resource, decode_with_ooz,
)


def make_block(decoded, payload, checksum=0, stored_size=None):
    header = bytearray(HEADER_SIZE)
    header[:8] = MAGIC
    header[8:10] = (2).to_bytes(2, "little")
    header[10] = 8
    header[19:23] = decoded.to_bytes(4, "little")
    header[23:27] = (
        len(payload) if stored_size is None else stored_size
    ).to_bytes(4, "little")
    header[27:31] = checksum.to_bytes(4, "little")
    return bytes(header) + payload


class ResourceParserTests(unittest.TestCase):
    def test_two_block_resource_and_oodle_marker(self):
        raw = bytes(range(44))
        compressed = bytes([0x8C, 0x0A]) + bytes(range(2, 18))
        blocks = parse_resource(
            make_block(44, raw) + make_block(54, compressed)
        )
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
        with tempfile.TemporaryDirectory() as directory:
            probe = Path(directory) / "probe.json"
            probe.write_text(json.dumps({"resources": [{
                "name": "sample",
                "stored_size": len(raw),
                "bytes_read": len(raw),
                "full_payload_hex": raw.hex()
            }]}))
            self.assertEqual(resource_from_probe(probe, "sample"), raw)
            with self.assertRaises(ResourceError):
                resource_from_probe(probe, "missing")

    def test_raw_blocks_are_extracted_without_oodle(self):
        data = make_block(4, b"data")
        with tempfile.TemporaryDirectory() as directory:
            report = process_resource(data, Path(directory), None, 1024)
            self.assertEqual(
                report["blocks"][0]["status"], "copied-raw-candidate"
            )
            self.assertEqual(
                (Path(directory) / "block-000.decoded.bin").read_bytes(),
                b"data"
            )

    def _fake_ooz(self, directory, program):
        executable = Path(directory) / "fake-ooz"
        executable.write_text("#!" + sys.executable + "\n" + program)
        executable.chmod(0o755)
        source = Path(directory) / "stored.bin"
        source.write_bytes(b"not-real-compressed-data")
        return executable, source

    def test_ooz_receives_little_endian_unpacked_size_prefix(self):
        with tempfile.TemporaryDirectory() as directory:
            program = (
                "import pathlib, struct, sys\n"
                "data = pathlib.Path(sys.argv[-1]).read_bytes()\n"
                "assert data[:8] == struct.pack('<Q', 4), data[:8]\n"
                "assert data[8:] == b'not-real-compressed-data'\n"
                "sys.stdout.buffer.write(b'four')\n"
            )
            exe, source = self._fake_ooz(directory, program)
            destination = Path(directory) / "decoded.bin"
            decode_with_ooz(str(exe), source, 4, destination, 1024)
            self.assertEqual(destination.read_bytes(), b"four")

    def test_ooz_output_overrun_removes_partial_destination(self):
        with tempfile.TemporaryDirectory() as directory:
            exe, source = self._fake_ooz(
                directory,
                "import sys\nsys.stdout.buffer.write(b'too-long')\n",
            )
            destination = Path(directory) / "decoded.bin"
            with self.assertRaisesRegex(ResourceError, "exceeded"):
                decode_with_ooz(str(exe), source, 4, destination, 1024)
            self.assertFalse(destination.exists())

    def test_ooz_nonzero_exit_reports_stderr_and_removes_output(self):
        with tempfile.TemporaryDirectory() as directory:
            exe, source = self._fake_ooz(
                directory,
                "import sys\nsys.stderr.write('decoder failed')\nsys.exit(7)\n",
            )
            destination = Path(directory) / "decoded.bin"
            with self.assertRaisesRegex(ResourceError, "decoder failed"):
                decode_with_ooz(str(exe), source, 4, destination, 1024)
            self.assertFalse(destination.exists())


if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
"""Offline extraction/decoding of observed Origins Forge v2 resource blocks.

Oodle decoding is delegated to a separately built ooz CLI. This tool is not
part of the native Android runtime and never changes the source archive.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

MAGIC = bytes.fromhex("33 aa fb 57 99 fa 04 10")
HEADER = 31
HEADER_SIZE = HEADER
OODLE_TYPES = {5, 6, 10, 11, 12}
MAX_OUTPUT = 512 * 1024 * 1024


class ResourceError(RuntimeError):
    pass


def u16(data, offset):
    return int.from_bytes(data[offset:offset + 2], "little")


def u32(data, offset):
    return int.from_bytes(data[offset:offset + 4], "little")


def parse_resource(data, max_output=MAX_OUTPUT):
    """Parse a bounded concatenated v2 resource-block chain."""
    if not data:
        raise ResourceError("Empty resource")
    blocks, cursor, total = [], 0, 0
    while cursor < len(data):
        remaining = len(data) - cursor
        if remaining < HEADER:
            raise ResourceError(f"Trailing {remaining} bytes cannot hold a header")
        header = data[cursor:cursor + HEADER]
        if header[:8] != MAGIC:
            raise ResourceError(f"Bad block signature at offset {cursor}")
        version = u16(header, 8)
        if version != 2:
            raise ResourceError(f"Unsupported block version {version}")
        decoded_size = u32(header, 19)
        stored_size = u32(header, 23)
        if not decoded_size or not stored_size:
            raise ResourceError(f"Zero-size block at offset {cursor}")
        if decoded_size > max_output or total + decoded_size > max_output:
            raise ResourceError("Declared decoded size exceeds safety limit")
        payload_offset = cursor + HEADER
        if stored_size > remaining - HEADER:
            raise ResourceError(f"Block payload exceeds resource bounds at {cursor}")
        payload = data[payload_offset:payload_offset + stored_size]
        codec = None
        if decoded_size == stored_size:
            kind = "raw-candidate"
        elif len(payload) >= 2 and payload[0] in (0x8C, 0x0C):
            codec = payload[1] & 0x7F
            kind = f"oodle-type-{codec}" if codec in OODLE_TYPES else f"unknown-oodle-type-{codec}"
        else:
            kind = "compressed-or-unknown"
        blocks.append({
            "index": len(blocks), "header_offset": cursor, "version": version,
            "flags": header[10], "decoded_size": decoded_size,
            "stored_size": stored_size, "checksum_field": u32(header, 27),
            "payload_offset": payload_offset, "payload": payload,
            "kind": kind, "oodle_type": codec,
        })
        total += decoded_size
        cursor = payload_offset + stored_size
    if cursor != len(data):
        raise ResourceError("Block chain does not end at resource boundary")
    return blocks


def read_probe(path, name):
    try:
        report = json.loads(path.read_text(encoding="utf-8"))
        matches = [r for r in report["resources"] if r.get("name") == name]
        if len(matches) != 1:
            raise ResourceError(
                f"Expected one resource named {name!r}; found {len(matches)}"
            )
        resource = matches[0]
        raw = bytes.fromhex(resource["full_payload_hex"])
        if (resource.get("stored_size") != len(raw)
                or resource.get("bytes_read") != len(raw)):
            raise ResourceError("Probe metadata does not match payload length")
        return raw
    except ResourceError:
        raise
    except (OSError, UnicodeError, json.JSONDecodeError, KeyError,
            TypeError, ValueError) as exc:
        raise ResourceError(f"Could not load probe resource: {exc}") from exc


def decode_with_ooz(exe, source, expected, destination, limit):
    exe = shutil.which(exe) if os.sep not in exe else exe
    if not exe or not Path(exe).is_file():
        raise ResourceError("Cannot find the requested ooz executable")
    if expected < 0 or expected > limit:
        raise ResourceError("Expected output exceeds configured safety limit")

    code = None
    written = 0
    detail = ""
    try:
        with tempfile.TemporaryFile() as err, destination.open("wb") as out:
            process = subprocess.Popen(
                [exe, "--stdout", str(source)],
                stdout=subprocess.PIPE,
                stderr=err,
            )
            try:
                if process.stdout is None:
                    raise ResourceError("ooz stdout pipe was not created")
                while True:
                    chunk = process.stdout.read(65536)
                    if not chunk:
                        break
                    written += len(chunk)
                    if written > expected or written > limit:
                        process.kill()
                        raise ResourceError("ooz output exceeded the declared block size")
                    out.write(chunk)
                code = process.wait()
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait()
                if process.stdout is not None:
                    process.stdout.close()
            err.seek(0)
            detail = err.read().decode("utf-8", "replace")[-1500:]

        if code != 0 or written != expected:
            raise ResourceError(
                f"ooz failed (exit={code}, bytes={written}/{expected}): {detail}"
            )
    except BaseException:
        destination.unlink(missing_ok=True)
        raise


def process_resource(data, outdir, ooz=None, max_output=MAX_OUTPUT):
    blocks = parse_resource(data, max_output)
    outdir.mkdir(parents=True, exist_ok=True)
    rows = []
    for block in blocks:
        stem = f"block-{block['index']:03d}"
        stored = outdir / f"{stem}.stored.bin"
        decoded = outdir / f"{stem}.decoded.bin"
        stored.write_bytes(block["payload"])
        status = "not-decoded"
        if block["kind"] == "raw-candidate":
            decoded.write_bytes(block["payload"])
            status = "copied-raw-candidate"
        elif block["kind"].startswith("oodle-type-") and ooz:
            decode_with_ooz(
                ooz, stored, block["decoded_size"], decoded, max_output
            )
            status = "decoded-by-ooz"
        elif block["kind"].startswith("oodle-type-"):
            status = "requires-ooz"
        else:
            status = "unsupported-or-unidentified"
        rows.append({
            key: value for key, value in block.items() if key != "payload"
        } | {
            "status": status,
            "stored_file": stored.name,
            "decoded_file": decoded.name if decoded.exists() else None,
        })
    report = {
        "schema": "siwadroid.origins-decoded-resource.v1",
        "resource_size": len(data),
        "block_count": len(blocks),
        "blocks": rows,
        "note": "Blocks are independent; decoded bytes are not assumed to be mesh vertices.",
    }
    (outdir / "resource-report.json").write_text(
        json.dumps(report, indent=2) + "\n"
    )
    return report


# Stable aliases for existing tests and local analysis notebooks.
resource_from_probe = read_probe
process = process_resource


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--resource", type=Path, help="extracted indexed-resource binary")
    group.add_argument("--probe-json", type=Path, help="full-payload LOD probe JSON")
    parser.add_argument("--name", help="exact name in --probe-json")
    parser.add_argument("--output-dir", type=Path, default=Path("siwadroid-decoded-resource"))
    parser.add_argument("--ooz", help="path/name of separately built ooz CLI")
    parser.add_argument("--max-output", type=int, default=MAX_OUTPUT)
    args = parser.parse_args()
    if (args.max_output <= 0 or (args.probe_json and not args.name)
            or (args.resource and args.name)):
        parser.error("Use a positive --max-output; --name is required only with --probe-json")
    try:
        data = read_probe(args.probe_json, args.name) if args.probe_json else args.resource.read_bytes()
        report = process_resource(data, args.output_dir, args.ooz, args.max_output)
    except (OSError, ResourceError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2
    print(f"Resource bytes: {len(data)}; blocks: {report['block_count']}")
    for block in report["blocks"]:
        print(
            f"Block {block['index']}: {block['kind']} "
            f"stored={block['stored_size']} decoded={block['decoded_size']} "
            f"status={block['status']}"
        )
    print(f"Report: {args.output_dir / 'resource-report.json'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

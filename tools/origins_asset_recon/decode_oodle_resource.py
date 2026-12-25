#!/usr/bin/env python3
"""Offline extraction/decoding of observed Origins Forge v2 resource blocks.

Oodle decoding is delegated to a separately built `ooz` CLI. This tool is not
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
HEADER_SIZE = HEADER  # exposed for unit tests and other read-only tooling
OODLE_TYPES = {5, 6, 10, 11, 12}
MAX_OUTPUT = 512 * 1024 * 1024


class ResourceError(RuntimeError):
    pass


def u16(b, o):
    return int.from_bytes(b[o:o + 2], "little")


def u32(b, o):
    return int.from_bytes(b[o:o + 4], "little")


def parse_resource(data, max_output=MAX_OUTPUT):
    """Return block metadata/payloads, with strict length and size bounds."""
    if not data:
        raise ResourceError("Empty resource")
    result, cursor, total = [], 0, 0
    while cursor < len(data):
        rem = len(data) - cursor
        if rem < HEADER:
            raise ResourceError(f"Trailing {rem} bytes cannot hold a header")
        h = data[cursor:cursor + HEADER]
        if h[:8] != MAGIC:
            raise ResourceError(f"Bad block signature at offset {cursor}")
        version = u16(h, 8)
        if version != 2:
            raise ResourceError(f"Unsupported block version {version}")
        decoded, stored = u32(h, 19), u32(h, 23)
        if not decoded or not stored:
            raise ResourceError(f"Zero-size block at offset {cursor}")
        if decoded > max_output or total + decoded > max_output:
            raise ResourceError("Declared decoded size exceeds safety limit")
        start = cursor + HEADER
        if stored > rem - HEADER:
            raise ResourceError(f"Block payload exceeds resource bounds at {cursor}")
        payload = data[start:start + stored]
        codec = None
        if decoded == stored:
            kind = "raw-candidate"
        elif len(payload) >= 2 and payload[0] in (0x8C, 0x0C):
            codec = payload[1] & 0x7F
            kind = f"oodle-type-{codec}" if codec in OODLE_TYPES else f"unknown-oodle-type-{codec}"
        else:
            kind = "compressed-or-unknown"
        result.append({
            "index": len(result), "header_offset": cursor, "version": version,
            "flags": h[10], "decoded_size": decoded, "stored_size": stored,
            "checksum_field": u32(h, 27), "payload_offset": start,
            "payload": payload, "kind": kind, "oodle_type": codec,
        })
        total += decoded
        cursor = start + stored
    if cursor != len(data):
        raise ResourceError("Block chain does not end at resource boundary")
    return result


def read_probe(path, name):
    try:
        report = json.loads(path.read_text(encoding="utf-8"))
        matches = [r for r in report["resources"] if r.get("name") == name]
        if len(matches) != 1:
            raise ResourceError(f"Expected one resource named {name!r}; found {len(matches)}")
        r = matches[0]
        raw = bytes.fromhex(r["full_payload_hex"])
        if r.get("stored_size") != len(raw) or r.get("bytes_read") != len(raw):
            raise ResourceError("Probe metadata does not match payload length")
        return raw
    except (OSError, UnicodeError, json.JSONDecodeError, KeyError, TypeError) as e:
        if isinstance(e, ResourceError):
            raise
        raise ResourceError(f"Could not load probe resource: {e}") from e


def decode_with_ooz(exe, source, expected, destination, limit):
    exe = shutil.which(exe) if os.sep not in exe else exe
    if not exe or not Path(exe).is_file():
        raise ResourceError("Cannot find the requested ooz executable")
    if expected > limit:
        raise ResourceError("Expected output exceeds configured safety limit")
    with tempfile.TemporaryFile() as err, destination.open("wb") as out:
        p = subprocess.Popen([exe, "--stdout", str(source)], stdout=subprocess.PIPE, stderr=err)
        written = 0
        try:
            while True:
                chunk = p.stdout.read(65536)
                if not chunk:
                    break
                written += len(chunk)
                if written > expected or written > limit:
                    p.kill()
                    raise ResourceError("ooz output exceeded the declared block size")
                out.write(chunk)
            code = p.wait()
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()
    if code != 0 or written != expected:
        destination.unlink(missing_ok=True)
        err.seek(0)
        detail = err.read().decode("utf-8", "replace")[-1500:]
        raise ResourceError(f"ooz failed (exit={code}, bytes={written}/{expected}): {detail}")


def process(data, outdir, ooz=None, max_output=MAX_OUTPUT):
    blocks = parse_resource(data, max_output)
    outdir.mkdir(parents=True, exist_ok=True)
    rows = []
    for b in blocks:
        stem = f"block-{b['index']:03d}"
        stored = outdir / f"{stem}.stored.bin"
        decoded = outdir / f"{stem}.decoded.bin"
        stored.write_bytes(b["payload"])
        status = "not-decoded"
        if b["kind"] == "raw-candidate":
            decoded.write_bytes(b["payload"])
            status = "copied-raw-candidate"
        elif b["kind"].startswith("oodle-type-") and ooz:
            decode_with_ooz(ooz, stored, b["decoded_size"], decoded, max_output)
            status = "decoded-by-ooz"
        elif b["kind"].startswith("oodle-type-"):
            status = "requires-ooz"
        else:
            status = "unsupported-or-unidentified"
        rows.append({k: v for k, v in b.items() if k != "payload"} | {
            "status": status, "stored_file": stored.name,
            "decoded_file": decoded.name if decoded.exists() else None,
        })
    report = {"schema": "siwadroid.origins-decoded-resource.v1",
              "resource_size": len(data), "block_count": len(blocks), "blocks": rows,
              "note": "Blocks are independent; decoded bytes are not assumed to be mesh vertices."}
    (outdir / "resource-report.json").write_text(json.dumps(report, indent=2) + "\n")
    return report


# Stable helper aliases used by the unit tests.
resource_from_probe = read_probe
process_resource = process

def main():
    p = argparse.ArgumentParser(description=__doc__)
    g = p.add_mutually_exclusive_group(required=True)
    g.add_argument("--resource", type=Path, help="extracted indexed-resource binary")
    g.add_argument("--probe-json", type=Path, help="full-payload LOD probe JSON")
    p.add_argument("--name", help="exact name in --probe-json")
    p.add_argument("--output-dir", type=Path, default=Path("siwadroid-decoded-resource"))
    p.add_argument("--ooz", help="path/name of separately built ooz CLI")
    p.add_argument("--max-output", type=int, default=MAX_OUTPUT)
    a = p.parse_args()
    if a.max_output <= 0 or (a.probe_json and not a.name) or (a.resource and a.name):
        p.error("Use a positive --max-output; --name is required only with --probe-json")
    try:
        data = read_probe(a.probe_json, a.name) if a.probe_json else a.resource.read_bytes()
        report = process(data, a.output_dir, a.ooz, a.max_output)
    except (OSError, ResourceError) as e:
        print(f"ERROR: {e}", file=sys.stderr)
        return 2
    print(f"Resource bytes: {len(data)}; blocks: {report['block_count']}")
    for b in report["blocks"]:
        print(f"Block {b['index']}: {b['kind']} stored={b['stored_size']} decoded={b['decoded_size']} status={b['status']}")
    print(f"Report: {a.output_dir / 'resource-report.json'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

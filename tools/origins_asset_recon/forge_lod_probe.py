#!/usr/bin/env python3
"""Read-only comparative structure probe for Origins Egypt LOD resources.

Reads bounded prefixes from selected indexed Forge entries. It reports byte
agreement, repeated custom-prefix locations, printable runs and window entropy.
It does not decode geometry or assign semantic meanings to unknown fields.
"""
from __future__ import annotations

import argparse
import json
import math
import sys
from pathlib import Path
from typing import Any

EXPECTED_SCHEMA = "siwadroid.origins-forge-index.v1"
DEFAULT_NAMES = [
    "EGY_RUI_Block_Stone_02A_LOD0",
    "EGY_RUI_Block_Stone_02A_LOD1",
    "EGY_RUI_Block_Stone_02A_LOD2",
    "EGY_RUI_Block_Stone_02A_LOD3",
]
CUSTOM_PREFIX = bytes.fromhex("33 aa fb 57 99 fa 04 10")
MAX_PREFIX_BYTES = 4096


class ProbeError(ValueError):
    pass


def entropy(data: bytes) -> float:
    if not data:
        return 0.0
    counts = [0] * 256
    for b in data:
        counts[b] += 1
    n = len(data)
    return -sum((c / n) * math.log2(c / n) for c in counts if c)


def printable_runs(data: bytes, minimum: int = 5) -> list[dict[str, Any]]:
    runs: list[dict[str, Any]] = []
    start = None
    for i, b in enumerate(data + b"\x00"):
        if 32 <= b <= 126:
            if start is None:
                start = i
        elif start is not None:
            if i - start >= minimum:
                runs.append({"offset": start, "text": data[start:i].decode("ascii")})
            start = None
    return runs


def load_entries(index_path: Path, archive: Path, names: list[str]) -> list[dict[str, Any]]:
    try:
        report = json.loads(index_path.expanduser().read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as exc:
        raise ProbeError(f"cannot read index JSON: {exc}") from exc
    if not isinstance(report, dict) or report.get("schema") != EXPECTED_SCHEMA:
        raise ProbeError(f"index schema must be {EXPECTED_SCHEMA}")
    if report.get("source_file") != archive.name:
        raise ProbeError("index source_file does not match archive filename")
    actual_size = archive.stat().st_size
    if report.get("file_size") != actual_size:
        raise ProbeError("archive size does not match index report")
    if report.get("version") != 28:
        raise ProbeError("only Forge version 28 is supported")
    entries = report.get("entries")
    if not isinstance(entries, list):
        raise ProbeError("index entries must be a list")

    selected = []
    for name in names:
        matches = [e for e in entries if isinstance(e, dict) and e.get("name") == name]
        if len(matches) != 1:
            raise ProbeError(f"expected exactly one entry named {name!r}; found {len(matches)}")
        e = matches[0]
        offset, size = e.get("offset"), e.get("stored_size")
        if (isinstance(offset, bool) or not isinstance(offset, int) or offset < 0 or
            isinstance(size, bool) or not isinstance(size, int) or size <= 0 or
            offset > actual_size or size > actual_size - offset):
            raise ProbeError(f"invalid archive range for {name!r}")
        selected.append(e)
    return selected


def probe_lods(archive: Path, index_path: Path, names: list[str],
               prefix_bytes: int = MAX_PREFIX_BYTES) -> dict[str, Any]:
    if not 1 <= prefix_bytes <= MAX_PREFIX_BYTES:
        raise ProbeError(f"prefix_bytes must be between 1 and {MAX_PREFIX_BYTES}")
    archive = archive.expanduser().resolve(strict=True)
    if not archive.is_file():
        raise ProbeError("archive path is not a regular file")
    entries = load_entries(index_path, archive, names)
    records = []
    payloads: list[bytes] = []
    with archive.open("rb") as stream:
        for entry in entries:
            size = min(prefix_bytes, entry["stored_size"])
            stream.seek(entry["offset"])
            data = stream.read(size)
            if len(data) != size:
                raise ProbeError(f"short read for {entry['name']!r}")
            payloads.append(data)
            records.append({
                "name": entry["name"],
                "entry_index": entry.get("index"),
                "resource_id": entry.get("resource_id"),
                "stored_size": entry["stored_size"],
                "bytes_read": len(data),
                "prefix_hex": data[:64].hex(" "),
                "custom_prefix_offsets": [
                    i for i in range(len(data))
                    if data.startswith(CUSTOM_PREFIX, i)
                ],
                "printable_runs": printable_runs(data),
                "entropy_windows": [
                    {"offset": i, "length": len(data[i:i + 256]),
                     "bits_per_byte": round(entropy(data[i:i + 256]), 4)}
                    for i in range(0, len(data), 256)
                ],
            })

    common_length = min(map(len, payloads))
    agreement = []
    run_start = None
    for offset in range(common_length + 1):
        same = offset < common_length and all(
            payload[offset] == payloads[0][offset] for payload in payloads[1:]
        )
        if same and run_start is None:
            run_start = offset
        elif not same and run_start is not None:
            agreement.append({"start": run_start, "end_exclusive": offset,
                              "length": offset - run_start})
            run_start = None

    return {
        "schema": "siwadroid.origins-lod-structure-probe.v1",
        "source_file": archive.name,
        "prefix_bytes_limit": prefix_bytes,
        "resources": records,
        "cross_resource_byte_agreement": {
            "compared_length": common_length,
            "identical_ranges": agreement,
        },
        "observations": [
            "Offsets are relative to each indexed resource payload.",
            "Byte agreement is a comparison only; it does not establish field semantics.",
            "Entropy windows describe bounded prefixes only.",
            "No decompression, decryption, geometry decoding, extraction or modification occurred.",
        ],
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("forge_file", type=Path)
    parser.add_argument("--index-json", type=Path, required=True)
    parser.add_argument("--prefix-bytes", type=int, default=MAX_PREFIX_BYTES)
    parser.add_argument("--names", nargs="+", default=DEFAULT_NAMES)
    parser.add_argument("-o", "--output", type=Path, default=Path("lod-structure-probe.json"))
    args = parser.parse_args(argv)
    try:
        report = probe_lods(args.forge_file, args.index_json, args.names, args.prefix_bytes)
        args.output.expanduser().write_text(
            json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8"
        )
    except (OSError, ProbeError) as exc:
        print(f"LOD structure probe failed: {exc}", file=sys.stderr)
        return 2
    print(f"Probed resources: {len(report['resources'])}")
    print(f"Output: {args.output.expanduser().resolve()}")
    print("Read-only: no resource payload was modified or decoded.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

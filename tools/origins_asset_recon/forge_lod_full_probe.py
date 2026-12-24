#!/usr/bin/env python3
"""Read-only full-payload structural comparison for selected Origins Forge resources.

This tool reads complete indexed resource payloads into memory subject to strict
per-resource and aggregate limits. It reports hashes, marker/string locations,
entropy windows, pairwise byte agreement and conservative aligned-word views.
It does not decompress, decrypt, extract, decode geometry or modify the archive.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import struct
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
MAX_RESOURCE_BYTES = 16 * 1024 * 1024
MAX_TOTAL_BYTES = 64 * 1024 * 1024
WINDOW_BYTES = 256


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
    for i, b in enumerate(data + b"\\x00"):
        if 32 <= b <= 126:
            if start is None:
                start = i
        elif start is not None:
            if i - start >= minimum:
                runs.append({"offset": start, "length": i - start,
                             "text": data[start:i].decode("ascii")})
            start = None
    return runs


def equal_ranges(payloads: list[bytes]) -> tuple[int, list[dict[str, int]]]:
    length = min(map(len, payloads))
    ranges: list[dict[str, int]] = []
    start = None
    for offset in range(length + 1):
        same = offset < length and all(
            payload[offset] == payloads[0][offset] for payload in payloads[1:]
        )
        if same and start is None:
            start = offset
        elif not same and start is not None:
            ranges.append({"start": start, "end_exclusive": offset,
                           "length": offset - start})
            start = None
    return length, ranges


def pairwise_comparison(a: bytes, b: bytes) -> dict[str, Any]:
    length = min(len(a), len(b))
    prefix = 0
    while prefix < length and a[prefix] == b[prefix]:
        prefix += 1
    ranges: list[dict[str, int]] = []
    start = None
    for offset in range(length + 1):
        same = offset < length and a[offset] == b[offset]
        if same and start is None:
            start = offset
        elif not same and start is not None:
            ranges.append({"start": start, "end_exclusive": offset,
                           "length": offset - start})
            start = None
    return {
        "length_compared": length,
        "common_prefix_bytes": prefix,
        "identical_byte_count": sum(r["length"] for r in ranges),
        "identical_ranges": ranges,
        "different_byte_count": length - sum(r["length"] for r in ranges),
        "length_delta_a_minus_b": len(a) - len(b),
    }


def aligned_words(data: bytes, limit: int = 256) -> list[dict[str, Any]]:
    """Expose raw aligned values only; no field semantics are assigned."""
    out = []
    end = min(len(data) - (len(data) % 4), limit)
    for offset in range(0, end, 4):
        raw = data[offset:offset + 4]
        u32 = struct.unpack("<I", raw)[0]
        f32 = struct.unpack("<f", raw)[0]
        item: dict[str, Any] = {"offset": offset, "hex": raw.hex(" "), "u32_le": u32}
        if math.isfinite(f32) and abs(f32) <= 1_000_000:
            item["f32_le_candidate"] = round(f32, 7)
        out.append(item)
    return out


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
    total = 0
    for name in names:
        matches = [e for e in entries if isinstance(e, dict) and e.get("name") == name]
        if len(matches) != 1:
            raise ProbeError(f"expected exactly one entry named {name!r}; found {len(matches)}")
        entry = matches[0]
        offset, size = entry.get("offset"), entry.get("stored_size")
        if (isinstance(offset, bool) or not isinstance(offset, int) or offset < 0 or
            isinstance(size, bool) or not isinstance(size, int) or size <= 0):
            raise ProbeError(f"invalid archive range for {name!r}")
        if size > MAX_RESOURCE_BYTES:
            raise ProbeError(f"{name!r} exceeds per-resource safety limit ({MAX_RESOURCE_BYTES} bytes)")
        if offset > actual_size or size > actual_size - offset:
            raise ProbeError(f"invalid archive range for {name!r}")
        total += size
        if total > MAX_TOTAL_BYTES:
            raise ProbeError(f"selected resources exceed aggregate safety limit ({MAX_TOTAL_BYTES} bytes)")
        selected.append(entry)
    return selected


def probe_full_payloads(archive: Path, index_path: Path,
                        names: list[str]) -> dict[str, Any]:
    archive = archive.expanduser().resolve(strict=True)
    if not archive.is_file():
        raise ProbeError("archive path is not a regular file")
    entries = load_entries(index_path, archive, names)
    payloads: list[bytes] = []
    records = []
    with archive.open("rb") as stream:
        for entry in entries:
            stream.seek(entry["offset"])
            data = stream.read(entry["stored_size"])
            if len(data) != entry["stored_size"]:
                raise ProbeError(f"short read for {entry['name']!r}")
            payloads.append(data)
            records.append({
                "name": entry["name"],
                "entry_index": entry.get("index"),
                "resource_id": entry.get("resource_id"),
                "archive_offset": entry["offset"],
                "stored_size": len(data),
                "sha256": hashlib.sha256(data).hexdigest(),
                "custom_prefix_offsets": [
                    i for i in range(len(data))
                    if data.startswith(CUSTOM_PREFIX, i)
                ],
                "printable_runs": printable_runs(data),
                "entropy_windows": [
                    {"offset": i, "length": len(data[i:i + WINDOW_BYTES]),
                     "bits_per_byte": round(entropy(data[i:i + WINDOW_BYTES]), 4)}
                    for i in range(0, len(data), WINDOW_BYTES)
                ],
                "aligned_words_first_256_bytes": aligned_words(data),
            })

    common_length, common_ranges = equal_ranges(payloads)
    pairwise = []
    for i in range(len(payloads)):
        for j in range(i + 1, len(payloads)):
            pairwise.append({
                "resource_a": names[i],
                "resource_b": names[j],
                **pairwise_comparison(payloads[i], payloads[j]),
            })

    return {
        "schema": "siwadroid.origins-lod-full-payload-probe.v1",
        "source_file": archive.name,
        "resources_total_bytes": sum(map(len, payloads)),
        "resources": records,
        "all_resource_agreement": {
            "compared_length": common_length,
            "identical_ranges": common_ranges,
        },
        "pairwise_comparisons": pairwise,
        "observations": [
            "All offsets are relative to each indexed resource payload unless archive_offset is stated.",
            "Aligned u32/f32 values are raw interpretations only; no field semantics are assigned.",
            "Entropy is measured in 256-byte windows over complete payloads.",
            "The tool does not decompress, decrypt, extract, decode geometry or modify the archive.",
            "A byte-level structural report is not proof of a renderable mesh format.",
        ],
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("forge_file", type=Path)
    parser.add_argument("--index-json", type=Path, required=True)
    parser.add_argument("--names", nargs="+", default=DEFAULT_NAMES)
    parser.add_argument("-o", "--output", type=Path,
                        default=Path("lod-full-payload-probe.json"))
    args = parser.parse_args(argv)
    try:
        report = probe_full_payloads(args.forge_file, args.index_json, args.names)
        args.output.expanduser().write_text(
            json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8"
        )
    except (OSError, ProbeError) as exc:
        print(f"Full-payload LOD probe failed: {exc}", file=sys.stderr)
        return 2
    print(f"Probed resources: {len(report['resources'])}")
    print(f"Total payload bytes read: {report['resources_total_bytes']}")
    print(f"Output: {args.output.expanduser().resolve()}")
    print("Read-only: complete payloads were read; no decoding or modification occurred.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

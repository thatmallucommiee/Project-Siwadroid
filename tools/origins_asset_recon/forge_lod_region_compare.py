#!/usr/bin/env python3
"""Compare candidate marker-to-name and post-name regions in Origins LOD payloads.

Read-only: this tool reports byte relationships only. It does not assign field
semantics, decompress, decrypt, extract, or decode geometry.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path
from typing import Any

import forge_lod_probe as base

DEFAULT_NAMES = base.DEFAULT_NAMES
MARKER = base.CUSTOM_PREFIX
MAX_POST_NAME_BYTES = 4096


class CompareError(ValueError):
    pass


def equal_ranges(payloads: list[bytes]) -> list[dict[str, int]]:
    if not payloads:
        return []
    n = min(map(len, payloads))
    result: list[dict[str, int]] = []
    start = None
    for i in range(n + 1):
        equal = i < n and all(p[i] == payloads[0][i] for p in payloads[1:])
        if equal and start is None:
            start = i
        elif not equal and start is not None:
            result.append({"start": start, "end_exclusive": i, "length": i-start})
            start = None
    return result


def find_name(data: bytes, expected: str, start: int) -> tuple[int, int]:
    needle = expected.encode("ascii")
    pos = data.find(needle, start)
    if pos < 0:
        raise CompareError(f"resource name {expected!r} not found after marker")
    end = pos + len(needle)
    if end < len(data) and data[end] == 0:
        end += 1
    return pos, end


def compare_regions(archive: Path, index_path: Path,
                    names: list[str], post_name_bytes: int = 256) -> dict[str, Any]:
    if isinstance(post_name_bytes, bool) or not isinstance(post_name_bytes, int) or not 0 <= post_name_bytes <= MAX_POST_NAME_BYTES:
        raise CompareError(f"post-name byte count must be between 0 and {MAX_POST_NAME_BYTES}")
    archive = archive.expanduser().resolve(strict=True)
    if not archive.is_file():
        raise CompareError("archive path is not a regular file")
    entries = base.load_entries(index_path, archive, names)
    records = []
    header_regions: list[bytes] = []
    post_regions: list[bytes] = []
    for entry in entries:
        with archive.open("rb") as stream:
            stream.seek(entry["offset"])
            data = stream.read(entry["stored_size"])
        if len(data) != entry["stored_size"]:
            raise CompareError(f"short read for {entry['name']!r}")
        markers = [i for i in range(len(data)) if data.startswith(MARKER, i)]
        if len(markers) < 2:
            raise CompareError(f"expected at least two markers in {entry['name']!r}")
        marker = markers[1]
        name_start, name_end = find_name(data, entry["name"], marker + len(MARKER))
        region = data[marker:name_start]
        post = data[name_end:name_end + post_name_bytes]
        header_regions.append(region)
        post_regions.append(post)
        records.append({
            "name": entry["name"],
            "entry_index": entry.get("index"),
            "stored_size": entry["stored_size"],
            "second_marker_offset": marker,
            "name_offset": name_start,
            "name_terminator_included": name_end > name_start + len(entry["name"]),
            "marker_to_name_length": len(region),
            "marker_to_name_hex": region.hex(),
            "post_name_offset": name_end,
            "post_name_bytes_read": len(post),
            "post_name_hex": post.hex(),
        })
    return {
        "schema": "siwadroid.origins-lod-region-compare.v1",
        "source_file": archive.name,
        "region_definitions": {
            "marker_to_name": "second exact 8-byte marker, inclusive, to first byte of resource name, exclusive",
            "post_name": "bytes immediately after resource name; includes one NUL terminator if present",
        },
        "resources": records,
        "marker_to_name_byte_agreement": {
            "compared_length": min(map(len, header_regions)),
            "identical_ranges": equal_ranges(header_regions),
        },
        "post_name_byte_agreement": {
            "compared_length": min(map(len, post_regions)),
            "identical_ranges": equal_ranges(post_regions),
        },
        "interpretation_limit": "Offsets, equal-byte ranges and hex are observations only; no field meanings or geometry semantics are inferred.",
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("forge_file", type=Path)
    parser.add_argument("--index-json", type=Path, required=True)
    parser.add_argument("--names", nargs="+", default=DEFAULT_NAMES)
    parser.add_argument("--post-name-bytes", type=int, default=256)
    parser.add_argument("-o", "--output", type=Path, default=Path("lod-region-compare.json"))
    args = parser.parse_args(argv)
    try:
        report = compare_regions(args.forge_file, args.index_json, args.names, args.post_name_bytes)
        args.output.expanduser().write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    except (OSError, base.ProbeError, CompareError) as exc:
        print(f"LOD region comparison failed: {exc}", file=sys.stderr)
        return 2
    print(f"Compared resources: {len(report['resources'])}")
    for item in report["resources"]:
        print(f"{item['name']}: marker-to-name={item['marker_to_name_length']} bytes; post-name={item['post_name_bytes_read']} bytes")
    print(f"Output: {args.output.expanduser().resolve()}")
    print("Read-only: no archive payload was modified or decoded.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Compare candidate marker-to-name and post-name regions in Origins LOD payloads.

Read-only: this tool reports byte relationships only. It does not assign field
semantics, decompress, decrypt, extract, or decode geometry.
"""
from __future__ import annotations

import argparse
import difflib
import json
import re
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


def find_name(data: bytes, expected: str, marker_positions: list[int]) -> tuple[int, int, int, str]:
    """Find the embedded ASCII identifier, tolerating omitted underscores.

    Some observed payload identifiers omit separators present in the Forge
    index (for example, BIO_BoulderLRG_... versus BIO_Boulder_LRG_...). Match
    complete printable identifier runs after removing underscores only.
    """
    expected_key = expected.replace("_", "")
    for match in re.finditer(rb"[A-Za-z0-9_]+", data):
        embedded_run = match.group(0).decode("ascii")
        normalized_run = embedded_run.replace("_", "")
        if not normalized_run.endswith(expected_key):
            continue
        # Some payloads concatenate a short header token directly to the
        # resource identifier (the test fixture uses HEAD + TESTMesh_LOD0).
        # Match only an exact normalized suffix; never fuzzy-match the name.
        suffix_chars = len(expected_key)
        normalized_prefix = normalized_run[:-suffix_chars]
        if normalized_prefix and not re.fullmatch(r"[A-Z]+", normalized_prefix):
            continue
        pos, end = match.span()
        if normalized_prefix:
            # Locate the suffix in the original run while accounting for
            # underscores in the embedded identifier.
            consumed = 0
            suffix_start = pos
            for index, char in enumerate(embedded_run):
                if char != "_":
                    consumed += 1
                if consumed > len(normalized_prefix):
                    suffix_start = pos + index
                    break
        else:
            suffix_start = pos
        pos = suffix_start
        embedded = data[pos:end].decode("ascii")
        preceding = [marker for marker in marker_positions if marker < pos]
        if preceding:
            marker = preceding[-1]
            if end < len(data) and data[end] == 0:
                end += 1
            return marker, pos, end, embedded
    # Do not silently accept fuzzy aliases: report nearby identifiers so the
    # archive/index naming discrepancy can be inspected before changing matching.
    candidates = []
    for match in re.finditer(rb"[A-Za-z0-9_]+", data):
        embedded = match.group(0).decode("ascii")
        key = embedded.replace("_", "")
        score = difflib.SequenceMatcher(None, expected_key, key).ratio()
        if score >= 0.55:
            candidates.append((score, match.start(), match.end(), embedded))
    candidates.sort(key=lambda item: (-item[0], item[1]))
    details = [
        f"{name!r}@0x{start:X} (similarity={score:.2f}, preceding_markers="
        f"{sum(1 for marker in marker_positions if marker < start)})"
        for score, start, _end, name in candidates[:8]
    ]
    suffix = "; nearby identifiers: " + ", ".join(details) if details else "; no nearby ASCII identifier candidates"
    raise CompareError(
        f"resource name {expected!r} (underscore-normalized) not found in indexed payload"
        f"{suffix}"
    )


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
        marker, name_start, name_end, embedded_name = find_name(data, entry["name"], markers)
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
            "embedded_name": embedded_name,
            "embedded_name_matches_index_exactly": embedded_name == entry["name"],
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
            "marker_to_name": "nearest exact 8-byte marker preceding the embedded ASCII identifier matched to the indexed name after removing underscores, inclusive, to the first byte of the identifier, exclusive",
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

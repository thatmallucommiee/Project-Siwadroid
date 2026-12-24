#!/usr/bin/env python3
"""SiwaDroid standalone, read-only Assassin's Creed Origins Forge v28 toolkit.

Commands:
  families  Discover LOD families from the JSON index (metadata only).
  compare   Compare marker/name and post-name regions for explicit resources.
  batch     Discover and compare a batch of LOD families.
  probe     Report full-payload byte, string and entropy observations.

This file uses only the Python standard library. It does not extract, modify,
decompress, decrypt, or decode game assets. No field or geometry semantics
are inferred from byte patterns.
"""
from __future__ import annotations

import argparse
import difflib
import json
import math
import re
import sys
from pathlib import Path
from typing import Any

EXPECTED_SCHEMA = "siwadroid.origins-forge-index.v1"
CUSTOM_PREFIX = bytes.fromhex("33 aa fb 57 99 fa 04 10")
LOD_SUFFIX = re.compile(r"^(?P<family>.+)_LOD(?P<lod>0|[1-9][0-9]*)$")
IDENTIFIER = re.compile(rb"[A-Za-z0-9_]+")
MAX_RESOURCE_BYTES = 64 * 1024 * 1024
MAX_POST_NAME_BYTES = 4096
DEFAULT_NAMES = [
    "EGY_RUI_Block_Stone_02A_LOD0",
    "EGY_RUI_Block_Stone_02A_LOD1",
    "EGY_RUI_Block_Stone_02A_LOD2",
    "EGY_RUI_Block_Stone_02A_LOD3",
]


class ToolkitError(ValueError):
    pass


def read_index(index_path: Path, archive: Path, check_size: bool = True) -> dict[str, Any]:
    try:
        report = json.loads(index_path.expanduser().read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as exc:
        raise ToolkitError(f"cannot read index JSON: {exc}") from exc
    if not isinstance(report, dict) or report.get("schema") != EXPECTED_SCHEMA:
        raise ToolkitError(f"index schema must be {EXPECTED_SCHEMA}")
    if report.get("source_file") != archive.name:
        raise ToolkitError("index source_file does not match archive filename")
    if report.get("version") != 28:
        raise ToolkitError("only Forge version 28 is supported")
    if not isinstance(report.get("entries"), list):
        raise ToolkitError("index entries must be a list")
    if check_size and report.get("file_size") != archive.stat().st_size:
        raise ToolkitError("archive size does not match index report")
    return report


def validate_entry(entry: dict[str, Any], archive_size: int) -> None:
    offset, size = entry.get("offset"), entry.get("stored_size")
    name = entry.get("name", "<unnamed>")
    if (isinstance(offset, bool) or not isinstance(offset, int) or offset < 0 or
        isinstance(size, bool) or not isinstance(size, int) or size <= 0 or
        size > MAX_RESOURCE_BYTES or offset > archive_size or size > archive_size - offset):
        raise ToolkitError(f"invalid or excessive archive range for {name!r}")


def load_entries(report: dict[str, Any], archive: Path,
                 names: list[str]) -> list[dict[str, Any]]:
    selected = []
    entries = report["entries"]
    for name in names:
        matches = [e for e in entries if isinstance(e, dict) and e.get("name") == name]
        if len(matches) != 1:
            raise ToolkitError(f"expected exactly one index entry named {name!r}; found {len(matches)}")
        validate_entry(matches[0], archive.stat().st_size)
        selected.append(matches[0])
    return selected


def discover_families(report: dict[str, Any], min_lods: int = 4,
                      required_lods: set[int] | None = None,
                      family_prefix: str | None = None) -> list[dict[str, Any]]:
    if min_lods < 1:
        raise ToolkitError("min_lods must be at least 1")
    grouped: dict[str, dict[int, dict[str, Any]]] = {}
    duplicates: dict[str, list[int]] = {}
    for entry in report["entries"]:
        if not isinstance(entry, dict) or not isinstance(entry.get("name"), str):
            continue
        match = LOD_SUFFIX.fullmatch(entry["name"])
        if not match:
            continue
        family = match.group("family")
        if family_prefix and not family.startswith(family_prefix):
            continue
        lod = int(match.group("lod"))
        members = grouped.setdefault(family, {})
        if lod in members:
            duplicates.setdefault(family, []).append(lod)
        else:
            members[lod] = entry
    results = []
    for family, members in grouped.items():
        lods = sorted(members)
        if duplicates.get(family) or len(lods) < min_lods:
            continue
        if required_lods is not None and not required_lods.issubset(members):
            continue
        results.append({
            "family": family, "lod_count": len(lods), "lods": lods,
            "complete_required_lods": sorted(required_lods) if required_lods is not None else None,
            "total_stored_bytes": sum(int(members[lod].get("stored_size", 0)) for lod in lods),
            "resources": [
                {"lod": lod, "name": members[lod]["name"],
                 "entry_index": members[lod].get("index"),
                 "stored_size": members[lod].get("stored_size"),
                 "resource_id": members[lod].get("resource_id")}
                for lod in lods
            ],
        })
    results.sort(key=lambda item: (-item["lod_count"], item["family"].casefold()))
    return results


def equal_ranges(payloads: list[bytes]) -> list[dict[str, int]]:
    if not payloads:
        return []
    common = min(map(len, payloads))
    ranges: list[dict[str, int]] = []
    start = None
    for offset in range(common + 1):
        same = offset < common and all(p[offset] == payloads[0][offset] for p in payloads[1:])
        if same and start is None:
            start = offset
        elif not same and start is not None:
            ranges.append({"start": start, "end_exclusive": offset, "length": offset - start})
            start = None
    return ranges


def find_embedded_name(data: bytes, expected: str,
                       marker_positions: list[int]) -> tuple[int, int, int, str]:
    """Exact match after underscore removal; fuzzy candidates are diagnostics only."""
    expected_key = expected.replace("_", "")
    identifiers = list(IDENTIFIER.finditer(data))
    for match in identifiers:
        embedded_run = match.group(0).decode("ascii")
        normalized_run = embedded_run.replace("_", "")
        if not normalized_run.endswith(expected_key):
            continue
        # Permit a fused uppercase header token, but require the complete
        # resource identifier as an exact normalized suffix.
        normalized_prefix = normalized_run[:-len(expected_key)] if expected_key else normalized_run
        if normalized_prefix and not re.fullmatch(r"[A-Z]+", normalized_prefix):
            continue
        pos, end = match.span()
        if normalized_prefix:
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

    candidates = []
    for match in identifiers:
        embedded = match.group(0).decode("ascii")
        score = difflib.SequenceMatcher(None, expected_key, embedded.replace("_", "")).ratio()
        if score >= 0.55:
            preceding_count = sum(1 for marker in marker_positions if marker < match.start())
            candidates.append((score, match.start(), embedded, preceding_count))
    candidates.sort(key=lambda item: (-item[0], item[1]))
    details = [
        f"{name!r}@0x{offset:X} (similarity={score:.2f}, preceding_markers={count})"
        for score, offset, name, count in candidates[:8]
    ]
    suffix = "; nearby identifiers: " + ", ".join(details) if details else "; no nearby ASCII identifier candidates"
    raise ToolkitError(
        f"resource name {expected!r} (underscore-normalized) not found in indexed payload{suffix}"
    )


def compare_resources(archive: Path, report: dict[str, Any], names: list[str],
                      post_name_bytes: int) -> list[dict[str, Any]]:
    if not 0 <= post_name_bytes <= MAX_POST_NAME_BYTES:
        raise ToolkitError(f"post-name byte count must be between 0 and {MAX_POST_NAME_BYTES}")
    entries = load_entries(report, archive, names)
    records = []
    with archive.open("rb") as stream:
        for entry in entries:
            stream.seek(entry["offset"])
            data = stream.read(entry["stored_size"])
            if len(data) != entry["stored_size"]:
                raise ToolkitError(f"short read for {entry['name']!r}")
            markers = [m.start() for m in re.finditer(re.escape(CUSTOM_PREFIX), data)]
            if len(markers) < 2:
                raise ToolkitError(f"expected at least two markers in {entry['name']!r}")
            marker, name_start, name_end, embedded = find_embedded_name(data, entry["name"], markers)
            header = data[marker:name_start]
            post = data[name_end:name_end + post_name_bytes]
            records.append({
                "name": entry["name"], "entry_index": entry.get("index"),
                "stored_size": entry["stored_size"], "second_marker_offset": marker,
                "name_offset": name_start, "embedded_name": embedded,
                "embedded_name_matches_index_exactly": embedded == entry["name"],
                "name_terminator_included": name_end > name_start + len(embedded),
                "marker_to_name_length": len(header), "marker_to_name_hex": header.hex(),
                "post_name_offset": name_end, "post_name_bytes_read": len(post),
                "post_name_hex": post.hex(),
            })
    return records


def entropy(data: bytes) -> float:
    if not data:
        return 0.0
    counts = [0] * 256
    for byte in data:
        counts[byte] += 1
    n = len(data)
    return -sum((count / n) * math.log2(count / n) for count in counts if count)


def printable_runs(data: bytes, minimum: int = 5) -> list[dict[str, Any]]:
    runs = []
    start = None
    for i, byte in enumerate(data + b"\x00"):
        if 32 <= byte <= 126:
            if start is None:
                start = i
        elif start is not None:
            if i - start >= minimum:
                runs.append({"offset": start, "text": data[start:i].decode("ascii")})
            start = None
    return runs


def write_report(path: Path, report: dict[str, Any]) -> None:
    target = path.expanduser()
    target.parent.mkdir(parents=True, exist_ok=True)
    temporary = target.with_name(target.name + ".tmp")
    temporary.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    temporary.replace(target)


def command_families(args: argparse.Namespace) -> int:
    archive = args.forge_file.expanduser().resolve(strict=True)
    if not archive.is_file():
        raise ToolkitError("archive path is not a regular file")
    index = read_index(args.index_json, archive, check_size=False)
    required = ({int(item) for item in args.required_lods.split(",") if item.strip()}
                if args.required_lods.strip() else None)
    families = discover_families(index, args.min_lods, required, args.family_prefix)
    if args.limit:
        families = families[:args.limit]
    output = {
        "schema": "siwadroid.origins-lod-family-discovery.v1",
        "source_file": index["source_file"], "archive_version": index["version"],
        "method": "exact resource-name suffix grouping: <family>_LOD<number>",
        "payloads_read": False, "family_count": len(families), "families": families,
        "interpretation_limit": "Name grouping is a discovery heuristic; it does not prove shared geometry or a common payload schema.",
    }
    write_report(args.output, output)
    print(f"Complete LOD families reported: {len(families)}")
    print(f"Output: {args.output.expanduser().resolve()}")
    print("Metadata-only: no archive payloads were opened.")
    return 0


def command_compare(args: argparse.Namespace) -> int:
    archive = args.forge_file.expanduser().resolve(strict=True)
    index = read_index(args.index_json, archive)
    records = compare_resources(archive, index, args.names, args.post_name_bytes)
    headers = [bytes.fromhex(item["marker_to_name_hex"]) for item in records]
    posts = [bytes.fromhex(item["post_name_hex"]) for item in records]
    output = {
        "schema": "siwadroid.origins-lod-region-compare.v1",
        "source_file": archive.name, "resources": records,
        "marker_to_name_byte_agreement": {
            "compared_length": min(map(len, headers)), "identical_ranges": equal_ranges(headers)},
        "post_name_byte_agreement": {
            "compared_length": min(map(len, posts)), "identical_ranges": equal_ranges(posts)},
        "interpretation_limit": "Byte offsets and agreements are observations only; no field meanings or geometry semantics are inferred.",
    }
    write_report(args.output, output)
    print(f"Compared resources: {len(records)}")
    print(f"Output: {args.output.expanduser().resolve()}")
    print("Read-only: no archive payload was modified or decoded.")
    return 0


def command_batch(args: argparse.Namespace) -> int:
    archive = args.forge_file.expanduser().resolve(strict=True)
    if not archive.is_file():
        raise ToolkitError("archive path is not a regular file")
    if args.max_families < 1:
        raise ToolkitError("max_families must be at least 1")
    if not 0 <= args.post_name_bytes <= MAX_POST_NAME_BYTES:
        raise ToolkitError(f"post-name byte count must be between 0 and {MAX_POST_NAME_BYTES}")
    index = read_index(args.index_json, archive)
    required = ({int(item) for item in args.required_lods.split(",") if item.strip()}
                if args.required_lods.strip() else None)
    discovered = discover_families(index, args.min_lods, required, args.family_prefix)
    selected = discovered[:args.max_families]
    reports = []
    failed_families = []
    # Isolate failures by family. One malformed or differently named resource
    # must not discard valid comparisons from the rest of a large batch.
    for family in selected:
        names = [resource["name"] for resource in family["resources"]]
        try:
            family_records = compare_resources(archive, index, names, args.post_name_bytes)
        except ToolkitError as exc:
            failed_families.append({
                "family": family["family"], "lods": family["lods"],
                "resources": names, "error": str(exc),
            })
            continue
        headers = [bytes.fromhex(record["marker_to_name_hex"]) for record in family_records]
        posts = [bytes.fromhex(record["post_name_hex"]) for record in family_records]
        reports.append({
            "family": family["family"], "lods": family["lods"], "resources": family_records,
            "marker_to_name_byte_agreement": {
                "compared_length": min(map(len, headers)), "identical_ranges": equal_ranges(headers)},
            "post_name_byte_agreement": {
                "compared_length": min(map(len, posts)), "identical_ranges": equal_ranges(posts)},
        })
    output = {
        "schema": "siwadroid.origins-lod-batch-compare.v1",
        "source_file": archive.name,
        "selection": {
            "discovery_method": "exact resource-name suffix grouping: <family>_LOD<number>",
            "min_lods": args.min_lods,
            "required_lods": sorted(required) if required is not None else None,
            "family_prefix": args.family_prefix,
            "discovered_family_count": len(discovered),
            "compared_family_count": len(reports),
            "failed_family_count": len(failed_families),
            "max_families": args.max_families,
        },
        "post_name_bytes_requested": args.post_name_bytes,
        "families": reports, "failed_families": failed_families,
        "interpretation_limit": "Name grouping and byte-agreement ranges are observations only. They do not prove common geometry or establish field semantics.",
    }
    write_report(args.output, output)
    print(f"Discovered complete families: {len(discovered)}")
    print(f"Compared families: {len(reports)}")
    print(f"Families with resource errors: {len(failed_families)}")
    for family in failed_families:
        print(f"SKIPPED {family['family']}: {family['error']}")
    for family in reports:
        lengths = sorted({item["marker_to_name_length"] for item in family["resources"]})
        print(f"{family['family']}: {len(family['resources'])} LODs; marker-to-name lengths={lengths}")
    print(f"Output: {args.output.expanduser().resolve()}")
    print("Read-only: resource payloads were read for comparison; none were modified or decoded.")
    return 0


def command_probe(args: argparse.Namespace) -> int:
    archive = args.forge_file.expanduser().resolve(strict=True)
    index = read_index(args.index_json, archive)
    entries = load_entries(index, archive, args.names)
    resources = []
    payloads = []
    with archive.open("rb") as stream:
        for entry in entries:
            stream.seek(entry["offset"])
            data = stream.read(entry["stored_size"])
            if len(data) != entry["stored_size"]:
                raise ToolkitError(f"short read for {entry['name']!r}")
            payloads.append(data)
            resources.append({
                "name": entry["name"], "entry_index": entry.get("index"),
                "resource_id": entry.get("resource_id"), "stored_size": len(data),
                "custom_prefix_offsets": [m.start() for m in re.finditer(re.escape(CUSTOM_PREFIX), data)],
                "printable_runs": printable_runs(data),
                "entropy_windows": [
                    {"offset": offset, "length": len(data[offset:offset + 256]),
                     "bits_per_byte": round(entropy(data[offset:offset + 256]), 4)}
                    for offset in range(0, len(data), 256)],
                "full_payload_hex": data.hex(),
            })
    common = min(map(len, payloads))
    output = {
        "schema": "siwadroid.origins-lod-full-payload-probe.v1",
        "source_file": archive.name, "read_mode": "complete indexed resource payloads",
        "resources": resources,
        "cross_resource_byte_agreement": {"compared_length": common,
                                            "identical_ranges": equal_ranges(payloads)},
        "observations": [
            "Offsets are relative to each indexed resource payload.",
            "Byte agreement, entropy and printable strings do not establish field semantics.",
            "No decompression, decryption, geometry decoding, extraction or modification occurred."],
    }
    write_report(args.output, output)
    print(f"Probed resources: {len(resources)}")
    print(f"Total payload bytes: {sum(item['stored_size'] for item in resources)}")
    print(f"Output: {args.output.expanduser().resolve()}")
    print("Read-only: no resource payload was modified or decoded.")
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    def common(command: argparse.ArgumentParser) -> None:
        command.add_argument("forge_file", type=Path)
        command.add_argument("--index-json", type=Path, required=True)
        command.add_argument("-o", "--output", type=Path, required=True)

    families = sub.add_parser("families", help="metadata-only LOD family discovery")
    common(families)
    families.add_argument("--min-lods", type=int, default=4)
    families.add_argument("--required-lods", default="0,1,2,3")
    families.add_argument("--family-prefix")
    families.add_argument("--limit", type=int, default=0)

    compare = sub.add_parser("compare", help="compare explicit resources")
    common(compare)
    compare.add_argument("--names", nargs="+", default=DEFAULT_NAMES)
    compare.add_argument("--post-name-bytes", type=int, default=256)

    batch = sub.add_parser("batch", help="discover and compare LOD families")
    common(batch)
    batch.add_argument("--post-name-bytes", type=int, default=256)
    batch.add_argument("--min-lods", type=int, default=4)
    batch.add_argument("--required-lods", default="0,1,2,3")
    batch.add_argument("--family-prefix")
    batch.add_argument("--max-families", type=int, default=12)

    probe = sub.add_parser("probe", help="full-payload structural observations")
    common(probe)
    probe.add_argument("--names", nargs="+", default=DEFAULT_NAMES)
    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    handlers = {"families": command_families, "compare": command_compare,
                "batch": command_batch, "probe": command_probe}
    try:
        if getattr(args, "limit", 0) < 0:
            raise ToolkitError("limit cannot be negative")
        return handlers[args.command](args)
    except (OSError, ToolkitError, ValueError) as exc:
        print(f"SiwaDroid Forge toolkit failed: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())

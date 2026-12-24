#!/usr/bin/env python3
"""Batch-compare marker/name and post-name regions for discovered LOD families."""
from __future__ import annotations
import argparse, json, sys
from pathlib import Path
from typing import Any
import forge_lod_family_scan as scanner
import forge_lod_region_compare as comparator

def batch_compare(archive: Path, index_path: Path, post_name_bytes: int = 256,
                  min_lods: int = 4, required_lods: set[int] | None = None,
                  family_prefix: str | None = None, max_families: int = 12) -> dict[str, Any]:
    archive = archive.expanduser().resolve(strict=True)
    if not archive.is_file():
        raise scanner.FamilyScanError("archive path is not a regular file")
    if max_families < 1:
        raise scanner.FamilyScanError("max_families must be at least 1")
    if not 0 <= post_name_bytes <= comparator.MAX_POST_NAME_BYTES:
        raise comparator.CompareError(f"post-name byte count must be between 0 and {comparator.MAX_POST_NAME_BYTES}")
    index = scanner.load_index(index_path, archive)
    discovered = scanner.discover_families(index, min_lods, required_lods, family_prefix)
    selected = discovered[:max_families]
    all_names = [resource["name"] for family in selected for resource in family["resources"]]
    comparison = comparator.compare_regions(archive, index_path, all_names, post_name_bytes)
    records_by_name = {record["name"]: record for record in comparison["resources"]}
    reports = []
    for family in selected:
        records = [records_by_name[resource["name"]] for resource in family["resources"]]
        headers = [bytes.fromhex(record["marker_to_name_hex"]) for record in records]
        posts = [bytes.fromhex(record["post_name_hex"]) for record in records]
        reports.append({
            "family": family["family"], "lods": family["lods"],
            "resources": records,
            "marker_to_name_byte_agreement": {
                "compared_length": min(map(len, headers)),
                "identical_ranges": comparator.equal_ranges(headers),
            },
            "post_name_byte_agreement": {
                "compared_length": min(map(len, posts)),
                "identical_ranges": comparator.equal_ranges(posts),
            },
        })
    return {
        "schema": "siwadroid.origins-lod-batch-compare.v1", "source_file": archive.name,
        "selection": {
            "discovery_method": "exact resource-name suffix grouping: <family>_LOD<number>",
            "min_lods": min_lods,
            "required_lods": sorted(required_lods) if required_lods is not None else None,
            "family_prefix": family_prefix, "discovered_family_count": len(discovered),
            "compared_family_count": len(reports), "max_families": max_families,
        },
        "post_name_bytes_requested": post_name_bytes, "families": reports,
        "interpretation_limit": "All offsets and byte-agreement ranges are observations only. Automatic name grouping does not prove common geometry; no fields or geometry semantics are inferred."
    }

def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("forge_file", type=Path)
    parser.add_argument("--index-json", type=Path, required=True)
    parser.add_argument("--post-name-bytes", type=int, default=256)
    parser.add_argument("--min-lods", type=int, default=4)
    parser.add_argument("--required-lods", default="0,1,2,3")
    parser.add_argument("--family-prefix", default=None)
    parser.add_argument("--max-families", type=int, default=12)
    parser.add_argument("-o", "--output", type=Path, default=Path("lod-batch-compare.json"))
    args = parser.parse_args(argv)
    try:
        required = ({int(x) for x in args.required_lods.split(",") if x.strip()}
                    if args.required_lods.strip() else None)
        report = batch_compare(args.forge_file, args.index_json, args.post_name_bytes,
                               args.min_lods, required, args.family_prefix, args.max_families)
        args.output.expanduser().write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    except (OSError, scanner.FamilyScanError, comparator.CompareError, ValueError) as exc:
        print(f"LOD batch comparison failed: {exc}", file=sys.stderr); return 2
    print(f"Discovered complete families: {report['selection']['discovered_family_count']}")
    print(f"Compared families: {report['selection']['compared_family_count']}")
    for family in report["families"]:
        lengths = sorted({r["marker_to_name_length"] for r in family["resources"]})
        print(f"{family['family']}: {len(family['resources'])} LODs; marker-to-name lengths={lengths}")
    print(f"Output: {args.output.expanduser().resolve()}")
    print("Read-only: resource payloads were read for comparison; none were modified or decoded.")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())

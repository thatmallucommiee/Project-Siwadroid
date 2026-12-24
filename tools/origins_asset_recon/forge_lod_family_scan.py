#!/usr/bin/env python3
"""Discover named LOD families from an Origins Forge v28 index (metadata only).

A family is a resource-name stem followed by the exact suffix _LOD<number>.
No archive payloads are opened. Discovery is heuristic name grouping, not proof
that grouped resources are geometrically related.
"""
from __future__ import annotations
import argparse, json, re, sys
from pathlib import Path
from typing import Any

EXPECTED_SCHEMA = "siwadroid.origins-forge-index.v1"
LOD_SUFFIX = re.compile(r"^(?P<family>.+)_LOD(?P<lod>0|[1-9][0-9]*)$")

class FamilyScanError(ValueError):
    pass

def load_index(path: Path, archive: Path) -> dict[str, Any]:
    try:
        report = json.loads(path.expanduser().read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as exc:
        raise FamilyScanError(f"cannot read index JSON: {exc}") from exc
    if not isinstance(report, dict) or report.get("schema") != EXPECTED_SCHEMA:
        raise FamilyScanError(f"index schema must be {EXPECTED_SCHEMA}")
    if report.get("source_file") != archive.name:
        raise FamilyScanError("index source_file does not match archive filename")
    if report.get("version") != 28:
        raise FamilyScanError("only Forge version 28 is supported")
    if not isinstance(report.get("entries"), list):
        raise FamilyScanError("index entries must be a list")
    return report

def discover_families(report: dict[str, Any], min_lods: int = 4,
                      required_lods: set[int] | None = None,
                      family_prefix: str | None = None) -> list[dict[str, Any]]:
    if min_lods < 1:
        raise FamilyScanError("min_lods must be at least 1")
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
    results.sort(key=lambda x: (-x["lod_count"], x["family"].casefold()))
    return results

def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("forge_file", type=Path, help="archive path; only its basename is checked")
    parser.add_argument("--index-json", type=Path, required=True)
    parser.add_argument("--min-lods", type=int, default=4)
    parser.add_argument("--required-lods", default="0,1,2,3")
    parser.add_argument("--family-prefix", default=None)
    parser.add_argument("--limit", type=int, default=0, help="0 reports all matching families")
    parser.add_argument("-o", "--output", type=Path, default=Path("lod-families.json"))
    args = parser.parse_args(argv)
    try:
        if args.limit < 0:
            raise FamilyScanError("limit cannot be negative")
        required = ({int(x) for x in args.required_lods.split(",") if x.strip()}
                    if args.required_lods.strip() else None)
        report = load_index(args.index_json, args.forge_file.expanduser())
        families = discover_families(report, args.min_lods, required, args.family_prefix)
        if args.limit:
            families = families[:args.limit]
        output = {
            "schema": "siwadroid.origins-lod-family-discovery.v1",
            "source_file": report["source_file"], "archive_version": report["version"],
            "method": "exact resource-name suffix grouping: <family>_LOD<number>",
            "payloads_read": False, "family_count": len(families), "families": families,
            "interpretation_limit": "Name grouping is a discovery heuristic; it does not prove shared geometry, matching topology, or a common payload schema."
        }
        args.output.expanduser().write_text(json.dumps(output, indent=2) + "\n", encoding="utf-8")
    except (OSError, FamilyScanError, ValueError) as exc:
        print(f"LOD family scan failed: {exc}", file=sys.stderr); return 2
    print(f"Complete LOD families reported: {len(families)}")
    for family in families[:20]:
        sizes = ", ".join(f"L{r['lod']}={r['stored_size']}" for r in family["resources"])
        print(f"{family['family']}: {sizes}")
    if len(families) > 20: print(f"... {len(families)-20} more families in report")
    print(f"Output: {args.output.expanduser().resolve()}")
    print("Metadata-only: no archive payloads were opened.")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())

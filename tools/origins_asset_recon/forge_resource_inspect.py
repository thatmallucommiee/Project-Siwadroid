#!/usr/bin/env python3
"""Read-only, bounded header inspection for one indexed Origins Forge resource.

This utility pairs a Forge v28 index JSON report with its source archive and reads
only a small prefix of one selected resource. It never writes or extracts payloads.
Signature matches are literal observations, not proof of a resource's full format.
"""

from __future__ import annotations

import argparse
import json
import math
import sys
from pathlib import Path
from typing import Any


EXPECTED_SCHEMA = "siwadroid.origins-forge-index.v1"
MAX_PREVIEW_BYTES = 4096
DEFAULT_PREVIEW_BYTES = 128

# Exact public/container signatures. Unknown or compressed payloads remain unknown.
SIGNATURES: tuple[tuple[bytes, str], ...] = (
    (b"DDS ", "dds-texture"),
    (b"\x89PNG\r\n\x1a\n", "png-image"),
    (b"\xff\xd8\xff", "jpeg-image"),
    (b"\xabKTX 11\xbb\r\n\x1a\n", "ktx-texture"),
    (b"\xabKTX 20\xbb\r\n\x1a\n", "ktx2-texture"),
    (b"RIFF", "riff-container"),
    (b"OggS", "ogg-container"),
    (b"FSB5", "fmod-fsb5-bank"),
    (b"AKPK", "akpk-container"),
    (b"\x28\xb5\x2f\xfd", "zstandard-frame"),
    (b"\x1f\x8b", "gzip-stream"),
    (b"PK\x03\x04", "zip-local-file"),
    (b"\x04\x22\x4d\x18", "lz4-frame"),
)


class ResourceInspectError(ValueError):
    """Raised when an index report or selected resource cannot be inspected."""


def _as_nonnegative_int(value: Any, field: str) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or value < 0:
        raise ResourceInspectError(f"invalid {field}: expected a non-negative integer")
    return value


def detect_signatures(data: bytes) -> list[str]:
    """Return every exact known signature matching the start of the preview."""
    return [label for magic, label in SIGNATURES if data.startswith(magic)]


def shannon_entropy(data: bytes) -> float:
    """Calculate Shannon entropy for the preview only, not the full resource."""
    if not data:
        return 0.0
    counts = [0] * 256
    for byte in data:
        counts[byte] += 1
    length = len(data)
    return -sum(
        (count / length) * math.log2(count / length)
        for count in counts
        if count
    )


def _load_index_report(index_json: Path, forge_path: Path) -> dict[str, Any]:
    try:
        report = json.loads(index_json.expanduser().read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as exc:
        raise ResourceInspectError(f"cannot read index JSON: {exc}") from exc

    if not isinstance(report, dict) or report.get("schema") != EXPECTED_SCHEMA:
        raise ResourceInspectError(f"index JSON schema must be {EXPECTED_SCHEMA}")

    source_name = report.get("source_file")
    if source_name != forge_path.name:
        raise ResourceInspectError(
            f"index source_file is {source_name!r}, but archive is {forge_path.name!r}"
        )

    reported_size = _as_nonnegative_int(report.get("file_size"), "file_size")
    actual_size = forge_path.stat().st_size
    if reported_size != actual_size:
        raise ResourceInspectError(
            f"archive size mismatch: index reports {reported_size}, actual size is {actual_size}"
        )

    version = _as_nonnegative_int(report.get("version"), "version")
    if version != 28:
        raise ResourceInspectError(f"index report version is {version}; expected 28")

    entries = report.get("entries")
    if not isinstance(entries, list):
        raise ResourceInspectError("index JSON has no valid entries list")
    return report


def inspect_resource(
    forge_path: Path,
    index_json: Path,
    *,
    entry_index: int | None = None,
    name: str | None = None,
    preview_bytes: int = DEFAULT_PREVIEW_BYTES,
) -> dict[str, Any]:
    """Read a bounded prefix from exactly one indexed resource."""
    if (entry_index is None) == (name is None):
        raise ResourceInspectError("select exactly one resource using --entry-index or --name")
    preview_bytes = _as_nonnegative_int(preview_bytes, "preview_bytes")
    if not 1 <= preview_bytes <= MAX_PREVIEW_BYTES:
        raise ResourceInspectError(
            f"preview size must be between 1 and {MAX_PREVIEW_BYTES} bytes"
        )

    forge_path = forge_path.expanduser().resolve(strict=True)
    if not forge_path.is_file():
        raise ResourceInspectError(f"not a regular file: {forge_path}")

    report = _load_index_report(index_json, forge_path)
    entries = report["entries"]

    if entry_index is not None:
        selected_index = _as_nonnegative_int(entry_index, "entry index")
        matches = [
            item for item in entries
            if isinstance(item, dict) and item.get("index") == selected_index
        ]
    else:
        matches = [
            item for item in entries
            if isinstance(item, dict) and item.get("name") == name
        ]

    if not matches:
        selector = f"index {entry_index}" if entry_index is not None else f"name {name!r}"
        raise ResourceInspectError(f"no indexed resource found for {selector}")
    if len(matches) != 1:
        raise ResourceInspectError(
            f"selection matched {len(matches)} entries; select by a unique entry index"
        )

    entry = matches[0]
    offset = _as_nonnegative_int(entry.get("offset"), "resource offset")
    stored_size = _as_nonnegative_int(entry.get("stored_size"), "stored_size")
    actual_size = forge_path.stat().st_size
    if offset > actual_size or stored_size > actual_size - offset:
        raise ResourceInspectError("selected resource range is outside the archive")
    if stored_size == 0:
        raise ResourceInspectError("selected resource has zero stored size")

    read_length = min(preview_bytes, stored_size)
    with forge_path.open("rb") as stream:
        stream.seek(offset)
        preview = stream.read(read_length)
    if len(preview) != read_length:
        raise ResourceInspectError(
            f"short read: requested {read_length} bytes, received {len(preview)}"
        )

    printable_count = sum(32 <= byte <= 126 for byte in preview)
    return {
        "schema": "siwadroid.origins-forge-resource-preview.v1",
        "source_file": forge_path.name,
        "archive_version": report.get("version"),
        "entry": {
            "index": entry.get("index"),
            "resource_id": entry.get("resource_id"),
            "name": entry.get("name"),
            "offset": offset,
            "stored_size": stored_size,
            "umac": entry.get("umac"),
            "metadata_field_40": entry.get("metadata_field_40"),
        },
        "preview": {
            "bytes_read": len(preview),
            "hex": preview.hex(" "),
            "ascii": "".join(chr(b) if 32 <= b <= 126 else "." for b in preview),
            "exact_signature_hints": detect_signatures(preview),
            "preview_shannon_entropy_bits_per_byte": round(shannon_entropy(preview), 4),
            "printable_byte_ratio": round(printable_count / len(preview), 4),
        },
        "limitations": [
            "Only the selected resource prefix was read; the full payload was not scanned.",
            "Entropy and printable-byte ratio describe the preview only.",
            "Signature hints are exact prefix matches and do not identify unknown formats.",
            "No decompression, decryption, extraction, or file modification was performed.",
            "metadata_field_40 is preserved as an unknown field.",
        ],
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("forge_file", type=Path)
    parser.add_argument("--index-json", type=Path, required=True)
    selector = parser.add_mutually_exclusive_group(required=True)
    selector.add_argument("--entry-index", type=int)
    selector.add_argument("--name", help="Exact resource name from the index report")
    parser.add_argument(
        "--preview-bytes",
        type=int,
        default=DEFAULT_PREVIEW_BYTES,
        help=f"Bytes to read (1-{MAX_PREVIEW_BYTES}; default: {DEFAULT_PREVIEW_BYTES})",
    )
    args = parser.parse_args(argv)

    try:
        result = inspect_resource(
            args.forge_file,
            args.index_json,
            entry_index=args.entry_index,
            name=args.name,
            preview_bytes=args.preview_bytes,
        )
    except (OSError, ResourceInspectError) as exc:
        print(f"Resource inspection failed: {exc}", file=sys.stderr)
        return 2

    print(json.dumps(result, indent=2, ensure_ascii=False))
    print(
        "Read-only preview: no resource payload was extracted, decoded, "
        "decompressed, decrypted, or modified.",
        file=sys.stderr,
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

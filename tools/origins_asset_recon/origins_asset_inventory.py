#!/usr/bin/env python3
"""Read-only inventory of a locally owned Assassin's Creed Origins installation."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import sys
from collections import Counter
from datetime import datetime, timezone
from pathlib import Path
from typing import Any, Iterable

ARCHIVE_EXTENSIONS = {".forge", ".data"}
AUDIO_CONTAINER_EXTENSIONS = {".pck", ".bnk"}
AUDIO_STREAM_EXTENSIONS = {".wem"}
TEXTURE_EXTENSIONS = {".dds", ".tga", ".png", ".tif", ".tiff"}
MODEL_EXTENSIONS = {".fbx", ".obj", ".dae", ".stl", ".gltf", ".glb"}
ANIMATION_HINT_EXTENSIONS = {".anim", ".skel", ".skeleton"}

SIGNATURES: tuple[tuple[bytes, str], ...] = (
    (b"\x28\xb5\x2f\xfd", "zstandard-frame"),
    (b"\x04\x22\x4d\x18", "lz4-frame"),
    (b"DDS ", "dds-texture"),
    (b"\x89PNG\r\n\x1a\n", "png-image"),
    (b"\xff\xd8\xff", "jpeg-image"),
    (b"OggS", "ogg-container"),
    (b"RIFF", "riff-container"),
    (b"fLaC", "flac-audio"),
    (b"ID3", "mp3-id3"),
    (b"PK\x03\x04", "zip-container"),
    (b"\x1f\x8b", "gzip-stream"),
    (b"BZh", "bzip2-stream"),
    (b"7z\xbc\xaf\x27\x1c", "7zip-container"),
    (b"Rar!\x1a\x07", "rar-container"),
    (b"\x1a\x45\xdf\xa3", "ebml-container"),
)


def classify_extension(extension: str) -> str:
    ext = extension.lower()
    if ext in ARCHIVE_EXTENSIONS:
        return "game-archive-candidate"
    if ext in AUDIO_CONTAINER_EXTENSIONS:
        return "audio-bank-container-candidate"
    if ext in AUDIO_STREAM_EXTENSIONS:
        return "audio-stream-candidate"
    if ext in TEXTURE_EXTENSIONS:
        return "texture-file"
    if ext in MODEL_EXTENSIONS:
        return "interchange-model"
    if ext in ANIMATION_HINT_EXTENSIONS:
        return "animation-or-skeleton-hint"
    if ext in {".exe", ".dll"}:
        return "windows-executable-or-library"
    return "other"


def detect_signature(header: bytes) -> str:
    for magic, label in SIGNATURES:
        if header.startswith(magic):
            return label
    return "unidentified"


def iter_files(root: Path) -> tuple[Iterable[Path], list[str]]:
    """Walk without following symlinks; return file iterator and traversal errors."""
    errors: list[str] = []

    def walk() -> Iterable[Path]:
        stack = [root]
        while stack:
            current = stack.pop()
            try:
                with os.scandir(current) as entries:
                    dirs: list[Path] = []
                    files: list[Path] = []
                    for entry in entries:
                        try:
                            if entry.is_symlink():
                                continue
                            if entry.is_dir(follow_symlinks=False):
                                dirs.append(Path(entry.path))
                            elif entry.is_file(follow_symlinks=False):
                                files.append(Path(entry.path))
                        except OSError as exc:
                            errors.append(f"{entry.path}: {exc}")
                    stack.extend(sorted(dirs, key=lambda p: p.name.lower(), reverse=True))
                    for file_path in sorted(files, key=lambda p: p.name.lower()):
                        yield file_path
            except OSError as exc:
                errors.append(f"{current}: {exc}")

    return walk(), errors


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def build_inventory(root: Path, include_hashes: bool = False) -> dict[str, Any]:
    root = root.expanduser().resolve(strict=True)
    if not root.is_dir():
        raise ValueError(f"Not a directory: {root}")

    files, errors = iter_files(root)
    records: list[dict[str, Any]] = []
    extension_counts: Counter[str] = Counter()
    category_counts: Counter[str] = Counter()
    signature_counts: Counter[str] = Counter()
    total_bytes = 0
    seen_names: set[str] = set()

    for path in files:
        try:
            stat = path.stat(follow_symlinks=False)
            with path.open("rb") as stream:
                header = stream.read(32)
            extension = path.suffix.lower() or "[no extension]"
            category = classify_extension(path.suffix)
            signature = detect_signature(header)

            record: dict[str, Any] = {
                "path": path.relative_to(root).as_posix(),
                "size_bytes": stat.st_size,
                "extension": extension,
                "category": category,
                "signature_hint": signature,
            }
            if include_hashes:
                record["sha256"] = sha256_file(path)

            records.append(record)
            total_bytes += stat.st_size
            extension_counts[extension] += 1
            category_counts[category] += 1
            signature_counts[signature] += 1
            seen_names.add(path.name.casefold())
        except OSError as exc:
            errors.append(f"{path}: {exc}")

    game_executables = [
        name for name in ("acorigins.exe", "acorigins_plus.exe")
        if name in seen_names
    ]

    return {
        "schema": "siwadroid.origins-inventory.v1",
        "generated_at_utc": datetime.now(timezone.utc).isoformat(),
        "scan_root_name": root.name,
        "scan_mode": "read-only metadata and 32-byte signature sampling",
        "sha256_enabled": include_hashes,
        "game_executable_markers_found": game_executables,
        "summary": {
            "file_count": len(records),
            "total_size_bytes": total_bytes,
            "extension_counts": dict(sorted(extension_counts.items())),
            "category_counts": dict(sorted(category_counts.items())),
            "signature_counts": dict(sorted(signature_counts.items())),
            "traversal_error_count": len(errors),
        },
        "files": records,
        "errors": errors,
        "limitations": [
            "Extensions and signature hints do not prove the internal format.",
            "FORGE and DATA archives are not parsed or extracted by this tool.",
            "The game version is not inferred from filenames.",
            "No DRM, encryption, compression, or archive payload is decoded.",
        ],
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Create a read-only inventory of a local Assassin's Creed Origins folder."
    )
    parser.add_argument("game_root", type=Path, help="Path to the locally owned game folder")
    parser.add_argument(
        "--output", "-o", type=Path, default=Path("siwadroid-origins-inventory.json"),
        help="JSON report destination (default: ./siwadroid-origins-inventory.json)",
    )
    parser.add_argument(
        "--sha256", action="store_true",
        help="Hash every file; can take a long time on multi-gigabyte installations.",
    )
    args = parser.parse_args(argv)

    try:
        report = build_inventory(args.game_root, include_hashes=args.sha256)
        output = args.output.expanduser()
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    except (OSError, ValueError) as exc:
        print(f"inventory failed: {exc}", file=sys.stderr)
        return 2

    summary = report["summary"]
    print(f"Inventory written: {output.resolve()}")
    print(f"Files: {summary['file_count']:,}")
    print(f"Total size: {summary['total_size_bytes']:,} bytes")
    print(f"Archive candidates: {sum(summary['extension_counts'].get(ext, 0) for ext in ARCHIVE_EXTENSIONS):,}")
    print(f"Game executable markers: {', '.join(report['game_executable_markers_found']) or 'not found'}")
    if report["errors"]:
        print(f"Traversal/read errors: {len(report['errors'])}; inspect the JSON report.", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

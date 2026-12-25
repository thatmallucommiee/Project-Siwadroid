#!/usr/bin/env python3
"""Export resources decoded by the supported Forge v28 + Origins v2/Oodle path.

This is a bounded host-side research exporter, not a universal Origins extractor.
It reads game archives without modifying them and exports only resources that
match the observed v2 wrapper and codec 0x08. Unsupported layouts are reported.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import subprocess
import sys
import zipfile
from collections import Counter
from pathlib import Path
from typing import Any

from forge_v28_index import ForgeFormatError, parse_forge_v28

MARKER = bytes.fromhex("33 aa fb 57 99 fa 04 10")
MAX_RESOURCE_BYTES = 512 * 1024 * 1024
MAX_STORED_CHUNK_BYTES = 16 * 1024 * 1024
MAX_DECODED_CHUNK_BYTES = 256 * 1024 * 1024
MAX_TOTAL_RESOURCE_BYTES = 512 * 1024 * 1024
MAX_CONTAINERS = 32
MAX_CHUNKS_PER_CONTAINER = 65_536


class UnsupportedResource(ValueError):
    """Resource is valid data but outside the explicitly supported decode scope."""


class OodleHost:
    """Persistent length-prefixed pipe to the pinned oozextract host helper."""

    def __init__(self, executable: Path) -> None:
        self.process = subprocess.Popen(
            [str(executable)], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=None, bufsize=0,
        )
        if self.process.stdin is None or self.process.stdout is None:
            raise RuntimeError("Could not open Oodle helper pipes")

    @staticmethod
    def _read_exact(stream, size: int) -> bytes:
        chunks = bytearray()
        while len(chunks) < size:
            part = stream.read(size - len(chunks))
            if not part:
                raise RuntimeError("Oodle helper ended before returning a complete response")
            chunks.extend(part)
        return bytes(chunks)

    def decode(self, stored: bytes, decoded_size: int) -> bytes:
        if not 2 <= len(stored) <= MAX_STORED_CHUNK_BYTES:
            raise ValueError("Oodle input is outside supported bounds")
        if not 1 <= decoded_size <= MAX_DECODED_CHUNK_BYTES:
            raise ValueError("Oodle output is outside supported bounds")
        assert self.process.stdin is not None and self.process.stdout is not None
        self.process.stdin.write(struct.pack("<II", len(stored), decoded_size))
        self.process.stdin.write(stored)
        self.process.stdin.flush()
        status = struct.unpack("<i", self._read_exact(self.process.stdout, 4))[0]
        if status != 0:
            raise RuntimeError(f"oozextract failed with status {status}")
        return self._read_exact(self.process.stdout, decoded_size)

    def close(self) -> None:
        if self.process.stdin is not None:
            self.process.stdin.close()
        code = self.process.wait()
        if code != 0:
            raise RuntimeError(f"Oodle helper exited with status {code}")


def decode_v2_resource(payload: bytes, oodle: OodleHost) -> tuple[bytes, dict[str, Any]]:
    """Decode the observed contiguous v2 wrapper chain; reject uncertain layouts."""
    if not payload.startswith(MARKER):
        raise UnsupportedResource("resource does not begin with the observed v2 marker")

    cursor = 0
    output = bytearray()
    containers = 0
    chunks_seen = 0
    oodle_chunks = 0
    raw_chunks = 0

    while cursor < len(payload):
        containers += 1
        if containers > MAX_CONTAINERS:
            raise UnsupportedResource("container count exceeds the supported limit")
        if payload[cursor:cursor + 8] != MARKER:
            raise UnsupportedResource("wrapper chain is not contiguous at the expected boundary")
        if len(payload) - cursor < 19:
            raise UnsupportedResource("truncated Origins v2 header")

        version = struct.unpack_from("<H", payload, cursor + 8)[0]
        codec = payload[cursor + 10]
        if version != 2:
            raise UnsupportedResource(f"unsupported wrapper version {version}")
        if codec != 8:
            raise UnsupportedResource(f"unsupported codec byte 0x{codec:02x}; only 0x08 is wired")

        chunk_count = struct.unpack_from("<I", payload, cursor + 15)[0]
        if chunk_count == 0 or chunk_count > MAX_CHUNKS_PER_CONTAINER:
            raise UnsupportedResource(f"invalid chunk count {chunk_count}")

        table_start = cursor + 19
        table_end = table_start + chunk_count * 8
        if table_end > len(payload):
            raise UnsupportedResource("chunk table exceeds resource bounds")

        sizes: list[tuple[int, int]] = []
        table_cursor = table_start
        declared_total = len(output)
        for _ in range(chunk_count):
            decoded_size, stored_size = struct.unpack_from("<II", payload, table_cursor)
            table_cursor += 8
            if decoded_size == 0 or stored_size == 0:
                raise UnsupportedResource("zero-sized chunks are outside the supported layout")
            if decoded_size > MAX_DECODED_CHUNK_BYTES:
                raise UnsupportedResource("decoded chunk exceeds 256 MiB safety limit")
            if stored_size > MAX_STORED_CHUNK_BYTES:
                raise UnsupportedResource("stored chunk exceeds 16 MiB safety limit")
            declared_total += decoded_size
            if declared_total > MAX_TOTAL_RESOURCE_BYTES:
                raise UnsupportedResource("decoded resource exceeds 512 MiB safety limit")
            sizes.append((decoded_size, stored_size))

        data_cursor = table_end
        for decoded_size, stored_size in sizes:
            if data_cursor > len(payload) or 4 > len(payload) - data_cursor:
                raise UnsupportedResource("truncated four-byte chunk prefix")
            data_cursor += 4  # Preserve but do not interpret the observed prefix/CRC field.
            if stored_size > len(payload) - data_cursor:
                raise UnsupportedResource("stored chunk exceeds resource bounds")
            stored = payload[data_cursor:data_cursor + stored_size]
            data_cursor += stored_size
            is_mermaid = len(stored) >= 2 and stored[0] == 0x8C and (stored[1] & 0x0F) == 0x0A
            if is_mermaid:
                decoded = oodle.decode(stored, decoded_size)
                oodle_chunks += 1
            elif stored_size == decoded_size:
                decoded = stored
                raw_chunks += 1
            else:
                raise UnsupportedResource(
                    "non-Mermaid chunk has unequal stored/decoded sizes; refusing to guess codec"
                )
            if len(decoded) != decoded_size:
                raise RuntimeError("decoded chunk size differs from the wrapper table")
            output.extend(decoded)
            chunks_seen += 1

        if data_cursor <= cursor:
            raise UnsupportedResource("parser made no forward progress")
        cursor = data_cursor

    if cursor != len(payload):
        raise UnsupportedResource("resource was not consumed exactly")
    return bytes(output), {
        "containers": containers,
        "chunks": chunks_seen,
        "oodle_chunks": oodle_chunks,
        "raw_chunks": raw_chunks,
    }


def safe_name(value: str, limit: int = 96) -> str:
    cleaned = re.sub(r"[^A-Za-z0-9._-]+", "_", value).strip("._")
    return (cleaned or "unnamed")[:limit]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game-root", type=Path, required=True)
    parser.add_argument("--oodle-helper", type=Path, required=True)
    parser.add_argument("--output-zip", type=Path, required=True)
    parser.add_argument("--summary", type=Path, required=True)
    parser.add_argument("--max-total-gib", type=float, default=4.0,
                        help="Stop safely after this many decoded GiB (default: 4)")
    parser.add_argument("--max-resources", type=int, default=100_000,
                        help="Maximum successfully exported resources (default: 100000)")
    args = parser.parse_args()

    root = args.game_root.expanduser().resolve(strict=True)
    helper = args.oodle_helper.expanduser().resolve(strict=True)
    output_path = args.output_zip.expanduser().resolve()
    summary_path = args.summary.expanduser().resolve()
    if not root.is_dir():
        raise SystemExit(f"Game root is not a directory: {root}")
    if not helper.is_file():
        raise SystemExit(f"Oodle helper executable not found: {helper}")
    if args.max_total_gib <= 0 or args.max_resources <= 0:
        raise SystemExit("Budgets must be positive")
    output_path.parent.mkdir(parents=True, exist_ok=True)
    summary_path.parent.mkdir(parents=True, exist_ok=True)

    archives = sorted((p for p in root.rglob("*") if p.is_file() and p.suffix.lower() == ".forge"), key=lambda p: str(p).casefold())
    if not archives:
        raise SystemExit(f"No .forge archives found under {root}")

    stats: Counter[str] = Counter()
    reasons: Counter[str] = Counter()
    exported_bytes = 0
    stopped_by_budget = False
    output_path.unlink(missing_ok=True)
    manifest_tmp = output_path.with_suffix(output_path.suffix + ".manifest.jsonl")

    oodle = OodleHost(helper)
    try:
        with manifest_tmp.open("w", encoding="utf-8") as manifest, zipfile.ZipFile(
            output_path, "w", allowZip64=True, compression=zipfile.ZIP_STORED
        ) as bundle:
            for archive in archives:
                stats["archives_seen"] += 1
                try:
                    index = parse_forge_v28(archive)
                except (OSError, ForgeFormatError, ValueError) as exc:
                    stats["archives_unsupported_or_failed"] += 1
                    reasons[f"index: {str(exc)[:180]}"] += 1
                    continue

                stats["archives_indexed"] += 1
                stats["indexed_entries"] += len(index["entries"])
                with archive.open("rb") as stream:
                    for entry in index["entries"]:
                        if stats["resources_exported"] >= args.max_resources:
                            stopped_by_budget = True
                            break
                        stored_size = int(entry["stored_size"])
                        if stored_size < len(MARKER) or stored_size > MAX_RESOURCE_BYTES:
                            continue
                        offset = int(entry["offset"])
                        stream.seek(offset)
                        raw = stream.read(stored_size)
                        if len(raw) != stored_size or not raw.startswith(MARKER):
                            continue

                        stats["v2_candidates"] += 1
                        try:
                            decoded, detail = decode_v2_resource(raw, oodle)
                        except UnsupportedResource as exc:
                            stats["unsupported_v2_candidates"] += 1
                            reasons[str(exc)[:180]] += 1
                            continue
                        except Exception as exc:
                            stats["decode_failures"] += 1
                            reasons[f"decode: {str(exc)[:180]}"] += 1
                            continue

                        if exported_bytes + len(decoded) > int(args.max_total_gib * (1024 ** 3)):
                            stopped_by_budget = True
                            break

                        archive_rel = archive.relative_to(root).as_posix()
                        archive_tag = safe_name(archive.stem, 40)
                        archive_key = hashlib.sha256(archive_rel.encode("utf-8")).hexdigest()[:10]
                        resource_tag = safe_name(str(entry.get("name") or "resource"), 96)
                        member = f"{archive_tag}_{archive_key}/{int(entry['index']):08d}_{resource_tag}.bin"
                        bundle.writestr(member, decoded)
                        digest = hashlib.sha256(decoded).hexdigest()
                        record = {
                            "archive": archive.name,
                            "entry_index": entry["index"],
                            "resource_name": entry.get("name"),
                            "resource_id": entry.get("resource_id"),
                            "stored_size": stored_size,
                            "decoded_size": len(decoded),
                            "sha256": digest,
                            **detail,
                            "bundle_member": member,
                        }
                        manifest.write(json.dumps(record, ensure_ascii=False) + "\n")
                        exported_bytes += len(decoded)
                        stats["resources_exported"] += 1
                        stats["decoded_bytes"] += len(decoded)
                        stats["oodle_chunks_decoded"] += detail["oodle_chunks"]
                        stats["raw_chunks_copied"] += detail["raw_chunks"]

                if stopped_by_budget:
                    break

            manifest.flush()
            bundle.write(manifest_tmp, arcname="manifest.jsonl")
    finally:
        oodle.close()
        manifest_tmp.unlink(missing_ok=True)

    summary = {
        "schema": "siwadroid.origins-decoded-assets-report.v1",
        "game_root_name": root.name,
        "archive_count_found": len(archives),
        "budgets": {
            "max_total_decoded_gib": args.max_total_gib,
            "max_resources": args.max_resources,
        },
        "summary": dict(stats),
        "decoded_bytes": exported_bytes,
        "decoded_gib": round(exported_bytes / (1024 ** 3), 3),
        "stopped_by_budget": stopped_by_budget,
        "output_zip": str(output_path),
        "limitations": [
            "Only Forge v28 archives matching the repository's observed single-chunk index layout are indexed.",
            "Only resources beginning with the observed contiguous Origins v2 wrapper are considered.",
            "Only wrapper codec byte 0x08 is decoded; Mermaid/Oodle blocks use the pinned oozextract revision.",
            "Non-Mermaid chunks are copied only when stored and decoded sizes match.",
            "Other Forge versions, multi-chunk indexes, wrapper versions, codecs and resource formats remain unsupported.",
            "Decoded bytes are not yet identified as mesh, texture, skeleton, animation, audio or world data.",
            "This export is not a playable game and does not modify the original installation.",
        ],
        "top_skip_reasons": reasons.most_common(30),
    }
    summary_path.write_text(json.dumps(summary, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps(summary, indent=2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

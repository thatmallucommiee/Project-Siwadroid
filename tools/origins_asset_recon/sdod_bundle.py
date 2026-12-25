#!/usr/bin/env python3
"""Validate and extract an SDOD bundle emitted by the Android Origins decoder."""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import sys
from dataclasses import asdict, dataclass
from pathlib import Path

MAGIC = b"SDOD"
VERSION = 1
HEADER = struct.Struct("<4sIII")
RECORD = struct.Struct("<HHIIIIIQ")
MAX_CHUNKS = 256
MAX_NAME_BYTES = 255
MAX_CHUNK_BYTES = 64 * 1024 * 1024
MAX_BUNDLE_BYTES = 256 * 1024 * 1024


class BundleError(ValueError):
    """The SDOD stream is malformed or exceeds its declared bounds."""


@dataclass(frozen=True)
class DecodedChunk:
    resource_name: str
    wrapper_index: int
    chunk_index: int
    codec_type: int
    stored_size: int
    decoded_size: int
    fnv1a64: str
    data: bytes


def _fnv1a64(data: bytes) -> int:
    value = 14695981039346656037
    for byte in data:
        value ^= byte
        value = (value * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return value


def parse_bundle_bytes(data: bytes) -> list[DecodedChunk]:
    if len(data) > MAX_BUNDLE_BYTES:
        raise BundleError("bundle exceeds 256 MiB safety limit")
    if len(data) < HEADER.size:
        raise BundleError("bundle header is truncated")
    magic, version, count, reserved = HEADER.unpack_from(data, 0)
    if magic != MAGIC:
        raise BundleError("invalid SDOD signature")
    if version != VERSION:
        raise BundleError(f"unsupported SDOD version {version}")
    if reserved != 0:
        raise BundleError("nonzero reserved header field")
    if count == 0 or count > MAX_CHUNKS:
        raise BundleError("chunk count is outside supported bounds")

    cursor = HEADER.size
    result: list[DecodedChunk] = []
    for index in range(count):
        if len(data) - cursor < RECORD.size:
            raise BundleError(f"record {index} header is truncated")
        (name_size, record_reserved, wrapper, chunk, codec, stored_size,
         decoded_size, checksum) = RECORD.unpack_from(data, cursor)
        cursor += RECORD.size

        if record_reserved != 0:
            raise BundleError(f"record {index} has a nonzero reserved field")
        if name_size == 0 or name_size > MAX_NAME_BYTES:
            raise BundleError(f"record {index} resource-name length is invalid")
        if stored_size == 0:
            raise BundleError(f"record {index} has a zero stored size")
        if decoded_size == 0 or decoded_size > MAX_CHUNK_BYTES:
            raise BundleError(f"record {index} decoded size is outside bounds")
        if name_size > len(data) - cursor:
            raise BundleError(f"record {index} resource name is truncated")
        try:
            name = data[cursor:cursor + name_size].decode("utf-8")
        except UnicodeDecodeError as exc:
            raise BundleError(f"record {index} resource name is not UTF-8") from exc
        cursor += name_size

        if decoded_size > len(data) - cursor:
            raise BundleError(f"record {index} decoded payload is truncated")
        payload = data[cursor:cursor + decoded_size]
        cursor += decoded_size
        actual_checksum = _fnv1a64(payload)
        if actual_checksum != checksum:
            raise BundleError(f"record {index} FNV-1a checksum mismatch")

        result.append(DecodedChunk(
            resource_name=name,
            wrapper_index=wrapper,
            chunk_index=chunk,
            codec_type=codec,
            stored_size=stored_size,
            decoded_size=decoded_size,
            fnv1a64=f"{checksum:016x}",
            data=payload,
        ))

    if cursor != len(data):
        raise BundleError(f"{len(data) - cursor} trailing bytes remain after the last record")
    return result


def safe_component(value: str) -> str:
    component = re.sub(r"[^A-Za-z0-9._-]+", "_", value).strip("._")
    return component[:96] or "resource"


def extract_bundle(bundle_path: Path, output_dir: Path) -> list[dict[str, object]]:
    chunks = parse_bundle_bytes(bundle_path.read_bytes())
    output_dir.mkdir(parents=True, exist_ok=False)
    manifest: list[dict[str, object]] = []
    for index, chunk in enumerate(chunks):
        filename = (
            f"{index:03d}_{safe_component(chunk.resource_name)}"
            f"_w{chunk.wrapper_index:02d}_c{chunk.chunk_index:03d}.bin"
        )
        target = output_dir / filename
        target.write_bytes(chunk.data)
        manifest.append({
            "file": filename,
            "resource_name": chunk.resource_name,
            "wrapper_index": chunk.wrapper_index,
            "chunk_index": chunk.chunk_index,
            "codec_type": chunk.codec_type,
            "stored_size": chunk.stored_size,
            "decoded_size": chunk.decoded_size,
            "fnv1a64": chunk.fnv1a64,
            "sha256": hashlib.sha256(chunk.data).hexdigest(),
        })
    (output_dir / "manifest.json").write_text(
        json.dumps({
            "schema": "siwadroid.sdod-extracted-chunks.v1",
            "source_bundle": bundle_path.name,
            "chunks": manifest,
            "warning": (
                "These are decompressed resource chunks, not verified mesh geometry. "
                "Do not interpret their bytes as vertices or indices until their Havok layout is parsed."
            ),
        }, indent=2) + "\n",
        encoding="utf-8",
    )
    return manifest


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bundle", type=Path, help="Android-exported .sdod file")
    parser.add_argument("output_dir", type=Path, help="new directory for extracted chunk files")
    args = parser.parse_args(argv)
    try:
        records = extract_bundle(args.bundle, args.output_dir)
    except (OSError, BundleError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2
    print(f"Extracted and verified {len(records)} decoded chunks to {args.output_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

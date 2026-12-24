#!/usr/bin/env python3
"""Read-only parser for the observed single-chunk Assassin's Creed Origins Forge v28 index.

This parser reads index metadata only. It does not decompress, decrypt, or extract
resource payloads. Unknown metadata fields are preserved as raw integers/bytes.
"""

from __future__ import annotations

import argparse
import json
import struct
import sys
from pathlib import Path
from typing import Any

U32 = struct.Struct("<I")
U64 = struct.Struct("<Q")
OFFSET_RECORD = struct.Struct("<QQI")
METADATA_PREFIX = struct.Struct("<IQ")


class ForgeFormatError(ValueError):
    """Raised when a Forge file does not match the supported layout."""


def read_exact_at(stream, offset: int, length: int, file_size: int) -> bytes:
    if offset < 0 or length < 0 or offset > file_size or length > file_size - offset:
        raise ForgeFormatError(
            f"out-of-bounds read: offset={offset}, length={length}, file_size={file_size}"
        )
    stream.seek(offset)
    data = stream.read(length)
    if len(data) != length:
        raise ForgeFormatError(f"short read at offset {offset}: wanted {length}, got {len(data)}")
    return data


def u32(data: bytes, offset: int) -> int:
    return U32.unpack_from(data, offset)[0]


def parse_forge_v28(path: Path) -> dict[str, Any]:
    path = path.expanduser().resolve(strict=True)
    if not path.is_file():
        raise ForgeFormatError(f"not a file: {path}")

    file_size = path.stat().st_size
    with path.open("rb") as stream:
        header = read_exact_at(stream, 0, 64, file_size)
        if header[:8] != b"scimitar\x00":
            raise ForgeFormatError("missing Scimitar signature")

        version = u32(header, 9)
        if version != 28:
            raise ForgeFormatError(f"unsupported Forge version {version}; expected 28")

        # Observed Origins v28 index header, at absolute offset 0x41A.
        index_header_offset = 0x41A
        h = read_exact_at(stream, index_header_offset, 28, file_size)
        total_files = u32(h, 0)
        chunk_files_max = u32(h, 28 - 0) if False else None

        # The chunk descriptor is reached through the observed pointer at 0x43E.
        chunk_descriptor_offset = u32(read_exact_at(stream, 0x43E, 4, file_size), 0)
        chunk = read_exact_at(stream, chunk_descriptor_offset, 32, file_size)
        chunk_files = u32(chunk, 0)
        chunk_start = U64.unpack_from(chunk, 8)[0]
        chunk_next = U64.unpack_from(chunk, 16)[0]
        metadata_offset = U32.unpack_from(chunk, 28)[0]
        # The data boundary is a 32-bit value at descriptor offset + 32 in this
        # observed layout, so read it separately rather than overrun the descriptor.
        data_boundary = u32(read_exact_at(stream, chunk_descriptor_offset + 32, 4, file_size), 0)

        # For the verified single-chunk Origins sample, the offset table begins
        # at chunk_start and the metadata table begins at metadata_offset.
        if chunk_files != total_files:
            raise ForgeFormatError(
                f"unsupported chunk layout: header reports {total_files}, chunk reports {chunk_files}"
            )
        if chunk_next != 0xFFFFFFFFFFFFFFFF:
            raise ForgeFormatError("multi-chunk or unexpected chunk chain is not supported")
        if metadata_offset <= chunk_start:
            raise ForgeFormatError("invalid metadata table offset")
        if data_boundary <= metadata_offset:
            raise ForgeFormatError("invalid data boundary")

        offset_table_bytes = chunk_files * OFFSET_RECORD.size
        if offset_table_bytes > metadata_offset - chunk_start:
            raise ForgeFormatError("offset table overlaps metadata table")

        entries: list[dict[str, Any]] = []
        for index in range(chunk_files):
            raw_index = read_exact_at(
                stream, chunk_start + index * OFFSET_RECORD.size, OFFSET_RECORD.size, file_size
            )
            resource_offset, resource_id, stored_size = OFFSET_RECORD.unpack(raw_index)

            raw_meta = read_exact_at(
                stream, metadata_offset + index * 192, 192, file_size
            )
            metadata_size, umac = METADATA_PREFIX.unpack_from(raw_meta, 0)
            type_field = u32(raw_meta, 40)
            raw_name = raw_meta[44:171].split(b"\x00", 1)[0]
            name = raw_name.decode("utf-8", errors="replace")

            if stored_size != metadata_size:
                raise ForgeFormatError(
                    f"entry {index}: index size {stored_size} != metadata size {metadata_size}"
                )
            if resource_offset > file_size or stored_size > file_size - resource_offset:
                raise ForgeFormatError(f"entry {index}: resource payload is out of file bounds")

            entries.append({
                "index": index,
                "resource_id": resource_id,
                "offset": resource_offset,
                "stored_size": stored_size,
                "umac": f"0x{umac:016x}",
                "metadata_field_40": type_field,
                "name": name,
            })

        return {
            "schema": "siwadroid.origins-forge-index.v1",
            "source_file": path.name,
            "file_size": file_size,
            "signature": "scimitar",
            "version": version,
            "index": {
                "total_files": total_files,
                "chunk_count_supported": 1,
                "chunk_descriptor_offset": chunk_descriptor_offset,
                "offset_table_offset": chunk_start,
                "metadata_table_offset": metadata_offset,
                "data_boundary": data_boundary,
                "record_size": OFFSET_RECORD.size,
                "metadata_record_size": 192,
            },
            "entries": entries,
            "limitations": [
                "Only the observed single-chunk Origins Forge v28 layout is supported.",
                "Unknown metadata fields are not assigned semantic meanings.",
                "Resource payloads are not decoded, decompressed, decrypted, or extracted.",
                "Names are decoded as UTF-8 with replacement for invalid sequences.",
            ],
        }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("forge_file", type=Path)
    parser.add_argument("-o", "--output", type=Path, default=Path("forge-index.json"))
    args = parser.parse_args(argv)
    try:
        report = parse_forge_v28(args.forge_file)
        args.output.expanduser().write_text(
            json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8"
        )
    except (OSError, ForgeFormatError) as exc:
        print(f"Forge index parse failed: {exc}", file=sys.stderr)
        return 2

    print(f"Parsed entries: {len(report['entries'])}")
    print(f"Output: {args.output.expanduser().resolve()}")
    print("Read-only: resource payloads were not modified or extracted.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

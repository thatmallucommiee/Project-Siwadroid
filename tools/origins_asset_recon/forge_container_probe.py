#!/usr/bin/env python3
"""Read-only probe for observed Scimitar-family v2 resource payload markers.

This tool consumes a self-contained siwadroid.origins-lod-full-payload-probe.v1
JSON report. It detects exact marker byte sequences and reports bounded offsets,
lengths and raw version bytes. It does not infer a codec, decompress, decrypt,
extract or decode geometry.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
import struct
from pathlib import Path
from typing import Any

EXPECTED_SCHEMA = "siwadroid.origins-lod-full-payload-probe.v1"
MAX_REPORT_BYTES = 64 * 1024 * 1024
MAX_RESOURCE_BYTES = 16 * 1024 * 1024
MAX_TOTAL_RESOURCE_BYTES = 64 * 1024 * 1024
MAX_RESOURCES = 10_000

# Exact eight-byte marker observed in the supplied Egypt LOD payloads, plus
# its byte-reversed representation for diagnostic completeness.
MARKER = bytes.fromhex("33 aa fb 57 99 fa 04 10")
REVERSED_MARKER = MARKER[::-1]
MAX_CHUNKS_PER_CONTAINER = 65_536
MAX_DECODED_BLOCK_BYTES = 256 * 1024 * 1024
MAX_TOTAL_DECODED_BLOCK_BYTES = 1024 * 1024 * 1024

# Reference mapping from public QuickBMS assassin_creed_raw.bms v0.1.4.
# These are hints only; this project does not bundle or invoke any codec.
CODEC_HINTS = {0: "lzo1x", 1: "lzo1x", 2: "lzo2a", 3: "zstd", 4: "oodle", 5: "lzo1c", 7: "oodle", 8: "oodle"}


class ContainerProbeError(ValueError):
    """Raised when a probe report is malformed or exceeds safety limits."""


def _nonnegative_int(value: Any, field: str) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or value < 0:
        raise ContainerProbeError(f"{field} must be a non-negative integer")
    return value


def _find_markers(payload: bytes) -> list[dict[str, Any]]:
    hits: list[dict[str, Any]] = []
    cursor = 0
    while cursor <= len(payload) - len(MARKER):
        forward = payload.find(MARKER, cursor)
        reverse = payload.find(REVERSED_MARKER, cursor)
        candidates = [(forward, "observed-byte-order"), (reverse, "byte-reversed")]
        candidates = [(offset, label) for offset, label in candidates if offset >= 0]
        if not candidates:
            break
        offset, byte_order = min(candidates, key=lambda item: item[0])
        raw_version = payload[offset + 8:offset + 10] if byte_order == "observed-byte-order" else b""
        version_le = int.from_bytes(raw_version, "little") if len(raw_version) == 2 else None
        if version_le == 2:
            classification = "version-2-observed-no-decoder"
        elif version_le == 1:
            classification = "version-1-reference-scope-only"
        elif version_le is None:
            classification = "version-not-interpreted-for-reversed-marker"
        else:
            classification = "unclassified-version"
        hits.append({
            "offset": offset,
            "marker_byte_order": byte_order,
            "version_raw_hex": raw_version.hex(),
            "version_little_endian_diagnostic": version_le,
            "classification": classification,
        })
        cursor = offset + 1
    for index, hit in enumerate(hits):
        next_offset = hits[index + 1]["offset"] if index + 1 < len(hits) else len(payload)
        # This is only the observed span to the next matching marker, not a
        # claim that the bytes form a TOC, compressed block or codec stream.
        hit["observed_span_end"] = next_offset
        hit["observed_span_length"] = next_offset - hit["offset"]
    return hits



def _parse_v2_container_chain(payload: bytes) -> dict[str, Any]:
    """Validate observed v2 chunk framing without decoding stored blocks."""
    sections: list[dict[str, Any]] = []
    cursor = 0
    decoded_total = 0
    while cursor < len(payload):
        if payload[cursor:cursor + len(MARKER)] != MARKER:
            return {
                "complete": False, "sections": sections,
                "unparsed_tail_offset": cursor,
                "unparsed_tail_bytes": len(payload) - cursor,
                "reason": "next byte range does not begin with the observed marker",
                "decoded_size_total": decoded_total,
            }
        if len(payload) - cursor < 19:
            raise ContainerProbeError(f"truncated v2 header at payload offset {cursor}")
        version = struct.unpack_from("<H", payload, cursor + 8)[0]
        codec_type = payload[cursor + 10]
        min_size, max_size = struct.unpack_from("<HH", payload, cursor + 11)
        if version != 2:
            return {
                "complete": False, "sections": sections,
                "unparsed_tail_offset": cursor,
                "unparsed_tail_bytes": len(payload) - cursor,
                "reason": f"version {version} is outside this v2 parser's scope",
                "decoded_size_total": decoded_total,
            }
        chunk_count = struct.unpack_from("<I", payload, cursor + 15)[0]
        if chunk_count == 0 or chunk_count > MAX_CHUNKS_PER_CONTAINER:
            raise ContainerProbeError(
                f"invalid v2 chunk count {chunk_count} at payload offset {cursor}"
            )
        table_start = cursor + 19
        table_end = table_start + chunk_count * 8
        if table_end > len(payload):
            raise ContainerProbeError(f"v2 chunk table at {cursor} exceeds payload bounds")
        sizes = []
        table_cursor = table_start
        for _ in range(chunk_count):
            decoded_size, stored_size = struct.unpack_from("<II", payload, table_cursor)
            table_cursor += 8
            if decoded_size > MAX_DECODED_BLOCK_BYTES or stored_size > MAX_RESOURCE_BYTES:
                raise ContainerProbeError(
                    f"v2 chunk size exceeds safety bound at payload offset {table_cursor - 8}"
                )
            decoded_total += decoded_size
            if decoded_total > MAX_TOTAL_DECODED_BLOCK_BYTES:
                raise ContainerProbeError("sum of declared decoded block sizes exceeds safety bound")
            sizes.append((decoded_size, stored_size))
        data_cursor = table_end
        chunks = []
        for chunk_index, (decoded_size, stored_size) in enumerate(sizes):
            if data_cursor > len(payload) or 4 > len(payload) - data_cursor:
                raise ContainerProbeError(
                    f"missing 4-byte chunk prefix for chunk {chunk_index} at {data_cursor}"
                )
            crc_raw = payload[data_cursor:data_cursor + 4]
            data_cursor += 4
            if stored_size > len(payload) - data_cursor:
                raise ContainerProbeError(
                    f"stored chunk {chunk_index} exceeds payload bounds at {data_cursor}"
                )
            data_offset = data_cursor
            data_cursor += stored_size
            chunks.append({
                "chunk_index": chunk_index,
                "decoded_size": decoded_size,
                "stored_size": stored_size,
                "stored_equals_decoded_size": stored_size == decoded_size,
                "crc_field_raw_hex": crc_raw.hex(),
                "data_offset": data_offset,
                "data_end_offset": data_cursor,
            })
        codec_hint = CODEC_HINTS.get(codec_type)
        sections.append({
            "header_offset": cursor,
            "version": version,
            "codec_type_byte": codec_type,
            "codec_name_hint": codec_hint,
            "codec_hint_basis": (
                "public QuickBMS assassin_creed_raw.bms v0.1.4 mapping; not independently decoded"
                if codec_hint else "no mapping in the inspected public reference"
            ),
            "min_size_field": min_size,
            "max_size_field": max_size,
            "chunk_count_u32_candidate": chunk_count,
            "chunk_size_fields": "uint32 decoded_size + uint32 stored_size",
            "table_offset": table_start,
            "table_end_offset": table_end,
            "chunks": chunks,
            "section_end_offset": data_cursor,
        })
        if data_cursor <= cursor:
            raise ContainerProbeError(f"v2 container at {cursor} made no forward progress")
        cursor = data_cursor
    return {
        "complete": cursor == len(payload),
        "sections": sections,
        "unparsed_tail_offset": None,
        "unparsed_tail_bytes": 0,
        "reason": None,
        "decoded_size_total": decoded_total,
    }


def probe_report(report: dict[str, Any]) -> dict[str, Any]:
    if not isinstance(report, dict) or report.get("schema") != EXPECTED_SCHEMA:
        raise ContainerProbeError(f"report schema must be {EXPECTED_SCHEMA}")
    resources = report.get("resources")
    if not isinstance(resources, list) or not resources:
        raise ContainerProbeError("resources must be a non-empty list")
    if len(resources) > MAX_RESOURCES:
        raise ContainerProbeError(f"resources exceeds limit of {MAX_RESOURCES}")

    output_resources: list[dict[str, Any]] = []
    total_decoded = 0
    for index, item in enumerate(resources):
        if not isinstance(item, dict):
            raise ContainerProbeError(f"resources[{index}] must be an object")
        name = item.get("name")
        if not isinstance(name, str) or not name.strip():
            raise ContainerProbeError(f"resources[{index}].name must be a non-empty string")
        entry_index = _nonnegative_int(item.get("entry_index"), f"resources[{index}].entry_index")
        resource_id = _nonnegative_int(item.get("resource_id"), f"resources[{index}].resource_id")
        stored_size = _nonnegative_int(item.get("stored_size"), f"resources[{index}].stored_size")
        bytes_read = _nonnegative_int(item.get("bytes_read"), f"resources[{index}].bytes_read")
        payload_hex = item.get("full_payload_hex")
        if not isinstance(payload_hex, str) or len(payload_hex) % 2 or not re.fullmatch(r"[0-9a-fA-F]*", payload_hex):
            raise ContainerProbeError(f"resources[{index}].full_payload_hex must be even-length hexadecimal")
        decoded_length = len(payload_hex) // 2
        if decoded_length > MAX_RESOURCE_BYTES:
            raise ContainerProbeError(f"resources[{index}] exceeds per-resource byte limit")
        total_decoded += decoded_length
        if total_decoded > MAX_TOTAL_RESOURCE_BYTES:
            raise ContainerProbeError("decoded resource data exceeds total byte limit")
        if bytes_read != decoded_length:
            raise ContainerProbeError(
                f"resources[{index}].bytes_read ({bytes_read}) does not match decoded payload ({decoded_length})"
            )
        if stored_size != decoded_length:
            raise ContainerProbeError(
                f"resources[{index}].stored_size ({stored_size}) does not match decoded payload ({decoded_length})"
            )
        try:
            payload = bytes.fromhex(payload_hex)
        except ValueError as exc:
            raise ContainerProbeError(f"resources[{index}] contains invalid hexadecimal") from exc

        markers = _find_markers(payload)
        reported_offsets = item.get("custom_prefix_offsets")
        if reported_offsets is None:
            offsets_match = None
        elif not isinstance(reported_offsets, list):
            raise ContainerProbeError(f"resources[{index}].custom_prefix_offsets must be a list")
        else:
            validated_offsets = [
                _nonnegative_int(value, f"resources[{index}].custom_prefix_offsets[]")
                for value in reported_offsets
            ]
            offsets_match = validated_offsets == [hit["offset"] for hit in markers]

        output_resources.append({
            "name": name,
            "entry_index": entry_index,
            "resource_id": resource_id,
            "stored_size": stored_size,
            "payload_sha256": hashlib.sha256(payload).hexdigest(),
            "marker_count": len(markers),
            "reported_marker_offsets_match_detected": offsets_match,
            "markers": markers,
            "container_chain": _parse_v2_container_chain(payload),
        })

    return {
        "schema": "siwadroid.origins-container-v2-probe.v2",
        "source_file": report.get("source_file") if isinstance(report.get("source_file"), str) else None,
        "input_schema": EXPECTED_SCHEMA,
        "resource_count": len(output_resources),
        "stored_payload_bytes_scanned": total_decoded,
        "resources": output_resources,
        "limitations": [
            "Marker hits are byte-pattern observations and may occur inside opaque data.",
            "Codec names are reference hints from public QuickBMS assassin_creed_raw.bms v0.1.4, not proof of a successful decode.",
            "Chunk-count and size-table interpretation is accepted only when all table and data ranges validate against the complete payload.",
            "The four-byte per-chunk field is recorded raw; its checksum algorithm and validity are not tested.",
            "The min_size and max_size fields are preserved numerically; their semantics are not assigned.",
            "Observed spans end at the next marker or payload end; they are not identified substreams.",
            "The little-endian version value is reported as a diagnostic for the observed byte order only.",
            "No codec selector, compression method, TOC layout, geometry layout or material layout is inferred.",
            "No decompression, decryption, extraction, geometry decoding or input modification was performed.",
        ],
    }


def load_and_probe(path: Path) -> dict[str, Any]:
    path = path.expanduser().resolve(strict=True)
    if not path.is_file():
        raise ContainerProbeError(f"not a regular file: {path}")
    size = path.stat().st_size
    if size > MAX_REPORT_BYTES:
        raise ContainerProbeError(f"report exceeds {MAX_REPORT_BYTES}-byte input limit")
    try:
        report = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as exc:
        raise ContainerProbeError(f"cannot read JSON report: {exc}") from exc
    return probe_report(report)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe_json", type=Path, help="full-payload probe JSON report")
    parser.add_argument("-o", "--output", type=Path, help="optional diagnostics JSON output path")
    args = parser.parse_args(argv)
    try:
        result = load_and_probe(args.probe_json)
        rendered = json.dumps(result, indent=2, ensure_ascii=False) + "\n"
        if args.output:
            args.output.expanduser().write_text(rendered, encoding="utf-8")
        else:
            print(rendered, end="")
    except (OSError, ContainerProbeError) as exc:
        print(f"Container probe failed: {exc}", file=sys.stderr)
        return 2
    print(
        "Read-only marker report: no decompression, extraction or geometry decoding performed.",
        file=sys.stderr,
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Convert SPIR-V binaries into a deterministic C++ header."""
from __future__ import annotations
import argparse
from pathlib import Path

def emit(symbol: str, source: Path) -> str:
    data = source.read_bytes()
    if len(data) < 20 or len(data) % 4:
        raise SystemExit(f"{source}: invalid SPIR-V byte length {len(data)}")
    words = [int.from_bytes(data[i:i + 4], "little") for i in range(0, len(data), 4)]
    if words[0] != 0x07230203:
        raise SystemExit(f"{source}: invalid SPIR-V magic")
    body = ",\n    ".join(
        ", ".join(f"0x{word:08x}U" for word in words[i:i + 8])
        for i in range(0, len(words), 8)
    )
    return f"inline constexpr std::uint32_t {symbol}[] = {{\n    {body}\n}};\n"

def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--vertex", type=Path, required=True)
    parser.add_argument("--fragment", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    content = (
        "#pragma once\n#include <cstdint>\nnamespace siwadroid::shaders {\n"
        + emit("kTriangleVertex", args.vertex)
        + emit("kTriangleFragment", args.fragment)
        + "} // namespace siwadroid::shaders\n"
    )
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(content, encoding="utf-8", newline="\n")

if __name__ == "__main__":
    main()

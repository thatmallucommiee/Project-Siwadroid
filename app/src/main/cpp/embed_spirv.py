#!/usr/bin/env python3
"""Embed two validated SPIR-V binaries as a small C++ header."""
import argparse
import pathlib
import struct
import sys

def read_words(path: pathlib.Path):
    data = path.read_bytes()
    if len(data) < 20 or len(data) % 4:
        raise ValueError(f"{path}: invalid SPIR-V byte length {len(data)}")
    words = struct.unpack("<" + "I" * (len(data) // 4), data)
    if words[0] != 0x07230203:
        raise ValueError(f"{path}: invalid SPIR-V magic word")
    return words

def emit_array(name, words):
    rows = []
    for start in range(0, len(words), 8):
        rows.append("    " + ", ".join(f"0x{w:08x}u" for w in words[start:start + 8]))
    return f"static const uint32_t {name}[] = {{\n" + ",\n".join(rows) + "\n};\n"

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--vertex", required=True, type=pathlib.Path)
    parser.add_argument("--fragment", required=True, type=pathlib.Path)
    parser.add_argument("--output", required=True, type=pathlib.Path)
    args = parser.parse_args()
    vertex = read_words(args.vertex)
    fragment = read_words(args.fragment)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    output = ("#pragma once\n#include <cstddef>\n#include <cstdint>\n\n"
              + emit_array("kSiwaVertexShader", vertex) + "\n"
              + emit_array("kSiwaFragmentShader", fragment)
              + "\nstatic constexpr size_t kSiwaVertexShaderBytes = sizeof(kSiwaVertexShader);\n"
              + "static constexpr size_t kSiwaFragmentShaderBytes = sizeof(kSiwaFragmentShader);\n")
    args.output.write_text(output, encoding="utf-8")
    print(f"Embedded {len(vertex) * 4} vertex-shader bytes and {len(fragment) * 4} fragment-shader bytes")

if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print(f"shader embedding failed: {exc}", file=sys.stderr)
        sys.exit(1)

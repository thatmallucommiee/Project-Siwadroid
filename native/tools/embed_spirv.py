#!/usr/bin/env python3
import pathlib
import sys

out = pathlib.Path(sys.argv[1])
symbols = [("kTriangleVertexShader", pathlib.Path(sys.argv[2])),
           ("kTriangleFragmentShader", pathlib.Path(sys.argv[3]))]
lines = ["#pragma once", "#include <cstdint>", "#include <array>", "namespace siwadroid::shaders {"]
for name, path in symbols:
    data = path.read_bytes()
    if len(data) % 4:
        raise SystemExit(f"{path}: SPIR-V size is not divisible by four")
    words = [int.from_bytes(data[i:i+4], "little") for i in range(0, len(data), 4)]
    lines.append(f"inline constexpr std::array<std::uint32_t, {len(words)}> {name}{{{{")
    for start in range(0, len(words), 8):
        lines.append("    " + ", ".join(f"0x{x:08x}U" for x in words[start:start+8]) + ",")
    lines.append("}};")
lines.append("}")
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text("\n".join(lines) + "\n", encoding="utf-8")

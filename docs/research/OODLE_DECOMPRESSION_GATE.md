# Origins Forge v28 compression research

**Status: section framing parser implemented; Oodle decompression not implemented.**

## Current evidence

The public 010 Editor template by Dodylectable, `FORGE.bt`, explicitly describes Origins (Forge v28) and later Anvil archives. It documents an inner compression section as:

| Relative offset | Field |
|---:|---|
| +0x00 | 8-byte magic: `33 AA FB 57 99 FA 04 10` |
| +0x08 | `u16` compressed version |
| +0x0A | `u8` compression selector; `0x08` is labelled Oodle Kraken |
| +0x0B | `u32` read-buffer size with high-bit chunked flag |
| +0x0F | `u32` chunk count |
| +0x13 | `chunkCount` pairs of `u32 decodedSize, u32 compressedSize` |
| after table | Each compressed payload followed by a 4-byte trailer |

The template describes Origins v28+ as Oodle/Kraken, a common chunk read buffer of `0x40000`, and the trailer as opaque for Oodle. It also describes multiple compression sections concatenated within a raw block.

Reference: [Dodylectable/Research — FORGE.bt](https://github.com/Dodylectable/Research/blob/master/010%20Editor/Ubisoft%20Anvil(Next)%20Engine%20(PC)/FORGE.bt).

This is a third-party reverse-engineering reference. It is not yet independently validated against the user's exact Origins archive and must not be treated as a complete resource/mesh specification.

## Correction to earlier investigation

The earlier note identifying a payload prefix `8C 0A` as an Oodle codec selector was incorrect and is withdrawn. The codec selector is documented at section-header offset `+0x0A`; the observed `8C 0A` bytes were sampled inside a payload and do not identify its codec.

The legacy resource-block inspector now reports that prefix as an unknown compressed payload. It does not infer a codec from two bytes.

## SiwaDroid implementation

`native/assets/forge/forge_compression_stream.*` adds a separate bounded framing parser. It validates:

- section magic and supported compressed-version range;
- chunked flag, read-buffer size and Kraken selector;
- bounded chunk count and table size;
- nonzero decoded/compressed chunk sizes;
- decoded chunk size not exceeding the declared read buffer;
- compressed payload and four-byte trailer bounds;
- concatenated section boundaries and total byte arithmetic.

The parser preserves chunk offsets and opaque trailer values. It does **not** decompress Oodle, validate the trailer's semantics, parse the inner fastfile container, or decode meshes/textures.

Synthetic regression tests cover multiple sections, chunk tables, totals, unsupported codecs, hostile chunk counts and truncation. These tests validate the parser's arithmetic and rejection behavior, not the correctness of the third-party format interpretation on the user's game files.

## Decoder decision

The public `powzix/ooz` project contains an Oodle-family decoder but is GPL-3.0 and warns that it is not fuzz-safe. SiwaDroid currently has no declared project licence. Do not copy or link that implementation until the project owner explicitly chooses a compatible licence and a security strategy for untrusted/malformed asset input.

The reviewed `ymelois/oodle-rs` package metadata says MIT OR Apache-2.0, but its build process depends on separately fetched Oodle SDK source/binaries. The package's own licence does not establish redistribution rights for those dependencies.

Blacksmith's public repository describes Origins asset extraction, but does not publish source for version 1.7 and later and lists separate Oodle dependencies. It is a capability reference, not a decoder source we can lawfully assume is reusable.

References:
- [powzix/ooz](https://github.com/powzix/ooz)
- [oodle-rs Cargo.toml](https://github.com/ymelois/oodle-rs/blob/main/Cargo.toml)
- [oodle-rs build.rs](https://github.com/ymelois/oodle-rs/blob/main/build.rs)
- [Blacksmith README](https://github.com/theawesomecoder61/Blacksmith)

## Next validation gate

1. Run the new section parser against small, user-owned byte ranges from `DataPC_ACE_Egypt.forge` and verify section boundaries exactly match the indexed resource range.
2. Establish lawful source and redistribution terms for an ARM64 Kraken decoder, or implement an independent decoder with a compatible test corpus.
3. Decode selected chunks and verify output lengths and the inner fastfile structure.
4. Decode one mesh resource into a documented intermediate representation and cross-check vertex/index counts and bounds against a trusted independent viewer.
5. Only then integrate the mesh into the Vulkan renderer.

Keep original and extracted commercial game assets out of Git and public APK artifacts.

**Release blocker:** this parser is not a decoder. No Origins-derived scene can be claimed until the compressed resources are actually decoded, converted and rendered.

# Oodle decompression gate — Origins resources

**Status: identification evidence only; no decoder integrated.**

This note records the current evidence for the compressed payload marker seen in selected Forge v28 resources. It is deliberately separate from the native runtime implementation: a two-byte marker classification does not prove that a full indexed resource can be decompressed or decoded into a usable mesh.

## Observed marker interpretation

The current Forge resource-block scanner preserves the first two payload bytes. The observed `8C 0A` prefix is consistent with an Oodle block header:

- `0x8C` is documented by the reverse-engineering reference as a restart-decoder block flag (the corresponding non-restart form is `0x0C`).
- The following byte identifies the decoder family. The reference maps `6` to Kraken, `10` to Mermaid/Selkie, `12` to Leviathan, `5` to LZNA and `11` to BitKnit.
- Therefore, `8C 0A` is consistent with a restart block using decoder type 10 (Mermaid/Selkie).

Reference: [RAD Oodle format notes — ReverseEngineering.wiki](https://reverseengineering.wiki/index.php/Library:RAD_Oodle). RAD's own product documentation confirms Mermaid and Selkie as Oodle compression families, but does not by itself establish the Origins container layout: [RAD Oodle Mermaid and Selkie](https://www.radgametools.com/oodlemermaidselkie.htm).

This interpretation supports classifying the marker in `forge_resource_blocks.cpp`; it does **not** establish that every resource in the observed block chain is a standalone Oodle stream, identify every wrapper field, verify a checksum algorithm, or validate any decoded output.

## Candidate decoder review

### `powzix/ooz`

The public `powzix/ooz` project contains a C++ decoder for Kraken, Mermaid, Selkie, Leviathan, LZNA and BitKnit. Its repository is GPL-3.0 and its README warns that it is not fuzz-safe. It is useful as a format-research reference, but is not integrated into SiwaDroid. Reuse would require an explicit project licensing decision, GPL compliance and a separate security review of malformed-input handling.

Reference: [powzix/ooz](https://github.com/powzix/ooz).

### `ymelois/oodle-rs`

Its Cargo metadata declares `MIT OR Apache-2.0`, but the reviewed build script compiles C++ sources from a local `oodle/src` directory. Its Nix development environment fetches that source tree and a prebuilt library from `WorkingRobot/OodleUE` under an Oodle SDK path. The package's own MIT/Apache metadata is not evidence that those separately fetched upstream Oodle SDK sources and binaries can be redistributed in this project. Do not integrate it based on the Cargo metadata alone.

References: [oodle-rs Cargo.toml](https://github.com/ymelois/oodle-rs/blob/main/Cargo.toml), [build.rs](https://github.com/ymelois/oodle-rs/blob/main/build.rs), [flake.nix](https://github.com/ymelois/oodle-rs/blob/main/flake.nix).

### Blacksmith

Blacksmith's public README describes viewing and converting Origins Forge resources, models, textures and sounds, and declares an MIT licence for the project. The same README says source for versions 1.7 and later is no longer published openly and lists separate third-party dependencies including Oodle/OodleSharp. Treat it as a capability reference, not as redistributable decoder source or proof that the third-party libraries have an applicable licence for SiwaDroid.

Reference: [Blacksmith README](https://github.com/theawesomecoder61/Blacksmith).

## Engineering decision

No Oodle implementation is copied, linked, bundled or downloaded into this repository at this stage. The current scanner remains a bounded header inspector; it does not decompress payloads.

The next decoder gate is:

1. Establish an applicable redistribution licence for a native ARM64 decoder, or obtain an independently implemented decoder whose source and test corpus have a compatible licence.
2. Confirm the exact Oodle block framing and quantum structure against small, user-owned Origins resource samples.
3. Test decoded byte counts, bounds, checksums where established, deterministic output and failure behavior on malformed/truncated inputs.
4. Keep commercial game data and decoded assets out of Git. Store only fixture hashes, format notes and synthetic regression fixtures.
5. Only after those gates pass, add a decompression interface to the offline asset converter and then decide whether runtime decompression is needed on Android.

**Release blocker:** without a lawful, validated decompression path and a demonstrated mesh/texture conversion, the project cannot yet load and render an Origins-derived scene. A successful APK build does not change this status.


## Correction — 2026-12-25

The earlier interpretation of the two-byte `8C 0A` payload prefix as an Oodle codec identifier is withdrawn. A reviewed Origins-capable 010 Editor template (`Dodylectable/Research`, `FORGE.bt`) places the codec selector in the compression-section header at byte offset `+0x0A`, where `0x08` is Kraken. The `8C 0A` bytes occur inside a payload in the samples previously inspected and are not sufficient to identify a codec. Do not classify them as Mermaid/Selkie.

The template describes the section framing as: 8-byte magic; `u16` compressed version; `u8` codec; `u32` read-buffer flags/size; `u32` chunk count; `chunkCount` pairs of `u32` decoded size and `u32` compressed size; then each compressed payload followed by a 4-byte opaque trailer. Its comments attribute the v28+ codec to Oodle Kraken and the common chunk buffer to `0x40000`. This is a third-party reverse-engineering reference, not yet byte-validated against the user's exact Origins archive. The new `forge_compression_stream` parser implements bounded inspection of this candidate layout and explicitly does not decompress it.

Reference: https://github.com/Dodylectable/Research/blob/master/010%20Editor/Ubisoft%20Anvil(Next)%20Engine%20(PC)/FORGE.bt

# Origins resource container v2 — current evidence

## Scope

This note records observations from the locally supplied, read-only probe report for the owner's copy of `DataPC_ACE_Egypt.forge`. The report itself is not stored in this repository. No game payload, extracted asset, texture, model, key or executable is committed.

## Observed asset group

The Forge v28 metadata index and full-payload report identify four LOD resources for `EGY_RUI_Block_Stone_02A`:

| Resource | Entry index | Resource ID | Stored bytes | Observed marker offsets |
|---|---:|---:|---:|---|
| `EGY_RUI_Block_Stone_02A_LOD0` | 35303 | 515459298288 | 35,655 | 0, 75 |
| `EGY_RUI_Block_Stone_02A_LOD1` | 42231 | 593261353916 | 24,117 | 0, 75 |
| `EGY_RUI_Block_Stone_02A_LOD2` | 5455 | 593261353930 | 14,424 | 0, 75 |
| `EGY_RUI_Block_Stone_02A_LOD3` | 357 | 593261353944 | 2,757 | 0, 61 |

All four payloads begin with the byte sequence `33 aa fb 57 99 fa 04 10`. At offset +8, the supplied bytes interpreted as a little-endian u16 yield `2`. The same marker recurs at the offsets shown. The strings `EGY_RUI_Block_Stone_02A_LOD<n>` and `WsCracked_M` appear in some payloads, but this does not establish the surrounding structure or the material's complete semantics.

## What is not established

- The marker recurrence does not prove that the payload is divided into a table-of-contents block and a data block.
- The bytes after the two-byte version diagnostic have not been assigned field meanings.
- No compression selector, codec, compressed-size field or decompressed-size field has been identified.
- No mesh vertex format, index format, coordinate system, material binding or texture payload has been decoded.
- High entropy and printable strings are clues only; they are not proof of compression or semantics.

## External format boundary

The public QuickBMS Scimitar compressed-container script recognizes the marker family but explicitly exits when its container version is not 1. Its version-1 compression mapping is therefore not evidence for how these version-2 resources are encoded. Do not apply its version-1 layout or compressor table to this sample.

The tool at `tools/origins_asset_recon/forge_container_probe.py` is deliberately a diagnostic scanner only. It finds exact marker bytes, reports the version bytes and measured spans, checks resource byte accounting, and hashes the payloads. It does not extract, decompress, decrypt, or produce a mesh.

## Next validation gate

Before a decoder is added, obtain an independently documented, legally usable description of this exact v2 resource wrapper or a clean-room reproducible comparison against a trusted exporter output for these same resources. Confirm the block boundaries, codec, expected decoded sizes and geometry-record semantics separately. Then add synthetic malformed-input tests and at least one legally shareable fixture or fixture hash/metadata pair. Only after that should a native reader convert one verified static mesh to SiwaMesh and render it on the POCO X7.

## Safety and repository hygiene

Use only the user's legally obtained game installation. Do not commit game archives or decoded proprietary assets. Do not copy restricted third-party source, binaries or undocumented research into SiwaDroid. This note records observations and unknowns; it is not an Origins decoder specification.

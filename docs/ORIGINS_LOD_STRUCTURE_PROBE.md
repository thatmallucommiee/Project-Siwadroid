# Origins LOD structural probe

`forge_lod_probe.py` is a read-only comparative tool for the four Egypt
stone-block LOD records identified in `ORIGINS_EGYPT_PREVIEW_FINDINGS.md`.

The current version reads each selected resource's **complete stored payload**
(up to a defensive 64 MiB per-resource limit) and reports:

- every resource-relative occurrence of the observed 8-byte sequence
  `33 aa fb 57 99 fa 04 10`;
- printable ASCII runs and Shannon entropy in 256-byte windows;
- byte-for-byte agreement ranges shared by every selected resource;
- the complete payload as hexadecimal, making the JSON report self-contained.

The tool does not infer field meanings. It does not call any byte range a
vertex buffer, index buffer, compression header, or mesh descriptor. It does
not decompress, decrypt, extract, decode geometry, or modify the archive.

## Termux usage

From the SiwaDroid repository:

```bash
python tools/origins_asset_recon/forge_lod_probe.py \
  "/storage/emulated/0/Download/ACOrigins/Assassins Creed Origins/DataPC_ACE_Egypt.forge" \
  --index-json "$HOME/siwadroid-egypt-forge-index.json" \
  -o "$HOME/siwadroid-egypt-lod-full-probe.json"
```

Copy the report to Downloads if you want to attach it here:

```bash
cp "$HOME/siwadroid-egypt-lod-full-probe.json" \
  "/storage/emulated/0/Download/siwadroid-egypt-lod-full-probe.json"
```

The default selection is LOD0 through LOD3 for
`EGY_RUI_Block_Stone_02A`. Use `--names NAME [NAME ...]` to select another
exact set of indexed resource names.

## Evidence boundary

Complete payload bytes allow more rigorous comparison than the earlier 4096-byte
prefix report. Repeated markers, byte agreement, entropy and printable strings
remain structural observations, not proof of field semantics or renderability.

A decoder still needs a testable format hypothesis and validation that it
produces finite vertex positions and valid triangle indices. Until then, the
native renderer remains a clear/present prototype.

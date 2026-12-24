# Origins LOD structural probe

`forge_lod_probe.py` is an exploratory, read-only comparison tool for the four
Egypt stone-block LOD records identified in
`ORIGINS_EGYPT_PREVIEW_FINDINGS.md`.

It reads a bounded prefix from each selected Forge v28 entry and reports:

- resource-relative occurrences of the observed 8-byte prefix
  `33 aa fb 57 99 fa 04 10`;
- printable ASCII runs;
- Shannon entropy in 256-byte windows;
- byte-for-byte agreement ranges shared by every selected resource.

The tool does not infer field meanings. In particular, it does not call any
byte range a vertex buffer, index buffer, compression header, or mesh descriptor.
It does not decompress, decrypt, extract, decode geometry, or modify the archive.

## Termux usage

From the SiwaDroid repository:

```bash
python tools/origins_asset_recon/forge_lod_probe.py \
  "/storage/emulated/0/Download/ACOrigins/Assassins Creed Origins/DataPC_ACE_Egypt.forge" \
  --index-json "$HOME/siwadroid-egypt-forge-index.json" \
  --prefix-bytes 4096 \
  -o "$HOME/siwadroid-egypt-lod-probe.json"
```

Copy the report to Downloads if you want to attach it here:

```bash
cp "$HOME/siwadroid-egypt-lod-probe.json" \
  "/storage/emulated/0/Download/siwadroid-egypt-lod-probe.json"
```

The default selection is LOD0 through LOD3 for
`EGY_RUI_Block_Stone_02A`. Use `--names NAME [NAME ...]` to select another
exact set of indexed resource names.

## Current evidence boundary

The existing previews show that the LOD records share the same leading custom
8-byte prefix. That is only a signature-like observation. A repeated prefix,
byte agreement, entropy, and printable strings are useful for locating structure;
none proves the payload's encoding or renderability.

The next decoder step requires a format hypothesis that can be checked against
all four LODs and then validated by producing finite positions and valid triangle
indices. Until then, the native renderer remains a clear/present prototype.

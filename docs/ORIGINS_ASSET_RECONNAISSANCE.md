# Origins asset reconnaissance — Module M0

## Implemented tools

- `origins_asset_inventory.py`: read-only filesystem inventory.
- `forge_v28_index.py`: metadata-only index parser for the observed single-chunk Forge v28 layout.
- `forge_resource_inspect.py`: bounded prefix reader for one indexed resource.
- `forge_container_probe.py`: bounded structural parser for the observed v2 raw-resource wrapper; no codec invocation.

## Current Origins evidence

Four user-owned Egypt stone LOD resources were supplied as a full-payload probe. The clean-room parser validates two contiguous wrapper records in each: a small raw block (30 or 44 bytes) followed by a compressed block. The second block's declared stored size ends exactly at the end of the resource. All four records carry codec byte `0x08`, which the public QuickBMS v0.1.4 reference maps to Oodle. This is a reference hint, not a successful decompression.

The installation inventory lists `oo2core_4_win64.dll`; that Windows x64 library is not directly usable by Android ARM64. Lawful native Oodle availability and redistribution rights are the current blocker. No Origins mesh has been decoded or rendered. See [Origins resource container v2](ORIGINS_CONTAINER_V2_RECON.md).

## Repository hygiene

Use only a legally obtained installation. Never commit game archives, executables, decoded commercial assets, proprietary keys or account data. Do not bypass DRM. Do not copy restricted third-party source or binaries without permission.

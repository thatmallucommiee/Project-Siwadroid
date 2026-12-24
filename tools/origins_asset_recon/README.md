# Origins asset reconnaissance tool

Read-only tools for examining a locally owned Assassin's Creed Origins installation. Python 3.10+; standard library only.

## Inventory and Forge metadata

```sh
python tools/origins_asset_recon/origins_asset_inventory.py "/path/to/Assassins Creed Origins" -o origins-inventory.json
python tools/origins_asset_recon/forge_v28_index.py "/path/to/DataPC_ACE_Egypt.forge" -o siwadroid-egypt-forge-index.json
python tools/origins_asset_recon/forge_resource_inspect.py "/path/to/DataPC_ACE_Egypt.forge" --index-json siwadroid-egypt-forge-index.json --entry-index 35303 --preview-bytes 128
```

The index reader parses metadata only. The resource inspector reads a bounded prefix from one indexed resource; neither decodes a game payload.

## Probe full resource payload reports

```sh
python tools/origins_asset_recon/forge_container_probe.py siwadroid-egypt-lod-full-probe.json -o siwadroid-egypt-container-report.json
```

The probe checks report/resource size accounting, marker offsets, the observed v2 header, u32 chunk tables, 4-byte per-chunk prefixes and stored byte ranges. It emits codec names only as reference hints from public QuickBMS `assassin_creed_raw.bms` v0.1.4. It does not call Oodle or any other codec, validate CRCs, extract data or decode geometry. Only the observed contiguous v2 sample layout is accepted as complete; other layouts are marked incomplete or rejected.

See `docs/ORIGINS_CONTAINER_V2_RECON.md`.

## Tests

```sh
python -m unittest discover -s tools/origins_asset_recon/tests -v
```

Keep generated inventory/probe JSON and all commercial game files out of Git. Reports may expose local filenames, resource names and IDs.


## Native runtime framing parser

`native/assets/origins_v2_container.h/.cpp` parses the observed v2 wrapper chain into bounded chunk metadata and offsets into the original input buffer. It never invokes Oodle or any other codec. GitHub Actions compiles and executes its synthetic malformed-input tests before the Android APK build.

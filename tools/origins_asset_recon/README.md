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

## Bulk decode of supported Origins v2 resources

The host-side bulk exporter is `decode_forge_v28_v2.py`. It pairs the existing
single-chunk Forge v28 index reader with the observed Origins v2 wrapper parser
and the pinned MIT `oozextract` revision used by the Android decoder.

Build the host decoder and run:

```sh
cargo build --release --manifest-path tools/origins_asset_recon/oodle_host/Cargo.toml
python tools/origins_asset_recon/decode_forge_v28_v2.py \
  --game-root "/path/to/Assassins Creed Origins" \
  --oodle-helper tools/origins_asset_recon/oodle_host/target/release/siwadroid-oodle-host \
  --output-zip origins-decoded-v2-assets.zip \
  --summary origins-decoded-v2-summary.json \
  --max-total-gib 40
```

The one-cell Colab entry point is
[`tools/colab/SiwaDroid_Origins_OneCell.ipynb`](../colab/SiwaDroid_Origins_OneCell.ipynb).
It mounts Google Drive, inventories the installation, builds the host decoder,
runs tests, and exports supported decoded resources to a ZIP on Drive.

**Coverage boundary:** this is not a universal Origins extractor. The current
Forge index reader supports only the observed single-chunk Forge v28 layout;
the bulk exporter supports only resources beginning with the observed
contiguous v2 wrapper and codec byte `0x08`. Other archive/index variants,
wrapper versions, codecs and resource formats are reported or skipped. The
exported bytes have not yet been semantically identified as meshes, textures,
skeletons, animations, audio or world data. This tool does not build a playable
APK, modify the original installation, or establish gameplay compatibility.

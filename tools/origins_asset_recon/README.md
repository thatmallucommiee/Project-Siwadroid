# Origins asset reconnaissance tool

A conservative, read-only toolset for examining a locally owned Assassin's Creed Origins installation.

## What it records

- Relative file paths, byte sizes and extensions.
- Broad file categories and short signature hints for public container/image/audio formats.
- Optional SHA-256 hashes for inventory entries.
- Forge v28 index metadata for the observed single-chunk layout.
- Bounded resource previews and read-only marker diagnostics for full-payload reports.

## What it does not do

These tools do not decrypt game data, bypass DRM, modify the installation, or silently infer unknown binary fields. The Forge v28 index reader only reads index metadata. The resource inspector reads a bounded prefix. The container probe scans bytes from a user-generated probe JSON report for exact marker sequences; it does not decompress, extract or decode geometry.

## Requirements

Python 3.10+; standard library only.

## Run on Windows

From a terminal in the SiwaDroid repository:

```powershell
py tools\origins_asset_recon\origins_asset_inventory.py "D:\Games\Assassins Creed Origins" --output ".\origins-inventory.json"
```

To hash every file (potentially slow on a large installation):

```powershell
py tools\origins_asset_recon\origins_asset_inventory.py "D:\Games\Assassins Creed Origins" --output ".\origins-inventory.json" --sha256
```

## Run in Termux

Grant Termux shared-storage access once, then run:

```sh
termux-setup-storage
python tools/origins_asset_recon/origins_asset_inventory.py "$HOME/storage/shared/Download/Assassins Creed Origins" -o "$HOME/siwadroid-origins-inventory.json"
```

Change the folder path to the actual location of your game files. Android scoped-storage restrictions may prevent Termux from reading some protected app directories; this tool does not request root access.

## Forge v28 index and bounded resource inspection

Generate a metadata-only index:

```sh
python tools/origins_asset_recon/forge_v28_index.py \
  "/path/to/Assassins Creed Origins/DataPC_ACE_Egypt.forge" \
  --output "$HOME/siwadroid-egypt-forge-index.json"
```

Inspect one indexed resource without extracting it:

```sh
python tools/origins_asset_recon/forge_resource_inspect.py \
  "/path/to/Assassins Creed Origins/DataPC_ACE_Egypt.forge" \
  --index-json "$HOME/siwadroid-egypt-forge-index.json" \
  --entry-index 35303 --preview-bytes 128
```

The inspector verifies the source filename and archive size against the index report, validates the selected byte range, and reads at most 4 KiB. Its signature hints are exact prefix matches; a missing signature is reported as unknown. No payload is decompressed, decrypted or modified.

## Probe a full-payload report

When a separate, read-only inspection step has generated a self-contained report with schema `siwadroid.origins-lod-full-payload-probe.v1`, run:

```sh
python tools/origins_asset_recon/forge_container_probe.py \
  "$HOME/siwadroid-egypt-lod-full-probe.json" \
  --output "$HOME/siwadroid-egypt-container-marker-report.json"
```

The probe validates payload lengths and hex, enforces input/resource size limits, computes payload hashes, and reports exact marker offsets, the two-byte little-endian diagnostic at the observed marker, and distance to the next marker. It deliberately does **not** call those distances chunks or substreams, and does not interpret the bytes after the version as a codec selector, TOC or geometry header. The observed LOD resources identify container version 2; a version-2 decoder has not been established. See `docs/ORIGINS_CONTAINER_V2_RECON.md`.

## Tests

```sh
python -m unittest discover -s tools/origins_asset_recon/tests -v
```

Keep generated inventory/probe JSON and all commercial game files out of Git. Reports can reveal local filenames, resource names and IDs; inspect them before sharing publicly.

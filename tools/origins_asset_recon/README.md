# Origins asset reconnaissance tool

A conservative, read-only inventory utility for a locally owned Assassin's Creed Origins installation.

## What it records

- Relative file paths, byte sizes and extensions.
- Broad file categories (archive candidate, texture, audio container, etc.).
- A 32-byte signature hint for common public container/image/audio formats.
- Optional SHA-256 hashes for every file.
- Whether common Origins executable filenames are present.

## What it does not do

It does not parse or extract FORGE/DATA archives, decode Ubisoft/Oodle compression, decrypt or bypass DRM, modify files, infer the game version, or prove that a file's extension matches its contents. The output is reconnaissance evidence, not a format parser.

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

## Forge resource header inspection

After generating a Forge v28 index JSON report, inspect one resource without extracting it:

```sh
python tools/origins_asset_recon/forge_resource_inspect.py \
  "/path/to/Assassins Creed Origins/DataPC.forge" \
  --index-json "$HOME/siwadroid-forge-index.json" \
  --entry-index 6 \
  --preview-bytes 128
```

You can select by an exact indexed name instead:

```sh
python tools/origins_asset_recon/forge_resource_inspect.py \
  "/path/to/Assassins Creed Origins/DataPC.forge" \
  --index-json "$HOME/siwadroid-forge-index.json" \
  --name "Default Textured Material Template"
```

The inspector verifies the source filename and archive size against the index report, validates the selected byte range, and reads at most 4 KiB from the selected resource. Its output includes a hex/ASCII preview, exact known-prefix signature hints, and entropy calculated over the preview only. A missing signature is reported as unknown; it is not treated as evidence of a specific compression format. The tool never writes, extracts, decrypts, or decompresses resource data. It preserves `metadata_field_40` as unknown.

## Tests

```sh
python -m unittest discover -s tools/origins_asset_recon/tests -v
```

Keep generated inventory JSON and all commercial game files out of Git. The report can reveal local filenames and folder structure; inspect it before sharing publicly.

## LOD region comparison

After generating the full-payload LOD probe, compare the second marker-to-name
region and a bounded byte window immediately after each resource name:

```sh
python tools/origins_asset_recon/forge_lod_region_compare.py \
  "/path/to/Assassins Creed Origins/DataPC_ACE_Egypt.forge" \
  --index-json "$HOME/siwadroid-egypt-forge-index.json" \
  --post-name-bytes 256 \
  --output "$HOME/siwadroid-lod-region-compare.json"
```

The report includes exact offsets, lengths, hex bytes, and cross-resource
byte-agreement ranges for both regions. It includes the name's NUL terminator
in the post-name region when present. It does not assign meanings to fields or
decode geometry. The post-name read is bounded to 4 KiB per resource.

## Automated LOD-family discovery and batch comparison

The index-only family scanner groups exact resource-name suffixes of the form
`<family>_LOD<number>`. By default it selects families containing LOD0, LOD1,
LOD2 and LOD3. It does not open archive payloads:

```sh
python tools/origins_asset_recon/forge_lod_family_scan.py \
  "DataPC_ACE_Egypt.forge" \
  --index-json "$HOME/siwadroid-egypt-forge-index.json" \
  --required-lods 0,1,2,3 \
  --output "$HOME/siwadroid-egypt-lod-families.json"
```

For a bounded cross-family comparison, use the batch comparator. This example
compares up to 12 complete `BIO_` families, including the boulder family
selected for the next independent validation:

```sh
python tools/origins_asset_recon/forge_lod_batch_compare.py \
  "/path/to/Assassins Creed Origins/DataPC_ACE_Egypt.forge" \
  --index-json "$HOME/siwadroid-egypt-forge-index.json" \
  --family-prefix BIO_ \
  --required-lods 0,1,2,3 \
  --max-families 12 \
  --post-name-bytes 256 \
  --output "$HOME/siwadroid-bio-lod-batch-compare.json"
```

The scanner output is metadata-only. The batch comparator reads the selected
indexed resource payloads to compare the second marker-to-name region and
bounded post-name windows; it does not modify, extract, decompress, decrypt or
decode them. Automatic grouping is based only on names and is not proof that
members share topology or a common payload schema. Keep generated reports out
of Git because they are derived from a commercial game archive and may expose
local asset names.

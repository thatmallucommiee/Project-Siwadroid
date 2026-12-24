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

## Tests

```sh
python -m unittest discover -s tools/origins_asset_recon/tests -v
```

Keep generated inventory JSON and all commercial game files out of Git. The report can reveal local filenames and folder structure; inspect it before sharing publicly.

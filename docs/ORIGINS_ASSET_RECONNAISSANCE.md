# Origins asset reconnaissance — Module M0

## Objective

Establish exactly what is present in a locally owned Assassin's Creed Origins installation before writing an archive parser or native asset loader.

## Evidence gathered from public tooling

| Tool | Publicly documented capability | SiwaDroid treatment |
|---|---|---|
| Blacksmith | Its public README says it can view/extract .forge resources and convert models, textures and sounds for Origins; it also documents PCK soundbank extraction. The README describes the project as MIT-licensed, but says source for version 1.7 and later is no longer published on GitHub. | External reference for capability and export formats. Do not assume its public older source covers current behavior or that all Origins resources are supported. |
| AnvilToolkit | Its current public description lists Origins support and unpack/repack operations for .forge and .data. | Reference only during reconnaissance. Do not bundle its binaries/source or copy its assets into SiwaDroid. Obtain permission and review terms before any reuse. |

References:
- Blacksmith README: https://github.com/theawesomecoder61/Blacksmith
- AnvilToolkit Origins page: https://www.nexusmods.com/assassinscreedorigins/mods/238
- AnvilToolkit current mod page/permissions: https://www.nexusmods.com/site/mods/455

The descriptions above establish that external tools claim to support certain archive/resource operations. They do not establish the precise binary layout, compression method, version coverage, or legal right to embed those tools in SiwaDroid.

## Implemented: read-only inventory

Run the script at tools/origins_asset_recon/origins_asset_inventory.py against the user's local game folder.

The tool:
- Enumerates files without following symbolic links.
- Records relative path, size, suffix, broad category and a 32-byte signature hint.
- Optionally hashes each file with SHA-256.
- Does not modify the game installation.
- Does not open archive payloads beyond the signature sample; it does not unpack, decrypt or interpret proprietary records.

Output schema: siwadroid.origins-inventory.v1.

## What we need from the first scan

1. Confirm the executable marker and installation folder shape.
2. Count .forge and .data files, their sizes and any patch/DLC variants.
3. Identify audio container candidates such as .pck and extracted audio streams such as .wem, if present.
4. Identify whether any loose exported textures/models exist beside the archives.
5. Compare file groups and sizes against the exact game build reported by the owner. The scanner cannot infer this build by itself.

## Next parser work — gated by inventory

Do not write a speculative .forge/.data parser from extensions alone. Select one small, representative archive and inspect it with a legally obtained, documented tool. Record:

- The exact input file's SHA-256 and byte size.
- The external tool name/version and operation used.
- The exported resource class and output format.
- The output's dimensions/vertex counts/duration where applicable.
- A repeatable fixture hash and a clear statement of what is still unknown.

Only then implement a clean-room reader for a single verified format/version. Add bounded reads, checked offsets/counts, decompression size limits, malformed-input tests and fixture coverage before adding more resource types.

## Safety and repository hygiene

- Use files from a legally obtained installation.
- Never commit game archives, executables, extracted models/textures/audio, proprietary keys, account data or authentication material.
- Keep generated inventory reports local; paths and filenames may be sensitive.
- Do not bypass DRM, account checks or ownership verification.
- Do not copy source from third-party tools unless the exact source version and its licence permit that reuse.

# Origins asset reconnaissance — Module M0

## Objective

Establish exactly what is present in a locally owned Assassin's Creed Origins installation before writing an archive parser or native asset loader.

## Evidence gathered from public tooling

| Tool | Publicly documented capability | SiwaDroid treatment |
|---|---|---|
| Blacksmith | Its public project page describes viewing/extracting .forge resources and converting models, textures and sounds for Origins. Its repository license is restrictive and expressly prohibits reuse without permission. | External capability reference only. Do not reuse source, undocumented research, binaries or assets without explicit permission. |
| AnvilToolkit | Its current public description lists Origins support and unpack/repack operations for .forge and .data. | Reference only during reconnaissance. Do not bundle its binaries/source or copy its assets into SiwaDroid. Review terms before any reuse. |

References:
- Blacksmith README: https://github.com/theawesomecoder61/Blacksmith
- Blacksmith license: https://github.com/theawesomecoder61/Blacksmith/blob/master/LICENSE
- AnvilToolkit Origins page: https://www.nexusmods.com/assassinscreedorigins/mods/238
- AnvilToolkit current mod page/permissions: https://www.nexusmods.com/site/mods/455

These descriptions establish only that external tools claim certain capabilities. They do not establish precise binary layouts, codec/version coverage or a right to embed third-party tools in SiwaDroid.

## Implemented: read-only inventory

Run the script at `tools/origins_asset_recon/origins_asset_inventory.py` against the user's local game folder.

The tool:
- Enumerates files without following symbolic links.
- Records relative path, size, suffix, broad category and a 32-byte signature hint.
- Optionally hashes each file with SHA-256.
- Does not modify the game installation.
- Does not open archive payloads beyond the signature sample; it does not unpack, decrypt or interpret proprietary records.

Output schema: `siwadroid.origins-inventory.v1`.

## Implemented: observed Forge v28 index metadata

`tools/origins_asset_recon/forge_v28_index.py` parses only the observed single-chunk Forge v28 index layout. It validates offsets and counts and preserves unknown fields. It does not read resource payloads for decoding.

## Implemented: bounded resource prefix inspection

`tools/origins_asset_recon/forge_resource_inspect.py` verifies the source filename/archive size against the index report and reads a bounded prefix from one selected resource. It detects only exact known signatures.

## Observed Origins resource wrapper requiring more research

The supplied Egypt LOD probe identifies four `EGY_RUI_Block_Stone_02A` LOD payloads (LOD0–LOD3) with stored sizes 35,655, 24,117, 14,424 and 2,757 bytes. Each begins with `33 aa fb 57 99 fa 04 10`; a little-endian u16 diagnostic at offset +8 is 2. A repeated marker occurs at offsets 0 and 75 for LOD0–LOD2, and 0 and 61 for LOD3. This is evidence of a repeated marker pattern, not proof of substream boundaries or a compression format.

The version-1 public Scimitar compressed-container reference explicitly rejects container versions other than 1. Its version-1 field mapping must not be applied to these version-2 payloads. See [Origins resource container v2](ORIGINS_CONTAINER_V2_RECON.md).

No geometry, textures or material bindings have yet been decoded from these resources. The next step is to establish the exact v2 wrapper and codec using independently verifiable evidence, then build a bounded clean-room reader.

## Safety and repository hygiene

- Use files from a legally obtained installation.
- Never commit game archives, executables, extracted models/textures/audio, proprietary keys, account data or authentication material.
- Keep generated inventory/probe reports local; filenames and resource IDs may be sensitive.
- Do not bypass DRM, account checks or ownership verification.
- Do not copy source or restricted research from third-party tools unless the exact material is licensed for reuse or explicit permission has been obtained.

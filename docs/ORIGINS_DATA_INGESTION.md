# Origins data ingestion in SiwaDroid

This document describes the current native game-data ingestion path on
`fuzzy-android-experimental`.

## Select the user's game folder

On first launch, SiwaDroid asks the user to select the directory containing
their legally obtained Assassin's Creed Origins installation. The Android
Storage Access Framework grants a persistent read-only folder permission.
SiwaDroid traverses folders and opens `.forge` files using file descriptors.
It does not copy the installation into app storage or modify the source files.

## What the native scanner currently understands

- The observed single-chunk Scimitar / Origins Forge v28 index layout.
- Bounded random-access reads of the Forge offset and metadata tables.
- Target resource-name caching for `EGY_RUI_Block_Stone_02A` and its LOD0–LOD3
  variants.
- The observed contiguous Origins v2 resource wrappers.
- Codec byte 8 (Oodle) blocks whose block marker is `8c 0a`, using the
  pinned clean-room `oozextract` decoder bridge.
- Havok TAG0 section, SDKV, in-file TYPE, DATA, INDX/ITEM, field and dynamic
  array metadata for supported in-file type tables.

Unknown Forge layouts are skipped rather than guessed. TCRF external Havok
compendia are not interpreted by this reader. Resource and decoded-buffer sizes
are bounded.

## Report output

After the scan, the Android app displays a text report and offers a share action.
The report includes archive/resource indices, selected resource IDs and sizes,
decoded block sizes/hashes/prefixes, Havok SDK versions, type/item counts, and
candidate mesh/geometry classes, fields and arrays.

The report is diagnostic input for implementing the actual Origins asset loader.
It is not itself a mesh converter or a playable game runtime.

## Explicit current limitation

This branch does not currently execute `ACOrigins.exe`, provide an Anvil engine
runtime, implement the complete Direct3D 11/Windows environment, or produce
playable Origins gameplay. A user's game folder supplies game data, not the
missing game-engine execution environment. No APK should be described as a
playable Origins port until the original game reaches an in-game interactive
state on the target Android device.

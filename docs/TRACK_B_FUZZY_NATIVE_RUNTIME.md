# Track B — Native Android runtime for Assassin's Creed Origins

**Branch:** `track-b-fuzzy-native-runtime`  
**Target:** Original AC Origins on POCO X7 5G (Dimensity 7300 Ultra, Mali-G615 MC2, Android 16).

## Mission

Run the original game, not a recreation. Keep all work isolated to Track B. The intended path is native Android ARM64 + Vulkan; no Wine, Winlator, Box64, Proton or emulation. Do not redistribute Ubisoft files, bypass DRM or use leaked/proprietary engine source.

## Current native baseline

Android GameActivity + C++ Vulkan shell, procedural SiwaMesh, sampled texture, depth-tested indexed draw and MVP camera transform. The user has confirmed the procedural quad renders on the POCO X7; framing remains poor. CI run #149 passed host tests, ARM64 debug APK build and APK payload verification.

## Origins asset milestone

The local user-owned Egypt LOD probe contains four `EGY_RUI_Block_Stone_02A` resources. The v2 parser validates two contiguous wrapper records in each resource. The first contains a 30/44-byte raw-size-equals-stored-size block. The second contains one block with codec byte `0x08`, mapped to Oodle by the public QuickBMS v0.1.4 reference. Declared chunk sizes and data ranges fit all four payloads exactly.

The local inventory lists `oo2core_4_win64.dll`, a Windows x64 game dependency, not an Android ARM64 library. No Oodle decompression or mesh decoding has been performed. See `docs/ORIGINS_CONTAINER_V2_RECON.md`.

## Next gates

1. Obtain a lawful Android-capable Oodle decoder and redistribution permission.
2. Decompress the LOD resources to bounded buffers; verify exact output sizes and fixture hashes.
3. Identify mesh/texture/material formats and convert one static mesh to SiwaMesh.
4. Render an Origins-derived mesh on the POCO X7.
5. Build animation, input, physics, audio, world streaming and gameplay toward a playable slice.
6. Continue toward original-game compatibility only after each subsystem is proven.

## Constraints and checklist

- [x] Native ARM64 Vulkan prototype builds and runs a procedural textured mesh.
- [x] CI test/build/APK payload verification passed for run #149.
- [x] Origins v2 wrapper/chunk layout validated against four full-payload LOD samples.
- [ ] Lawful Android Oodle integration.
- [ ] Decode and hash one Origins mesh.
- [ ] Render an Origins-derived mesh on device.
- [ ] Playable vertical slice.
- [ ] Full original-game compatibility.

CI is not device validation. No game payloads or proprietary binaries belong in this repository.

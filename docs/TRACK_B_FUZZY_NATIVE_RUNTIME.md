# Track B — Fuzzy-Inspired Native Android Runtime

**Branch:** `track-b-fuzzy-native-runtime`  
**Base:** `native-android-port-architecture`  
**Target:** Assassin's Creed Origins on POCO X7 5G (Dimensity 7300-Ultra, Mali-G615 MC2, 8 GB RAM, Android 16)  
**Status:** Experimental research and implementation track. This branch must not be merged into the main/Track A line until its work is independently reviewed.

## Mission

Investigate the engineering approach used by the Android project known as Fuzzy, then build and validate a separate SiwaDroid implementation track informed by verified findings.

The goal is not to copy Fuzzy's branding, binaries, proprietary code, assets, or undocumented assumptions. The goal is to identify the actual technical mechanisms behind its reported Android execution path and determine which ideas can lawfully and realistically be implemented for Origins.

## Isolation rules

- Work only on this branch for Track B.
- Do not modify `main` or Track A branches from this workstream.
- Do not replace or delete the existing compatibility-engine workflow.
- Keep experiments behind separate modules, build variants, and CI jobs.
- Never treat CI compilation as proof of on-device operation.
- Do not redistribute Ubisoft game files, bypass DRM/authentication, or use leaked/proprietary source code.

## Evidence discipline

Every statement about Fuzzy must be classified as one of:
1. **Verified** — directly established by inspectable APK contents, reproducible runtime behaviour, developer-published source, or an attributable technical statement.
2. **Reported** — stated by the developer or a third-party investigator but not independently reproduced.
3. **Hypothesis** — a possible explanation that still needs evidence.

An ARM64 native library in an APK does not, by itself, prove that the original Windows game executable was recompiled for Android. A native launcher, a native engine, binary translation, compatibility components, and a hybrid design are distinct possibilities. Do not claim which one Fuzzy uses until binary and runtime evidence supports it.

## Existing baseline

The branch contains an Android GameActivity + C++ Vulkan shell, a textured procedural SiwaMesh demo path, startup capability diagnostics, swapchain recreation and camera MVP transforms. The user has confirmed on POCO X7 that a procedural textured quad renders. The latest known build is CI run #144 for commit `0bf5fe4`; it builds and passes APK payload checks. The screenshot shows a small, oblique quad; framing needs improvement.

This is not a complete scene renderer and contains no verified Origins asset path or gameplay systems.

## Native platform work (B1/B2)

- Android GameActivity/native app glue.
- Vulkan instance/device/surface/swapchain on ARM64.
- Depth-tested indexed geometry and sampled texture.
- SiwaMesh v1 bounded mesh conversion/loading.
- Camera MVP transform using a 64-byte vertex-stage push constant.
- GitHub Actions tests, ARM64 APK build and payload verification.

CI proves source/build/payload properties only. It does not prove Mali stability or Origins compatibility.

## Origins asset pipeline (B3)

### Implemented reconnaissance tools

- `origins_asset_inventory.py`: read-only filesystem inventory.
- `forge_v28_index.py`: metadata-only parser for the observed single-chunk Forge v28 index.
- `forge_resource_inspect.py`: bounded prefix reader for one indexed resource.
- `forge_container_probe.py`: read-only marker/version diagnostic for self-contained full-payload probe reports; no codec or geometry interpretation.

### Current evidence

The user supplied a read-only Egypt LOD probe for the local `DataPC_ACE_Egypt.forge`. Four `EGY_RUI_Block_Stone_02A` LOD resources were identified. Their repeated marker begins with `33 aa fb 57 99 fa 04 10`, and the two-byte little-endian diagnostic at marker offset +8 reads version 2. The public Scimitar compressed-container reference that was inspected supports version 1 only and explicitly rejects other versions. The v2 wrapper, codec, decoded sizes and mesh semantics remain unknown.

Detailed observations and limitations are in `docs/ORIGINS_CONTAINER_V2_RECON.md`.

### B3 exit gate

A verified version-2 container reader, codec/decompression limits, a mesh parser with synthetic malformed-input tests, and a native render of one legally obtained Origins-derived asset on the POCO X7. None of those exit conditions is complete yet.

## Native engine vertical slice (B4)

Only after an Origins-derived asset path is proven:
- Resource lifetime and streaming.
- Static and skinned mesh support.
- Animation import/playback.
- Collision and character movement.
- Audio, input and game systems.
- A small test scene with a documented interaction loop.

This would still be a limited vertical slice, not the full game. The actual end goal remains the original AC Origins game on native Android.

## Native asset pipeline foundation

SiwaMesh v1 is a bounded intermediate static-mesh format. The host-side OBJ converter supports position/UV/normal attributes, positive and negative indices, and polygon fan triangulation. Its parser rejects unsupported headers, oversized counts, malformed payload lengths, non-finite vertex values and out-of-range indices. Unit tests cover round trips and malformed inputs.

This format is not a parser for Origins .forge archives.

## Legal and repository hygiene

- Use only game files from the user's legally obtained installation.
- Do not commit game archives, executables, extracted commercial assets or proprietary keys.
- Do not use restricted third-party source or undocumented research without permission.
- No DRM bypass or Windows compatibility runtime in the native Track B execution path.

## Current checklist

- [x] Create isolated Track B branch.
- [x] Preserve the existing native architecture prototype as the branch base.
- [x] Inspect user-supplied Fuzzy APK metadata and record SHA-256.
- [x] Complete initial APK/ELF dependency inventory.
- [x] Audit the SiwaDroid native baseline and CI.
- [x] Build and payload-check ARM64 debug APK in CI (run #144 at commit `0bf5fe4`).
- [x] Render procedural indexed textured geometry on POCO X7.
- [ ] Correct camera framing on POCO X7.
- [ ] Establish Origins Forge v2 wrapper and codec.
- [ ] Decode and validate one Origins static mesh.
- [ ] Render one Origins-derived asset on the POCO X7.
- [ ] Implement animation, collision, character movement, audio and gameplay systems.
- [ ] Reach a playable vertical slice.
- [ ] Reach full original-game compatibility.

## Reporting format

Every progress report states what changed, files/commit, test/build command, result, whether the phone was tested, known failures and next blocker. Do not mark a task complete unless its stated test has passed.

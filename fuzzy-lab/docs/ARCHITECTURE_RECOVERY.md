# Fuzzy Architecture Recovery — Evidence Ledger

## Identified project

The recovered APK is `com.thegwchr.fuzzy`, labelled Grand Theft Auto V, version
1.61.1. The inspected APK is ARM64-only, approximately 77.5 MiB, and packages a
large AArch64 `libgtav.so` plus a separate `libfzvulkan.so` and helper libraries.
The exact inspected APK SHA-256 is recorded in
`docs/FUZZY_APK_STATIC_ANALYSIS_1.61.1.md` in the parent project history.

The APK was inspected statically. It was not installed or executed as part of that
analysis. The package name, self-signed debug certificate and file name do not
establish official provenance.

## Directly observed from the APK analysis

- `libgtav.so` is ELF64 AArch64 and depends on `libfzvulkan.so`, Android system
  libraries and `libaaudio.so`.
- The game library imports Android asset-manager, native-window/input, AAudio and
  Vulkan functions.
- `libfzvulkan.so` exports Vulkan entry points and contains dynamic loader/
  dispatch strings, including system Vulkan library and Adreno-tools references.
  Treat it as a loader/dispatch shim, not as the GPU driver.
- Separate helper libraries expose linker-load hooks, file-path redirection and
  GSL allocator hooks.
- The package has launcher/game-process separation, data import/download/verify
  flows, and Vulkan driver selection UI.
- The game data itself is external to the APK.
- A pipeline seed file exists, but its schema and exact runtime role were not
  established.

## Developer-reported architecture notes

The historical Fuzzy developer channel reports native executable/rendering/touch
integration and Mali support. It also reports fixes involving Vulkan feature
selection, Mali device creation, texture streaming corruption, 64 KiB heap
alignment, swapchain image counts, shader/pipeline cache, and Android UI-thread
work. These are developer reports, not independently reproduced experiments.

The reported Mali advice is to use the system Vulkan driver on Mali devices rather
than Adreno-oriented custom driver packages. The reported Mali feature fix avoids
requesting optional sparse-binding, geometry-shader and tessellation-shader
features that the renderer does not use.

## Not established

- The source lineage or provenance of `libgtav.so`.
- Whether it is a clean vendor source build, source port, or another construction.
- A public source tree or reproducible Fuzzy build recipe.
- The complete `libfzvulkan.so` loader contract or custom-driver package format.
- The pipeline seed file schema.
- Exact internal file/allocator hook semantics.
- A verified runtime trace from the inspected APK.

## Clean-room implementation boundary

This lab reimplements generic architecture concepts in original code. It does not
copy Fuzzy binaries, decompiled implementation code, unknown offsets, game assets,
or authentication/DRM workarounds. No inference that Fuzzy's engine code or RAGE
renderer can be used for AC Origins is justified.

## Sources

- Fuzzy APK static analysis: parent branch file
  `docs/FUZZY_APK_STATIC_ANALYSIS_1.61.1.md`.
- Initial reconnaissance and source ledger: parent branch file
  `docs/FUZZY_RECONNAISSANCE.md`.
- Developer update channel (public): https://t.me/s/thegooneralwheelchair/196
  and https://t.me/s/thegooneralwheelchair/268

This document is an evidence summary; developer-reported claims are labelled as
such and must not be upgraded to verified runtime behavior without reproduction.

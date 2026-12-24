# Fuzzy Android Architecture Lab

This is an independent, clean-room research branch for studying ideas visible in the
Project Fuzzy Android GTA V package. It is not part of SiwaDroid mainline and does
not contain Fuzzy binaries, decompiled proprietary implementation code, game assets,
or DRM/authentication workarounds.

## What this first implementation does

- Builds an ARM64 Android APK with a Java Activity and a native C++ runtime.
- Creates an Android Vulkan surface, selects a physical device and graphics/present
  queue, creates a swapchain, submits command buffers, clears swapchain images, and
  presents them.
- Queries Vulkan feature and memory properties, but enables no optional Vulkan
  features for this clear-only probe. Unused sparse binding, geometry shader and
  tessellation shader features are deliberately not requested.
- Provides host-testable clean-room primitives for Vulkan feature policy, GPU memory
  budgeting, 64 KiB-safe alignment, a fence-retired upload ring, bounded asset-read
  windows and pipeline-cache identity.
- Keeps Android lifecycle and touch events in a small platform adapter.

## What it does not do

It does not execute Windows PE files, implement a Windows API, translate x86-64
instructions, translate Direct3D 11 shaders, or load ACOrigins.exe. It is not yet a
game engine, does not decode Origins resources, and does not draw a 3D game scene.
The current Vulkan output is a clear-only swapchain smoke path. A successful APK
build is not proof that it runs on the POCO X7; install and device logs are still
required.

## Build

The CI workflow at `.github/workflows/fuzzy-lab.yml` builds the debug APK and runs
portable C++ unit tests. Open the workflow artifact named
`Fuzzy-Android-Lab-arm64` to obtain the APK.

## Next gates

1. Run the Vulkan surface/device/swapchain probe on the POCO X7 and retain the log.
2. Add a real graphics pipeline and shader compiler/cache round-trip test.
3. Add GPU memory-budget telemetry and stress-tested bounded streaming.
4. Implement an explicit D3D11 shader/API translation research spike, only if its
   semantics and licence permit a clean-room implementation.
5. Determine whether the target game's native engine/source route exists. Fuzzy's
   RAGE-specific ARM64 engine is not reusable for Ubisoft's Anvil engine.

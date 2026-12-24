# Fuzzy Android Lab — Engineering Status

**Date:** 2026-12-25  
**Branch:** fuzzy-android-experimental  
**Current implementation commit:** 560d03a6990752fe985dafef7b1b614a29ae642d  
**Parent:** track-b-fuzzy-native-runtime at f7d53b9ea10ff5338451dab1b50db1635d5abcc0

## Delivered in this experiment

- Recovered and documented static APK evidence for Fuzzy package com.thegwchr.fuzzy, version 1.61.1.
- Added a separate fuzzy-lab/ subtree and a branch-specific GitHub Actions workflow.
- Added an original Android Activity + C++ JNI adapter.
- Added a native Vulkan Android-surface/device/queue/swapchain/command-buffer clear-and-present smoke path.
- Added portable clean-room primitives for feature selection, conservative optional-feature policy, memory budgets, 64 KiB alignment, fence-retired upload-ring allocation, bounded asset-read windows, and pipeline identity.
- Added native runtime capability logging for selected Vulkan device, API, optional feature availability and device-local heap size.
- Removed the extra Java UI overlay so the prototype presents only through the Vulkan surface; native diagnostics are logged to logcat.
- Added an Origins-specific feasibility assessment.

## Build evidence

### Successful run

- Workflow: Fuzzy Android Architecture Lab
- Run: https://github.com/thatmallucommiee/Project-Siwadroid/actions/runs/51680443135
- Run number: 3
- Commit: 560d03a6990752fe985dafef7b1b614a29ae642d
- Result: success
- Portable C++ architecture tests: pass
- ARM64 Android Gradle/CMake build: pass
- APK ABI verification: pass (ELF64, AArch64)
- Artifact: Fuzzy-Android-Lab-arm64
- Artifact ID: 17807400534
- APK SHA-256: ef88b06eff18c43cc1e42c4694e3023f6279218c2d22e95bc44e1a1906c5a864
- APK size: 545,260 bytes

### Earlier failed build and correction

Run 1 failed because the Android platform Vulkan declarations were not enabled. The fix was to define VK_USE_PLATFORM_ANDROID_KHR before including vulkan/vulkan.h. Run 3 passed after this change. The intermediate run is not counted as a successful build.

## Milestone checklist

- [x] Original Fuzzy APK statically inspected and hash recorded.
- [x] Fuzzy architecture evidence and unknowns documented.
- [x] Independent experimental branch created.
- [x] Native Android build environment established in CI.
- [x] Portable runtime-core tests pass.
- [x] Android ARM64 native library compiles and packages into an APK.
- [x] Android Vulkan surface/device/swapchain/submit/present code compiles.
- [ ] APK installed and Vulkan clear/present verified on POCO X7.
- [ ] Runtime Vulkan features and driver identity captured from the target phone.
- [ ] Graphics pipeline, shaders, texture upload and pipeline-cache persistence implemented.
- [ ] Asset streaming and memory-budget primitives integrated into Vulkan resource lifetime.
- [ ] Audio integration implemented and tested.
- [ ] Full Android input/controller path implemented and tested.
- [ ] CPU execution strategy for Origins independently established from the actual executable.
- [ ] Origins-specific renderer, engine, resource, animation and gameplay compatibility demonstrated.
- [ ] Performance and thermal benchmarks collected on the target phone.

## Current limitations

The APK is a clear-only Vulkan probe, not a game runtime. It does not load GTA V, AC Origins or Windows executables. It has no shader graphics pipeline, mesh draw, texture decoder, asset reader, game audio engine, controller mapping, or world streamer. Portable memory and streaming helpers are currently unit-tested but not connected to Vulkan allocations or game assets. No on-device run or FPS benchmark has been recorded.

The available Origins inventory lists 352 files totalling 73,791,539,031 bytes and includes an ACOrigins.exe entry of 79,880,192 bytes. Its recorded signature hint is unidentified; the PE machine type and CPU instruction requirements have not yet been read from the executable bytes. This lab therefore does not assert AVX, AVX2 or any other specific x86 instruction-set requirement.

## Origins feasibility conclusion

Steam lists the PC release as requiring a 64-bit processor/OS and DirectX 11. Fuzzy's inspected engine is AArch64 Android code making Vulkan/Android calls. Fuzzy demonstrates a game-specific native ARM64 port architecture, not a general-purpose x86-64 Windows or Direct3D 11 compatibility runtime.

A native Fuzzy-style Origins port therefore needs a legally available ARM64 build route for the relevant Anvil engine, or a major independent clean-room reimplementation. The current APK establishes neither route.

## Next engineering task

Run the Vulkan probe on the POCO X7 and retain its device/API/feature/memory log. Then add a real shader-backed graphics pipeline and a persistent, driver-keyed pipeline-cache round trip. Only after that should the memory budget and streaming ring be connected to actual Vulkan buffers/images and tested under controlled pressure.

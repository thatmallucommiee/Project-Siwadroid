# SiwaDroid

Experimental, multi-device Android compatibility research project targeting x86-64 Windows game workloads on Android.

## Device support strategy

SiwaDroid is not designed exclusively for the POCO X7 5G. The Android application targets Android 8.0 (API 26) and newer, and the native diagnostics library is built for these Android ABIs:

- `arm64-v8a` — 64-bit ARM phones and tablets.
- `armeabi-v7a` — 32-bit ARM devices.
- `x86_64` — 64-bit x86 Android devices and emulators.

Android selects the matching native library for the device. Devices without a supported ABI or Vulkan implementation must show a clear unsupported/unavailable status rather than crash.

**Initial test device:** POCO X7 5G — MediaTek Dimensity 7300 Ultra, Mali-G615 MC2, 8 GB RAM. This is the first validation target, not the only intended target.

## Project status

This repository contains an Android application, native Vulkan capability diagnostics, and CI build configuration. It is not yet a working PC-game compatibility runtime, and it does not currently run Assassin's Creed Origins.

## Intended architecture

- Android-native application and lifecycle management.
- Runtime detection of Android version, CPU ABI, memory, Vulkan physical devices, driver and graphics capabilities.
- Research into ARM64-hosted x86-64 CPU translation and Windows compatibility components.
- Research into Direct3D-to-Vulkan graphics translation, subject to device-driver support and upstream compatibility.

A compatibility layer is not a native port. Performance and compatibility vary by device and must be measured on real hardware. Supporting an Android ABI does not guarantee that a specific PC game will run on that device.

## Compatibility-layer scope

SiwaDroid is an Android-native Windows compatibility and execution layer, not a traditional full-system PC emulator. The intended research direction is CPU instruction translation, Windows API compatibility, and graphics API translation while using the Android host kernel and GPU driver. These components are not integrated yet.

The Vulkan preflight report checks baseline API, queue, extension and format capabilities. A passing result is only an initial hardware screen; it does not certify DXVK compatibility or prove that a game will render. Actual device creation, Android surface presentation, shader execution, and sustained rendering still require separate runtime tests.

## Legal and repository boundaries

Only original project code, documentation, build configuration, and properly licensed upstream references belong here. Do not commit commercial game files, copyrighted assets, cracks, DRM-bypass components, or third-party binaries without appropriate rights.

SiwaDroid will not implement or distribute DRM circumvention or crack installation.

## Build

The GitHub Actions workflow builds the Android APK using a hosted Android SDK, NDK and CMake. The APK includes native libraries for the ABIs listed above.

## Roadmap

1. Establish a reproducible multi-ABI Android APK build.
2. Validate Vulkan and device diagnostics across different manufacturers and GPU vendors.
3. Evaluate CPU translation and Windows compatibility components.
4. Evaluate graphics translation and input integration.
5. Measure memory use, thermals, stability, and frame pacing on a range of real devices.

Every milestone must be validated independently.
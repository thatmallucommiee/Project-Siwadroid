# SiwaDroid

Experimental Android compatibility research project targeting x86-64 Windows game workloads on ARM64 Android devices.

**Initial target device:** POCO X7 5G — MediaTek Dimensity 7300 Ultra, Mali-G615 MC2, 8 GB RAM.

## Project status

This repository currently contains the initial Android application scaffold and CI build configuration. It is not yet a working PC-game compatibility runtime, and it does not currently run Assassin's Creed Origins.

## Intended architecture

- Android-native application and lifecycle management.
- Hardware and Vulkan capability diagnostics on the Android system driver.
- Research into ARM64-hosted x86-64 CPU translation and Windows compatibility components.
- Research into Direct3D-to-Vulkan graphics translation, subject to device-driver support and upstream compatibility.

A compatibility layer is not a native port. Performance and compatibility are unknown and must be measured on the target device before making claims.

## Legal and repository boundaries

Only original project code, documentation, build configuration, and properly licensed upstream references belong here. Do not commit commercial game files, copyrighted assets, cracks, DRM-bypass components, or third-party binaries without appropriate rights.

SiwaDroid will not implement or distribute DRM circumvention or crack installation.

## Build

The GitHub Actions workflow builds the Android debug APK using a hosted Android SDK. Local builds require a compatible JDK, Gradle, and Android SDK.

## Roadmap

1. Establish a reproducible Android APK build.
2. Add Android-side Vulkan and device diagnostics.
3. Evaluate CPU translation and Windows compatibility components.
4. Evaluate graphics translation and input integration.
5. Measure memory use, thermals, stability, and frame pacing on real hardware.

Every milestone must be validated independently.
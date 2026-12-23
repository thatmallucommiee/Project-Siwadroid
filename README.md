# SiwaDroid

Experimental Android-native Windows compatibility and execution-layer research project. It is not a traditional full-system PC emulator.

## Current application milestone (0.5.0)

- Multi-ABI Android APK: `arm64-v8a`, `armeabi-v7a`, and `x86_64`.
- Native Vulkan physical-device and capability diagnostics.
- Android Vulkan surface, swapchain, render-pass, and presentation smoke test.
- Host profile: ABI family, available CPU cores, total/available RAM, app memory class, and low-memory threshold.
- Vulkan rendering work is dispatched off the Android UI thread; stale surface results are discarded after lifecycle changes.
- Stable signing is retained through the existing CI secrets and keystore workflow.

The Vulkan smoke test currently clears and presents a frame. It is not yet a textured 3D scene, and it does not establish Direct3D or Windows-game compatibility.

## Architecture and compatibility status

The intended architecture is an Android-native host with CPU instruction translation, Windows API compatibility, and graphics API translation. The Android kernel and vendor GPU driver remain the host platform.

Not integrated yet:
- x86-64 CPU translation runtime.
- Wine / Windows API compatibility layer.
- DXVK or another Direct3D-to-Vulkan implementation.
- PC-game launch, input, audio, and storage integration.

ABI support alone does not guarantee that a device can run a Windows game. Vulkan extension coverage, driver behavior, memory pressure, thermal limits, CPU translation performance, and game-specific requirements must be validated independently.

## Device support

The app targets Android 8.0 (API 26) and newer, with native builds for the three ABIs above. The initial hardware validation device is POCO X7 5G (Dimensity 7300 Ultra, Mali-G615 MC2). Other devices require their own runtime tests; no blanket compatibility claim is made.

## Build and validation

GitHub Actions builds the APK using Android SDK, NDK, CMake, and Gradle. A successful CI build proves compilation and packaging only. Real-device Vulkan presentation and sustained rendering must be tested on hardware.

Only original code and properly licensed dependencies/assets belong in this repository. Do not commit commercial game files, cracks, DRM-bypass components, or unlicensed third-party binaries.

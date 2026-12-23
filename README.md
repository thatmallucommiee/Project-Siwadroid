# SiwaDroid

Experimental Android-native Windows compatibility and execution-layer research project. It is not a traditional full-system PC emulator.

## Current application milestone (0.7.0-beta.1)

- Multi-ABI Android APK: `arm64-v8a`, `armeabi-v7a`, and `x86_64`.
- Native Vulkan physical-device and capability diagnostics.
- DXVK 3.x requirement precheck that reads Vulkan API version, required extensions, and supported feature bits; a passing result is not a guarantee of DXVK or Android-driver compatibility.
- Android Vulkan surface and swapchain renderer with a shader-backed, depth-tested, vertex-coloured 3D cube draw; explicit checks cover required extensions, surface formats/modes, queue support, and swapchain capabilities.
- Host profile: ABI family, available CPU cores, total/available RAM, app memory class, and low-memory threshold.
- Conservative runtime working-set policy based on live available RAM and total system RAM; this is a ceiling estimate, not a memory reservation.
- Thermal-state reporting on Android versions that expose the thermal API.
- Render callback back-pressure to avoid queuing duplicate native Vulkan surface tests.
- Vulkan rendering work and capability scans are dispatched off the Android UI thread; stale surface results are discarded after lifecycle changes.
- Beta dashboard includes explicit controls to rerun the 3D GPU test and refresh Vulkan diagnostics.
- Stable signing is retained through the existing CI secrets and keystore workflow.

The current scene is a single-frame 3D pipeline validation: vertex/index buffers, vertex and fragment shaders, push constants, depth testing, and swapchain presentation. The beta dashboard can rerun this test on demand. The scene is not yet textured, animated, or a game renderer, and it does not establish Direct3D or Windows-game compatibility.

## Architecture and compatibility status

The intended architecture is an Android-native host with CPU instruction translation, Windows API compatibility, and graphics API translation. The Android kernel and vendor GPU driver remain the host platform.

Not integrated yet:
- x86-64 CPU translation runtime.
- Wine / Windows API compatibility layer.
- DXVK or another Direct3D-to-Vulkan implementation.
- PC-game launch, input, audio, and storage integration.

ABI support alone does not guarantee that a device can run a Windows game. Vulkan extension coverage, driver behavior, memory pressure, thermal limits, CPU translation performance, and game-specific requirements must be validated independently.

## Device support

The app targets Android 8.0 (API 26) and newer, with native builds for the three ABIs above. The initial hardware validation device is Redmi Note 14 Pro 5G (device identifier Xiaomi 24090RA29I, Mali-G615 MC2, Android 16). Other devices require their own runtime tests; no blanket compatibility claim is made.

## Build and validation

GitHub Actions runs JVM policy tests, builds the APK using Android SDK, NDK, CMake, and Gradle, validates the GLSL-to-SPIR-V output, runs JVM policy tests, builds the APK, and verifies that all three native ABI libraries are actually packaged. A successful CI build proves compilation and packaging only. Real-device Vulkan presentation and sustained rendering must be tested on hardware.

Only original code and properly licensed dependencies/assets belong in this repository. Do not commit commercial game files, cracks, DRM-bypass components, or unlicensed third-party binaries.

# SiwaDroid

Experimental Android-native Windows compatibility and execution-layer research project. It is not a traditional full-system PC emulator.

## Current application milestone (0.8.0-beta.1)

- Android beta dashboard with Home, Controls, Settings, and Device pages.
- Assassin's Creed Origins target profile, explicitly marked as not yet launchable.
- Contextual touch-control layout presets for exploration, combat, horse, and sailing.
- Left- and right-handed control layout selection.
- Control size and opacity customisation with locally persisted preferences.
- Resettable control configuration.
- Graphics target presets (Performance, Balanced, Quality), resolution targets, and frame-cap preferences. These are saved profiles only; they do not change a game renderer until a runtime is integrated.
- Native Vulkan physical-device and capability diagnostics, including a DXVK 3.x requirement precheck.
- Android Vulkan surface and swapchain renderer with a shader-backed, depth-tested, vertex-coloured 3D cube draw.
- Host profile: ABI, CPU cores, RAM, app memory class, and thermal reporting.
- Native rendering and Vulkan diagnostics run off the UI thread with duplicate-work back-pressure and lifecycle checks.
- Multi-ABI Android APK: `arm64-v8a`, `armeabi-v7a`, and `x86_64`.

## Important beta limitation

This is a functional Android control-layout/settings prototype and Vulkan test application, **not a playable Assassin's Creed Origins port**. The control profiles are UI/layout previews and do not inject input into a game. The graphics and frame-cap options are stored target preferences and do not alter a game renderer.

Not integrated:
- x86-64 CPU translation runtime.
- Wine / Windows API compatibility.
- DXVK or another Direct3D translation implementation.
- Game process launch, game input mapping, game audio, save integration, or game-specific performance tuning.

The Redmi Note 14 Pro 5G (device identifier Xiaomi 24090RA29I, Mali-G615 MC2, Android 16) is the current reference device. Its Vulkan surface and 3D draw path have been validated. Its Vulkan 1.3.247 driver does not satisfy the current DXVK 3.x precheck. No game compatibility claim is made.

## Build and validation

GitHub Actions runs JVM policy tests, compiles the Android app and native libraries, validates shader assets, and verifies ABI packaging. CI success proves compilation and packaging, not Windows game execution or sustained game performance.

Only original code and properly licensed dependencies/assets belong in this repository. Do not commit commercial game files, cracks, DRM-bypass components, or unlicensed third-party binaries.

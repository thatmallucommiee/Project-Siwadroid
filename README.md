# SiwaDroid

Experimental Android-native Windows compatibility and execution-layer research project. It is not a traditional full-system PC emulator.

## Current application milestone (0.9.0-beta.2)

- Android dashboard with Home, Library, Controls, Settings, and Device pages.
- Assassin's Creed Origins target profile, explicitly marked as not yet launchable.
- SAF game-folder selection and bounded recursive discovery of `ACOrigins.exe` in a user-selected installation.
- Contextual touch-control layouts for exploration, combat, horse, and sailing.
- Custom virtual movement and camera joysticks with normalised axes.
- Action buttons emit press/release events into a reusable input bridge.
- Android Bluetooth/USB gamepad key, stick, and trigger mapping into the same input bridge.
- Per-profile draggable control positions, handedness selection, size and opacity preferences.
- Local graphics target presets, resolution targets, and FPS-cap preferences. These are preferences only; they do not currently change a game renderer.
- Native Vulkan diagnostics, device feature checks, and DXVK 3.x requirement precheck.
- Shader-backed, depth-tested Vulkan 3D cube renderer validated on the reference phone.
- Runtime readiness report for the Linux/glibc rootfs, process supervisor, Box64, Wine and D3D11 backend. Detected files are not treated as proof of execution.
- Pinned base-runtime installer for the Winlator Linux/glibc rootfs and Box64 0.4.4. It checks exact upstream sizes and Git blob hashes, extracts into a staging directory, validates the Linux shell and ARM64 Box64 ELF, then activates with rollback protection. Device execution remains unverified.
- Host profile: ABI, CPU cores, RAM, app memory class and thermal reporting.
- Native rendering and Vulkan diagnostics are dispatched off the UI thread with lifecycle checks.
- CI builds `arm64-v8a`, `armeabi-v7a`, and `x86_64` variants in one APK.
- The Android APK includes native host libraries for `arm64-v8a`, `armeabi-v7a`, and `x86_64`; the current Box64/rootfs bootstrap is ARM64-only. Other host ABIs are not yet supported by the Windows runtime.

## Important beta limitation

This is an Android launcher/control prototype and Vulkan test application, **not a playable Assassin's Creed Origins port**.

The virtual controls and Android controller mapper currently report normalised input events inside SiwaDroid. There is no Windows guest process to receive them yet. The Library page can discover `ACOrigins.exe`; discovering an executable does not launch it.

The graphics and frame-cap settings are saved target preferences and do not alter a game renderer until a compatible runtime is integrated.

Not integrated:
- PRoot or another tested Linux process-supervision/namespace execution path.
- Wine / Windows API compatibility.
- A tested Android Bionic-to-guest graphics bridge.
- DXVK, WineD3D or another Direct3D translation backend.
- Guest XInput/DirectInput injection.
- Guest audio bridge, cutscene playback, save integration, game launch and sustained-gameplay tuning.

## Reference hardware

Redmi Note 14 Pro 5G (device identifier Xiaomi 24090RA29I, Mali-G615 MC2, Android 16, Vulkan 1.3.247). Android surface presentation and a native 3D draw have been validated on this device. Its driver does not satisfy SiwaDroid's DXVK 3.x precheck. Alternative backends remain untested.

## Runtime architecture

See [docs/RUNTIME_ARCHITECTURE.md](docs/RUNTIME_ARCHITECTURE.md) for the execution boundaries, Android Bionic versus glibc separation, graphics-backend plan, component-install contract and playable-beta acceptance criteria.

The machine-readable component state is in [runtime/components.json](runtime/components.json). Third-party runtime and build-library notices are in [docs/THIRD_PARTY_NOTICES.md](docs/THIRD_PARTY_NOTICES.md). See [docs/IMPLEMENTATION_CHECKLIST.md](docs/IMPLEMENTATION_CHECKLIST.md) for completed work and the remaining CI/device/game acceptance tests.

## Build and validation

GitHub Actions runs JVM tests, compiles the Android app/native renderer, compiles and validates shaders, verifies both the Vulkan host library and Zstandard JNI library in each configured ABI, and uploads the signed APK. CI success proves compilation and packaging—not runtime execution, game compatibility or sustained performance.

Only original code and properly licensed dependencies/assets belong in this repository. Do not commit commercial game files, cracks, DRM-bypass components or unlicensed third-party binaries.

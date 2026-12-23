# SiwaDroid

SiwaDroid is an experimental Android app for running Windows software through an integrated compatibility engine. The current full-runtime build is a SiwaDroid-modified distribution of the upstream Winlator Android app, pinned to a specific source commit; it is **not** a new Windows compatibility runtime implemented from scratch. SiwaDroid-specific work includes its app identity, build pipeline, Origins profile, launcher integration and device-targeted configuration. It is not a traditional full-system PC emulator.

## Earlier prototype milestone (0.9.0-beta.2)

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

## Current playable-engine integration

The repository now includes a reproducible build path for the full Android runtime engine from Winlator source, pinned to commit `94a5a4ee02a775705d421fa45f05110baf4bcf0d`. The patcher brands the app as SiwaDroid and creates a low-resolution Assassin's Creed Origins profile. On Mali devices the upstream GPU policy selects Vortek for Vulkan, Gladio for OpenGL and DXVK 2.4.1 for the Direct3D 11 path. The game shortcut expects a user-owned installation at `Download/Assassin's Creed Origins/ACOrigins.exe`.

The runtime workflow `.github/workflows/playable-runtime.yml` builds an ARM64 APK from the pinned source and verifies package identity, signature, ZIP alignment, native renderers, Java-side Vortek/X11 socket paths, runtime assets and SiwaDroid launcher resources. Full engine build [#34](https://github.com/thatmallucommiee/Project-Siwadroid/actions/runs/51320320944) passed on commit `9e70b163`. The uploaded artifact is 156,956,719 bytes (SHA-256 `3be8d808d24b7d0521c6becc54ef81c97e4b5b6aa3cdd611ad800668250f9d17`). This proves compile, signature and packaging only; Origins has not been tested on the phone.

See [docs/PLAYABLE_ENGINE.md](docs/PLAYABLE_ENGINE.md) for the architecture, installation layout, source pin and acceptance criteria. See [docs/IMPLEMENTATION_CHECKLIST.md](docs/IMPLEMENTATION_CHECKLIST.md) for the completed engineering work and outstanding device/game tests.

## Reference hardware

POCO X7 5G (MediaTek Dimensity 7300-Ultra, Mali-G615 MC2, 8 GB RAM, Android 16). The integrated engine is ARM64-only and selects Vortek 3.0 + Gladio 1.2 + DXVK 2.4.1 for this non-Adreno GPU. The guest graphics path has not yet been tested on the phone.

## Runtime architecture

See [docs/RUNTIME_ARCHITECTURE.md](docs/RUNTIME_ARCHITECTURE.md) for the execution boundaries, Android Bionic versus glibc separation, graphics-backend plan, component-install contract and playable-beta acceptance criteria.

The machine-readable component state is in [runtime/components.json](runtime/components.json). Third-party runtime and build-library notices are in [docs/THIRD_PARTY_NOTICES.md](docs/THIRD_PARTY_NOTICES.md). See [docs/IMPLEMENTATION_CHECKLIST.md](docs/IMPLEMENTATION_CHECKLIST.md) for completed work and the remaining CI/device/game acceptance tests.

## Build and validation

GitHub Actions runs JVM tests, compiles the Android app/native renderer, compiles and validates shaders, verifies both the Vulkan host library and Zstandard JNI library in each configured ABI, and uploads the signed APK. CI success proves compilation and packaging—not runtime execution, game compatibility or sustained performance.

Only original code and properly licensed dependencies/assets belong in this repository. Do not commit commercial game files, cracks, DRM-bypass components or unlicensed third-party binaries.

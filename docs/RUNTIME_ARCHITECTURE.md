# SiwaDroid runtime architecture

## Purpose

SiwaDroid is an Android-native host and Windows-application compatibility project. It is not a full-system PC emulator and it is not a native Android recompilation of Assassin's Creed Origins.

The current application contains:
- Android host profiling and Vulkan diagnostics.
- A native Vulkan surface and 3D draw validation path.
- Contextual touch-control layout UI, a virtual joystick view, and an Android gamepad input mapper.
- SAF-based game-folder discovery.
- Runtime component presence checks.
- A pinned, checksum-verified ARM64 bootstrap installer for a Linux/glibc rootfs and Box64 0.4.4, with staged activation and rollback.

It does **not** currently contain a working x86-64 Windows execution runtime.

## Base runtime bootstrap milestone

The Library page now offers an explicit, user-triggered base-runtime install/repair action. It downloads three assets from the fixed Winlator app commit `94a5a4ee02a775705d421fa45f05110baf4bcf0d`:

- `rootfs.tzst` (65,254,618 bytes; Git blob SHA-1 `3276da2f280707ccfded5dd76181e7bf7a53ec6e`).
- `box64/box64-0.4.4.tzst` (4,540,371 bytes; Git blob SHA-1 `c505bc89a765f1e259491730f3064772bfb5e00f`).
- `box64/default.box64rc` (3,417 bytes; Git blob SHA-1 `bd2921537d127b868a2f4ba9c078ede02f7c3182`).

The installer is ARM64-only, requires HTTPS, checks exact sizes and Git object hashes before extraction, limits archive size and entry count, blocks lexical path traversal and out-of-root symlink targets, strips special permission bits, validates a Linux shell and a 64-bit little-endian ARM64 Box64 ELF, stages the install privately, and activates it with a backup/rollback path. Its JVM tests and APK build pass in GitHub Actions. This is a code/CI result, not a successful extraction or process-execution test on a phone.

This base bundle does **not** install PRoot/process supervision, Wine, a Bionic-to-glibc graphics bridge, a Direct3D backend, a guest audio bridge, or guest input injection. The game remains non-launchable until those stages have been implemented and tested.

## Execution layers and boundaries

The target execution pipeline is:

1. Android app and Android Bionic host.
2. App-private Linux userspace/root filesystem, including a compatible glibc environment.
3. ARM64-hosted x86-64 Linux userspace translation (Box64).
4. x86-64 Wine runtime and Windows API compatibility.
5. Game process and its dependencies.
6. A supported graphics path for Direct3D 11, plus Android audio and input bridges.

Box64 translates x86-64 Linux userspace programs to the host architecture. It is not, by itself, a Windows loader. Wine provides Windows API compatibility within the Linux userspace. Do not try to launch a Windows executable by calling Box64 directly without the Wine/runtime setup.

### Android Bionic versus Linux glibc

The Android app and Android vendor libraries use Android's Bionic environment. A conventional glibc rootfs is a separate userspace. A Box64/Wine process inside that rootfs cannot be assumed to load Android's Bionic Vulkan driver as if it were an ordinary glibc library.

A graphics bridge or a purpose-built integration layer is required. The currently working Vulkan renderer is compiled as an Android native library and validates Android surface presentation; it is not that bridge and is not callable as a Wine Vulkan ICD.

Any Vulkan, OpenGL or native-window bridge must be designed and tested explicitly. Never copy Android system driver libraries into the Linux rootfs and assume they will load.

## Graphics backend strategy

The Redmi Note 14 Pro 5G reports Mali-G615 MC2 and Vulkan 1.3.247. The device does not satisfy the current SiwaDroid DXVK 3.x precheck.

Backend candidates to evaluate independently:
- DXVK versions with requirements compatible with the device's advertised Vulkan feature set.
- WineD3D as an OpenGL-based fallback, provided a usable OpenGL driver path is available.
- Other translation/bridge options only after their Android and Mali requirements are verified.

No backend is currently integrated into the game-launch path. A listed candidate is not a compatibility claim. All backend binaries and source must be pinned, verified, and accompanied by their licences/notices before redistribution.

## Input contract

The app currently normalises touch and Android controller input through `GameInputBridge`:
- Actions have press/release state.
- Axes are clamped to -1..1.
- The virtual movement/camera sticks emit normalised axes.
- Android gamepad keys, sticks and triggers are mapped.

The bridge currently ends inside the Android app. A future runtime adapter must translate these events to a tested guest input mechanism (for example, XInput/DirectInput-compatible event injection). The current app does not inject input into a Windows process.

## Game data

The app uses Android's Storage Access Framework to let the user select a game folder and scan for `ACOrigins.exe`. It does not distribute the game, remove DRM, bypass Ubisoft authentication, or make the executable launchable.

Executable discovery is not an installation-integrity check. A future importer must validate the required game files, preserve user permissions, handle split/large files, and report missing dependencies.

## Component install contract

The app-private runtime root is:

`files/siwadroid/runtime/`

Each component must be:
- Downloaded from a pinned, trusted upstream release or built from pinned source.
- Accompanied by a version, source commit/tag, architecture, licence, and checksum.
- Installed into a temporary staging directory.
- Verified before activation.
- Activated atomically only after extraction and validation succeed.
- Rollback-capable if activation or a first-run health check fails.

Do not install third-party runtime payloads directly into the APK without checking size, redistribution rights, architecture and upgrade strategy. Do not use mutable `latest` URLs for reproducible runtime builds. The current installer downloads the base assets on explicit user action; it does not bundle them in the APK. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Upstream references and licensing

- Winlator Android project: https://github.com/brunodev85/winlator
- Winlator Android app source: https://github.com/brunodev85/winlator-app
- Box64: https://github.com/ptitSeb/box64
- Wine: https://gitlab.winehq.org/wine/wine
- DXVK: https://github.com/doitsujin/dxvk

The Winlator projects are published under LGPL-2.1. Box64 is MIT-licensed. Wine, DXVK, Mesa, WineD3D and each bundled dependency have their own licence terms. Any copied, modified or redistributed components require the applicable notices, source offer/source publication obligations, and a component-by-component licence review. Do not assume one repository's licence covers all its submodules or runtime payloads.

## Definition of a playable beta

SiwaDroid may be called a playable Origins beta only after a real user-owned installation:
1. Launches through the integrated runtime without DRM/authentication bypass.
2. Reaches the title menu.
3. Starts and loads gameplay.
4. Receives touch and physical-controller input through the guest adapter.
5. Produces stable game audio and video/cutscenes.
6. Creates and reloads a save.
7. Runs a sustained session without fatal crashes or uncontrolled thermal/memory failure on the reference device.

CI compilation, component file presence, Vulkan diagnostics, and the 3D test cube are not substitutes for those tests.

# SiwaDroid runtime architecture

## Purpose

SiwaDroid is an Android-native host and Windows-application compatibility project. It is not a full-system PC emulator and it is not a native Android recompilation of Assassin's Creed Origins.

The earlier 0.9.0 prototype contains:
- Android host profiling and Vulkan diagnostics.
- A native Vulkan surface and 3D draw validation path.
- Contextual touch-control layout UI, virtual joysticks and an Android gamepad input mapper.
- SAF-based game-folder discovery.
- A pinned, checksum-verified ARM64 rootfs/Box64 bootstrap installer.

The repository now also contains a reproducible patcher and CI workflow that build the full pinned Winlator Android compatibility engine as a SiwaDroid app. The actual engine APK is still pending a clean build and device validation; see [PLAYABLE_ENGINE.md](PLAYABLE_ENGINE.md).

## Base runtime bootstrap milestone

The Library page now offers an explicit, user-triggered base-runtime install/repair action. It downloads three assets from the fixed Winlator app commit `94a5a4ee02a775705d421fa45f05110baf4bcf0d`:

- `rootfs.tzst` (65,254,618 bytes; Git blob SHA-1 `3276da2f280707ccfded5dd76181e7bf7a53ec6e`).
- `box64/box64-0.4.4.tzst` (4,540,371 bytes; Git blob SHA-1 `c505bc89a765f1e259491730f3064772bfb5e00f`).
- `box64/default.box64rc` (3,417 bytes; Git blob SHA-1 `bd2921537d127b868a2f4ba9c078ede02f7c3182`).

The installer is ARM64-only, requires HTTPS, checks exact sizes and Git object hashes before extraction, limits archive size and entry count, blocks lexical path traversal and out-of-root symlink targets, strips special permission bits, validates a Linux shell and a 64-bit little-endian ARM64 Box64 ELF, stages the install privately, and activates it with a backup/rollback path. Its JVM tests and APK build pass in GitHub Actions. This is a code/CI result, not a successful extraction or process-execution test on a phone.

This earlier bootstrap bundle does **not** create a runnable Windows guest. The complete engine integration now uses the upstream Android process launcher and Box64/Wine components; it does not require a separate PRoot layer. The game remains unverified until the full engine build and device/game acceptance tests pass.

## Execution layers and boundaries

The integrated engine pipeline is:

1. Android application host and its Bionic process environment.
2. App-private Linux/glibc root filesystem containing the game-side runtime and Wine.
3. The ARM64 Box64 executable, launched and supervised as an Android child process, translates x86-64 Linux userspace instructions.
4. Wine provides the Windows API layer for the x86-64 game process.
5. The upstream X server, Vortek Vulkan IPC bridge, Gladio OpenGL renderer and Android-backed audio/input components connect the guest session to Android.
6. DXVK translates Direct3D 11 calls to Vulkan where the selected game and device support it.

Box64 translates x86-64 Linux userspace programs; it is not a Windows loader on its own. Wine must be invoked through the Box64/runtime launch path. The Winlator engine uses Android's process API and its app-private rootfs; a separate PRoot dependency is not part of this chosen execution path.

### Android Bionic versus Linux glibc

The Android host and vendor Vulkan driver use Bionic, while the game-side Linux libraries use glibc. They cannot be mixed by copying Android driver libraries into the rootfs. The selected upstream solution is Vortek: the Android native Vortek renderer exposes a Unix-socket IPC path to the X server and mediates Vulkan work against the Android driver. This is a real graphics bridge, unlike the old diagnostic cube renderer. It still needs a Vulkan-device creation and D3D11 sample test on the actual Mali phone.

## Graphics backend strategy

The Redmi Note 14 Pro 5G reports Mali-G615 MC2 and Vulkan 1.3.247. The device does not satisfy the current SiwaDroid DXVK 3.x precheck.

Selected upstream path for the ARM64 runtime build:
- Vortek 3.0 for Android Vulkan IPC.
- DXVK 2.4.1 as the upstream Vulkan 1.3 Direct3D 11 wrapper.
- Gladio 1.2 as the upstream OpenGL renderer/fallback.

The pinned upstream engine build packages these components. Packaging is not a device-compatibility claim; the Vulkan bridge and D3D11 path still require on-device tests. All source and payloads remain subject to the notices in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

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

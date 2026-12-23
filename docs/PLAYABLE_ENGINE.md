# SiwaDroid playable engine integration

## Pinned engine

The playable-runtime build is based on the Android application source from:

- Repository: https://github.com/brunodev85/winlator-app
- Exact source commit: `94a5a4ee02a775705d421fa45f05110baf4bcf0d`
- Upstream source licence: GNU LGPL 2.1 (see `licenses/WINLATOR-LGPL-2.1.txt`).

SiwaDroid does not reimplement the Windows compatibility runtime from scratch. The pinned upstream engine provides the Android X server, Box64 0.4.4, Wine 10.10 glibc rootfs, Vortek Vulkan bridge, Gladio OpenGL renderer, audio/input plumbing and Direct3D wrapper manager. The repository stores a deterministic patch script and CI workflow that apply SiwaDroid's package identity and game profile to that exact source revision.

The build is ARM64-only. The earlier prototype's multi-ABI APK was a host diagnostic prototype; it did not provide the Windows runtime for 32-bit ARM or x86-64 Android hosts.

## Mali / Dimensity graphics choice

The source's automatic GPU policy selects Vortek for non-Adreno devices and Turnip for Adreno. On the reference Mali-G615 MC2 phone, the Origins profile therefore selects:

- Vulkan bridge: Vortek 3.0.
- OpenGL path: Gladio 1.2 as the upstream default.
- D3D11 wrapper: DXVK, with upstream DXVK 2.4.1 for the Vulkan 1.3 driver path.
- Box64 preset: PERFORMANCE.
- Initial guest desktop target: 960×540.

Vortek is not the Android native cube renderer from the earlier prototype. It is an upstream guest-rendering bridge that communicates between the Wine/X server and the Android Vulkan driver. Its presence in the APK only proves that it was packaged; it does not establish that a Vulkan device can be created successfully from the game process on this phone.

## Origins profile

On first startup, once the upstream rootfs installer has completed, the patched Containers page creates a container named **SiwaDroid - Assassin's Creed Origins** if no container exists. It creates a desktop shortcut that expects the executable at:

`D:\Assassin's Creed Origins\ACOrigins.exe`

The upstream Downloads drive mapping makes that folder correspond to:

`/storage/emulated/0/Download/Assassin's Creed Origins/ACOrigins.exe`

Place the complete, legally licensed game installation there, preserving the original directory layout. Then open the SiwaDroid container and run the Assassin's Creed Origins shortcut. The game itself is not included in the APK. Ubisoft Connect / game authentication must remain genuine; this integration does not bypass DRM or entitlement checks.

The initial profile is only a launch configuration. It does not prove that game dependencies, Ubisoft Connect, the game renderer, video playback, saves or sustained performance work on the phone.

## Build and validation

`.github/workflows/playable-runtime.yml` performs these steps:

1. Clones the exact upstream source commit.
2. Runs `tools/prepare_siwadroid_runtime.py` to patch the Android package ID to `com.siwadroid`, install signing configuration, brand the app and create the low-resolution Origins profile.
3. Builds the upstream ARM64 Android application and native renderers.
4. Checks package identity and required runtime assets / native libraries.
5. Uploads the resulting SiwaDroid APK artifact.

A successful workflow is a source integration and packaging result only. It does not execute the runtime on the target phone.

## Playable acceptance criteria

Do not mark the game playable until all of these have passed on the reference device with a user-owned installation:

- Rootfs completes first-run setup and Wine prefix creation.
- Box64 launches a 64-bit Linux test process and Wine launches a Windows console and GUI test program.
- Vortek creates a Vulkan device from the guest process on Mali-G615.
- A D3D11 sample renders through DXVK without device loss.
- Origins reaches its title menu, completes authentication and enters gameplay.
- Touch/controller input, game audio and cutscenes work.
- A save can be created and loaded.
- A sustained play session does not end in fatal crash, thermal shutdown or uncontrolled memory exhaustion.

Assassin's Creed Origins is a demanding PC game. A successful launcher build is not evidence that this phone can sustain playable frame rates. Performance tuning must be based on measured in-game frame time, memory use and thermal behavior, not invented FPS targets.

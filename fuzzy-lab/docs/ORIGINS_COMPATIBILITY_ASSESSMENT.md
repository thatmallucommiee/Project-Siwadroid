# Assassin's Creed Origins — Fuzzy-Style Compatibility Assessment

## PC target requirements

The current Steam store listing states that the PC game requires a 64-bit processor
and operating system, Windows 10 64-bit, DirectX 11, and at least 6 GB RAM. Its
minimum GPU examples are a GeForce GTX 660 or Radeon R9 270 with Shader Model 5.0
or better. Ubisoft's own support page lists similar 64-bit Windows, CPU, memory,
GPU and storage requirements.

These are PC compatibility requirements, not Android performance estimates.
The POCO X7's 8 GB system memory is shared by Android, applications and GPU use; it
cannot be compared directly to a PC's 6 GB RAM plus a discrete GPU's VRAM.
Neither the published system requirements nor this lab has established an Origins
CPU instruction-extension list (for example AVX/AVX2); that requires inspection of
the actual executable and must not be guessed.

Sources:
- Steam: https://store.steampowered.com/app/582160/assassins_creed_origins/
- Ubisoft: https://www.ubisoft.com/en-gb/help/assassins-creed-origins/article/system-requirements-of-assassins-creed-origins/000064383

## What Fuzzy demonstrates

The inspected Fuzzy APK packages ARM64 native game-engine code, Android NDK
integration and Vulkan-facing functionality. That makes it an example of a
game-specific native Android port architecture. It is not a general x86-64 Windows
executable loader or a Direct3D 11 compatibility layer.

The Fuzzy evidence does not establish that its engine can load arbitrary games,
that its renderer is a drop-in D3D11 translator, or that its CPU runtime can execute
unmodified Windows binaries. No such universal CPU/API compatibility path was
identified in the package analysis.

## Origins compatibility gap

The retail PC build is a 64-bit Windows/DirectX 11 title. To run it as a native
Android application in the Fuzzy style, at least one of the following major paths
would be needed:

1. **Vendor-supported native engine port:** an ARM64 Android build of the relevant
   Anvil engine version and game-specific integration, with a Vulkan backend,
   Android input/audio/filesystem/lifecycle integration, and legal access to the
   required engine source and build pipeline.
2. **Clean-room engine/runtime recreation:** independently implement the required
   engine behavior, game-specific resource loaders, renderer, animation, physics,
   gameplay, scripting, audio and platform services. This is a large engine
   reimplementation, not an APK wrapper.
3. **Windows compatibility architecture:** translate x86-64 execution and implement
   Windows APIs, then translate D3D11 to Vulkan. This is explicitly outside this
   native Fuzzy-style lab's scope and does not become native execution merely
   because Vulkan presents the final frame.

A Vulkan instance/swapchain clear test only proves that Android Vulkan can acquire
a surface and present a simple image. It says nothing about Anvil engine
compatibility, D3D11 feature coverage, shader translation, Ubisoft asset parsing,
DRM/authentication or playable gameplay.

## Hardware implications

The target POCO X7 uses ARM64 and Mali-G615 MC2. The Fuzzy developer's public notes
advise Mali users to use the system Vulkan driver rather than Adreno-oriented
custom drivers, and report a Mali startup crash fixed by not requesting unused
sparse-binding, geometry-shader and tessellation-shader features. These are
useful design constraints, not proof of performance on this device.

The lab therefore:
- enumerates and reports the actual Vulkan device and API level at runtime;
- queries optional Vulkan capabilities without assuming them;
- requests no unused sparse/geometry/tessellation features;
- logs device-local memory heaps without treating them as dedicated VRAM;
- includes an explicit bounded memory/streaming policy in portable code.

## Current conclusion

The Fuzzy architecture is technically useful as a model for native Android
platform integration and a Vulkan renderer, but **it does not provide a shortcut
to running the original AC Origins Windows executable**. A Fuzzy-style native
Origins port is only viable with a lawful native Anvil engine route or a full
clean-room reimplementation. Neither has been demonstrated in this experiment.

No Origins executable has been loaded, no Origins resource has been rendered by
this lab, and no game FPS result exists.

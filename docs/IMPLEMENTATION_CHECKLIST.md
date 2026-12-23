# SiwaDroid implementation checklist

Last updated: 2026-12-23

This checklist distinguishes source/CI work from device-level runtime validation. A checked item means the corresponding repository state or CI evidence has been inspected; it does not imply that the Windows game runs.

## Android host and diagnostics

- [x] Home, Library, Controls, Settings and Device pages.
- [x] Android device, ABI, memory and Vulkan diagnostics.
- [x] Native Vulkan surface presentation and 3D draw test.
- [x] Game-folder picker and bounded discovery of a user-provided `ACOrigins.exe`.
- [x] Touch movement/camera controls and contextual action layouts.
- [x] Android USB/Bluetooth controller event mapping into the app input contract.
- [x] Wire the upstream Android touch/gamepad controls into the X server / Windows guest input path.
- [ ] Verify those controls in actual Origins gameplay on the reference phone.

## Base Linux and Box64 bootstrap

- [x] Pin Winlator app source to commit `94a5a4ee02a775705d421fa45f05110baf4bcf0d`.
- [x] Pin rootfs, Box64 0.4.4 and Box64 configuration by exact file size and Git blob SHA-1.
- [x] Add Commons Compress and zstd-jni dependencies.
- [x] Add explicit ARM64-only install guard.
- [x] Add HTTPS download, partial-file cleanup and checksum validation.
- [x] Add bounded tar/Zstandard extraction, path checks, symlink and hardlink handling, and permission-bit sanitization.
- [x] Add staging directory, previous-runtime backup and activation rollback path.
- [x] Preserve existing `/home` user data and `/opt/installed-wine` payloads during a base-rootfs repair; unit-test copy and path-containment behavior.
- [x] Wire an explicit Library-page install/repair action with progress reporting.
- [x] Pass JVM tests for the latest installer code and complete CI run #119.
- [ ] Validate the exact rootfs/Box64 extraction and first process launch on an ARM64 Android device.
- [ ] Add a glibc shell smoke test and execute an x86-64 Linux test program through Box64.
- [ ] Validate update/repair preserves user home and an installed Wine payload on-device.
- [ ] Add appropriate Box64/Box86 or native-execution runtime paths for non-ARM64 Android host ABIs; the current pinned bootstrap is ARM64-only.

## Windows execution and device integration

- [x] Use the upstream Android process launcher and Box64 execution path; a separate PRoot layer is not part of this engine.
- [x] Integrate the upstream Wine runtime and Windows API launch path.
- [x] Integrate Vortek Vulkan and Gladio OpenGL guest-renderer bridges.
- [x] Integrate the upstream DXVK 2.4.1 Direct3D 11 wrapper.
- [x] Integrate upstream ALSA/PulseAudio audio plumbing.
- [x] Integrate upstream touch/gamepad input controls.
- [ ] Verify a guest Linux shell and Windows console/GUI smoke test on the phone.
- [ ] Verify Vortek creates a Vulkan device on Mali-G615 and a D3D11 sample renders through DXVK.
- [ ] Measure audio latency/underruns and verify guest input, focus, suspend/resume and cleanup during gameplay.

## Full compatibility-engine integration

- [x] Pin upstream Winlator Android engine source to commit `94a5a4ee02a775705d421fa45f05110baf4bcf0d`.
- [x] Add reproducible patch script for SiwaDroid package identity and signing.
- [x] Configure Mali default graphics path to upstream Vortek + Gladio and DXVK wrapper.
- [x] Generate the first-run Origins container, Origins shortcut and official Ubisoft Connect installer shortcut.
- [x] Limit automatic navigation to the new Origins shortcut page to first-time profile setup; preserve later user navigation.
- [x] Repair Origins shortcuts and open the Shortcuts page when a matching profile already exists.
- [x] Add an ARM64 CI workflow that clones, patches and builds the full engine.
- [x] Pass full engine build and runtime-asset verification in CI run #34 (commit `9e70b163`): package ID, v2 signature, ZIP alignment, ARM64 native libraries, Java IPC socket paths, Box64/rootfs/DXVK assets and adaptive launcher branding.
- [ ] Install the full-engine APK on the POCO X7 5G and complete first-launch setup.
- [ ] Verify rootfs first-run patching and Wine-prefix initialization.
- [ ] Verify Box64 + Wine by running a Windows smoke-test application.
- [ ] Verify Vortek creates an Android Vulkan device on Mali-G615.
- [ ] Verify DXVK with a D3D11 sample, then Origins.
- [ ] Verify game input, audio, cutscenes, saves, stability and sustained performance.

## Assassin's Creed Origins acceptance

- [ ] Validate a user-owned licensed game installation and required files.
- [ ] Launch `ACOrigins.exe` through the integrated Wine/Box64 runtime without DRM bypass.
- [ ] Reach the title menu.
- [ ] Load gameplay and verify graphics, controls and sound.
- [ ] Verify save creation and reload.
- [ ] Complete a sustained session without fatal crashes, uncontrolled memory growth or thermal shutdown.

## Release and legal checks

- [x] Document the execution architecture and current non-launchable status.
- [x] Add third-party licence texts/notices for the Winlator app source, Box64, Commons Compress and zstd-jni/Zstandard.
- [ ] Audit package-level licences/notices inside the Linux rootfs before mirroring or redistributing that payload.
- [x] CI run #89 passed JVM tests, APK compilation, and native-library checks for `arm64-v8a`, `armeabi-v7a` and `x86_64`.
- [x] CI run #119 passed JVM tests, APK compilation, and checks for both `libsiwadroid_vulkan.so` and `libzstd-jni-1.5.6-10.so` in all three APK ABIs.
- [x] Build app version `0.9.0-beta.2` with versionCode `10`.
- [x] Build and sign the integrated ARM64 engine APK; CI run #36 passed package identity, v2 signing, native library, runtime asset, socket-path and ZIP-alignment checks. Artifact ID `17658800201`; ZIP SHA-256 `4602091a996f04fd1ce6f4672ad385f72b1e83073c3f2b498bb17bc836e999c2`.
- [ ] Install and smoke-test the latest APK on the reference Android device.

## Current status

The project has an earlier Android prototype and a reproducible, CI-verified ARM64 integration of the pinned upstream Winlator/Vortek engine. Latest full-engine build #34 passed compilation, signature, alignment and packaging checks; its artifact has been downloaded and integrity-checked. The Origins and Ubisoft Connect shortcuts are generated, and the first-run navigation fix is included. The engine is not yet tested on the POCO X7 5G and is not a playable Origins port. Keep every device/game acceptance item open until runtime setup, guest graphics and the game itself have been executed and tested on the phone.

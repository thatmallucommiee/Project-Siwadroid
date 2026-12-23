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
- [ ] Deliver touch/controller events to a real Windows guest input API.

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

- [ ] Integrate and validate a Linux process supervisor / PRoot-compatible execution bridge.
- [ ] Integrate Wine and run console plus GUI smoke tests.
- [ ] Implement a tested Android Bionic-to-guest graphics bridge.
- [ ] Select and integrate a Direct3D 11 backend that works on the target Mali device.
- [ ] Validate a D3D11 sample/conformance test from the Wine process.
- [ ] Implement guest audio output and measure latency/underruns.
- [ ] Implement guest XInput/DirectInput-compatible input injection.
- [ ] Verify input, audio, focus, suspend/resume and cleanup during a running guest process.

## Full compatibility-engine integration

- [x] Pin upstream Winlator Android engine source to commit `94a5a4ee02a775705d421fa45f05110baf4bcf0d`.
- [x] Add reproducible patch script for SiwaDroid package identity and signing.
- [x] Configure Mali default graphics path to upstream Vortek + Gladio and DXVK wrapper.
- [x] Generate first-run Origins container and a desktop shortcut targeting the user-provided game installation.
- [x] Add an ARM64 CI workflow that clones, patches and builds the full engine.
- [ ] Pass the full upstream engine build and required runtime-asset verification.
- [ ] Install the full-engine APK on the Redmi Note 14 Pro 5G.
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
- [ ] Install and smoke-test the latest APK on the reference Android device.

## Current status

The project has an earlier Android prototype and a new reproducible integration path for the full upstream Winlator/Vortek engine. The engine APK is currently being built in CI; it is not yet a device-tested or playable Origins port. Keep the gameplay acceptance items open until the game itself has been launched and tested on the reference phone.

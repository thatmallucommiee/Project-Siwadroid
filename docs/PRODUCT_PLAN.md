# SiwaDroid product plan

## Product definition

SiwaDroid is a single-game Android APK for Assassin's Creed Origins. It should behave like a mobile game launcher and runtime, not a general-purpose Windows compatibility desktop.

The mandatory execution requirement is native ARM64 Android gameplay: no Winlator, Wine, Box64, Proton, FEX, QEMU, Windows compatibility layer or remote streaming. The alpha.5 compatibility build is legacy research only and is not the implementation base.

The intended interaction is:

1. Open SiwaDroid.
2. Detect or select the user's Origins installation.
3. Validate the installation location and required files.
4. Tap **Play**.
5. Enter full-screen landscape gameplay with a SiwaDroid touch overlay.
6. Open a small in-game overlay for controls, graphics, frame pacing and diagnostics.

There should be no visible generic desktop, general container manager, unrelated installer shortcut or broad Windows-app library.

## Technical boundary

Origins is a Windows PC game built on Ubisoft's proprietary AnvilNext 2.0 engine. No public engine source or official Android porting SDK has been identified. A native port therefore requires an independent clean-room engine/runtime implementation, native ARM64 gameplay systems and a validated asset pipeline. It is not possible to make the Windows executable native by changing its launcher or graphics backend.

The proposed architecture is in docs/NATIVE_ANDROID_PORT_ARCHITECTURE.md. It uses Kotlin for Android platform integration, C++20/NDK for the engine, Vulkan for Mali rendering, JNI at the app/engine boundary, and separate offline asset research/conversion tools. All game behavior must execute as native code.

The app must not ship game files or bypass DRM, account authentication or ownership checks.

## Starting point and known defects

- The full-engine CI workflow builds a separately checked-out engine source tree. The previous repository-local dashboard was not the application installed in the full-engine test.
- The current profile is Origins-specific and targets 960×540 on the ARM64 Mali device.
- The first device test opened the compatibility app, but launching an installer shortcut crashed before Windows code executed.
- The crash was traced to `FileUtils.getDirname()`: a basename-only executable path produced index `-1`, then `substring(0, -1)`.
- The old profile generator also created an unrelated installer shortcut. It is removed; previously created copies are deleted when the profile is refreshed.
- The user's reported game folder is `Download/ACOrigins/Assassins Creed Origins`, not the older hard-coded path.

## Native architecture to build

- Kotlin Android shell and lifecycle/storage/input integration.
- C++20 Android NDK engine host and JNI boundary.
- Native Vulkan renderer targeting Mali-G615.
- Independent read-only Origins asset inventory, archive research, parsers and conversion tools.
- Native resource streaming, scene, animation, physics, audio, gameplay and save systems.
- Automated dependency checks that reject compatibility runtimes from the native APK.

The alpha.5 compatibility engine, Box64, Wine, Vortek/Gladio guest bridge and DXVK remain legacy research only. They are not native-port dependencies.

## What was removed

- Old generic dashboard `MainActivity` and its Home/Library/Controls/Settings/Device pages.
- Standalone Vulkan cube/test renderer and its shaders; it was not the guest-game renderer.
- Earlier partial rootfs/Box64 bootstrap installer and its tests; it duplicated only part of the full engine's installation path.
- Prototype-only ABI/runtime status classes and their app module.
- The Android CI workflow that built that obsolete prototype APK.
- The obsolete installer shortcut generator. The cleanup also removes that shortcut from an existing Origins profile.

## Implementation sequence

### Milestone 0 — Establish the native-only project boundary

- Keep alpha.5 as a clearly labelled legacy artifact.
- Create a clean Android/Kotlin + NDK/C++20 + Vulkan project independent of the old engine.
- Add a dependency/package scan that rejects Wine, Box64, Winlator, Proton, FEX, QEMU and a Linux rootfs.

**Exit gate:** native ARM64 APK builds without any Windows compatibility runtime.

### Milestone 1 — Native Vulkan platform and renderer

- Create the Android Vulkan surface, device and swapchain.
- Render clear, triangle, textured mesh and test scene.
- Add frame-time, CPU, memory and GPU telemetry where supported.
- Validate on Mali-G615.

**Exit gate:** repeatable native Vulkan test scene on the POCO X7.

### Milestone 2 — Origins asset format research

- Inventory the user's own game data and record hashes.
- Research archive/index/resource formats and compression using test fixtures.
- Implement parsers only for understood formats, with unit tests and malformed-file handling.
- Convert one mesh, texture and audio asset to documented intermediate formats.

**Exit gate:** one verified asset renders through SiwaDroid's native renderer.

### Milestone 3 — Native scene and animation

- Implement resource model, mesh/material import, skeletons and animation.
- Add transforms, camera, collision and small-world streaming.

**Exit gate:** a native animated character in a representative test scene.

### Milestone 4 — Gameplay reconstruction

- Reimplement character movement, traversal, combat/stealth primitives, NPC behavior, interactions and save/load.

**Exit gate:** coherent native playable vertical slice.

### Milestone 5 — Origins content expansion

- Expand asset coverage, world streaming, mission/progression/UI/audio systems and device optimization.

**Exit gate:** documented feature parity matrix; no unimplemented systems presented as complete.

### Milestone 6 — Release qualification

- Legal, performance, thermal, storage, input, audio and long-session acceptance on device.

**Exit gate:** only features that pass reproducible device tests are released.

### Legacy milestone — Compatibility prototype (not the target architecture)

### Milestone 1 — Stabilise the current engine hand-off

- Guard `getDirname()` when an executable path has no parent separator.
- Make Wine command construction omit the `/dir` argument when no directory exists.
- Generate only the Origins shortcut, using the user's reported game path.
- Increment the Android version code so the repaired APK can update the installed test build.
- Verify those patches in CI before asking for another phone test.

**Exit gate:** APK builds; source-level assertions prove both path guards are present; no installer shortcut is generated; an old installer shortcut is removed from the profile.

### Milestone 2 — Replace the visible launcher

- Add a SiwaDroid-owned single-game Activity as the launcher.
- Keep the compatibility engine's display/runtime Activity internal and launch it only after a successful profile and game-file check.
- Remove generic container, desktop, Windows shortcut and unrelated settings navigation from the normal user path.
- Provide explicit setup, missing-files and launch-failure states with useful logs.
- Keep a developer diagnostics route behind an intentional gesture or debug setting, not on the default screen.

**Exit gate:** installing the APK opens SiwaDroid's own Origins screen; Play starts the prepared game session without exposing a generic compatibility-app home screen.

### Milestone 3 — Game installation and launch contract

- Use Android's Storage Access Framework to select the existing game folder.
- Persist the folder permission and validate the executable plus required game data.
- Resolve the selected folder into a stable runtime-visible path; do not assume SAF URIs are directly usable as Wine paths.
- Pass an absolute executable path and working directory to the runtime.
- Keep logs for path resolution, process creation and exit status.

**Exit gate:** repeated launches work after force-stop/reboot and after the user moves or reselects the game folder.

### Milestone 4 — Mobile controls and input integration

- Reuse `GameInputBridge`, `AndroidController` and `VirtualJoystickView` as starting points.
- Connect their output to the compatibility engine's actual guest input channel; local Java callbacks alone are not sufficient.
- Add left movement stick, right camera stick and Origins-specific action buttons.
- Support dragging, scale, opacity, handedness and hide/show.
- Support Bluetooth/USB controllers and avoid double-delivery between physical and touch input.

**Exit gate:** every control is verified in gameplay, including press/release, camera axes, menus and focus loss.

### Milestone 5 — Graphics, telemetry and lifecycle

- Start at 960×540 with the current Mali-compatible Vortek/DXVK path.
- Only expose settings that are actually applied to the runtime.
- Measure FPS/frame time, memory pressure and thermal state. Do not label a guessed number as GPU utilisation.
- Add frame cap and resolution options only after verifying that they change the active guest session.
- Handle pause/resume, audio focus, rotation lock, process exit and crash recovery.

**Exit gate:** measured settings changes, reliable audio/input lifecycle and repeatable sessions without silent process loss.

### Milestone 6 — Origins acceptance and release

Test in this order on the POCO X7 5G:

1. First-run runtime/rootfs setup.
2. Guest Linux process through Box64.
3. Wine console and GUI smoke tests.
4. Vulkan device creation through Vortek on Mali-G615.
5. D3D11 sample through DXVK.
6. Origins launch to title menu.
7. Gameplay, touch, controller, audio, cutscenes and save/reload.
8. Sustained session with memory and thermal monitoring.

Do not call the project playable until the title, gameplay, input, sound, save/reload and sustained-session gates pass on the actual phone.

## Non-goals

- General-purpose Windows application launcher.
- Exposing a Linux desktop or container manager to the user.
- Bundling the commercial game.
- DRM/authentication bypass or cracked-game support.
- Claiming native Android performance or playability from CI packaging results.

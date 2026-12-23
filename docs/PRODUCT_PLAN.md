# SiwaDroid product plan

## Product definition

SiwaDroid is a single-game Android APK for Assassin's Creed Origins. It should behave like a mobile game launcher and runtime, not a general-purpose Windows compatibility desktop.

The intended interaction is:

1. Open SiwaDroid.
2. Detect or select the user's Origins installation.
3. Validate the installation location and required files.
4. Tap **Play**.
5. Enter full-screen landscape gameplay with a SiwaDroid touch overlay.
6. Open a small in-game overlay for controls, graphics, frame pacing and diagnostics.

There should be no visible generic desktop, general container manager, unrelated installer shortcut or broad Windows-app library.

## Technical boundary

Origins is a Windows PC game. A dedicated APK still needs a compatibility execution stack unless the game is independently ported/rebuilt for Android. The present experimental path uses an upstream Android compatibility engine containing Box64, Wine, graphics translation and guest audio/input components.

The intended product removes the upstream launcher and desktop from the user experience. It does not claim that the compatibility technology has been independently reimplemented. Replacing individual runtime components is a separate engineering decision requiring compatibility tests, not a branding exercise.

The app must not ship game files or bypass DRM, account authentication or ownership checks.

## Starting point and known defects

- The full-engine CI workflow builds a separately checked-out engine source tree. The previous repository-local dashboard was not the application installed in the full-engine test.
- The current profile is Origins-specific and targets 960×540 on the ARM64 Mali device.
- The first device test opened the compatibility app, but launching an installer shortcut crashed before Windows code executed.
- The crash was traced to `FileUtils.getDirname()`: a basename-only executable path produced index `-1`, then `substring(0, -1)`.
- The old profile generator also created an unrelated installer shortcut. It is removed; previously created copies are deleted when the profile is refreshed.
- The user's reported game folder is `Download/ACOrigins/Assassins Creed Origins`, not the older hard-coded path.

## What stays

- Pinned compatibility engine source and reproducible build workflow.
- Box64, Wine, Vortek, Gladio, DXVK, audio and guest-input components required by the Windows game.
- Origins profile creation and low-resolution initial configuration.
- SiwaDroid logo and adaptive icon resources.
- Reusable input bridge, Android controller mapper, virtual joystick view and SAF game-folder scanner under `android-shell/`.
- Third-party licences/notices and runtime component inventory.

## What was removed

- Old generic dashboard `MainActivity` and its Home/Library/Controls/Settings/Device pages.
- Standalone Vulkan cube/test renderer and its shaders; it was not the guest-game renderer.
- Earlier partial rootfs/Box64 bootstrap installer and its tests; it duplicated only part of the full engine's installation path.
- Prototype-only ABI/runtime status classes and their app module.
- The Android CI workflow that built that obsolete prototype APK.
- The obsolete installer shortcut generator. The cleanup also removes that shortcut from an existing Origins profile.

## Implementation sequence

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

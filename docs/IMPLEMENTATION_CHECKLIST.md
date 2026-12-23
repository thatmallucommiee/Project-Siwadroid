# SiwaDroid implementation checklist

Status labels describe repository/CI evidence only. Device items remain open until tested on the POCO X7 5G.

## Product and repository direction

- [x] Define SiwaDroid as a dedicated Assassin's Creed Origins Android APK.
- [x] Keep the pinned compatibility-engine build workflow.
- [x] Preserve canonical launcher artwork and legal notices.
- [x] Retain reusable touch, controller, game-input and SAF scanner primitives.
- [x] Remove the obsolete generic dashboard app module and its competing CI build.
- [x] Remove the standalone Vulkan cube test renderer and shaders.
- [x] Remove the incomplete duplicate rootfs/Box64 bootstrap installer.
- [ ] Replace the visible upstream app shell with the SiwaDroid-owned Origins-only interface.
- [ ] Keep runtime display/session activities internal to the Origins app flow.

## Launch stability

- [x] Trace the reported `StringIndexOutOfBoundsException` to `FileUtils.getDirname()`.
- [x] Add basename-only path handling and safe Wine command construction to the patcher.
- [x] Remove creation of the obsolete installer shortcut.
- [x] Delete an obsolete installer shortcut from an existing Origins profile when refreshed.
- [x] Point the generated game shortcut at the user-reported Downloads folder.
- [ ] Verify the new patch with a successful CI build.
- [ ] Retest install/update and direct game launch on the reference phone.

## Game installation

- [x] Keep bounded SAF executable discovery code.
- [ ] Add persistent SAF permission and robust required-file validation.
- [ ] Resolve SAF folder access to a stable runtime-visible path.
- [ ] Verify game data layout, file access and available storage before launch.
- [ ] Keep game content out of the APK and repository.

## Runtime and graphics

- [x] Pin the engine source commit.
- [x] Build ARM64 with Box64/Wine/Vortek/Gladio/DXVK/audio/input components.
- [x] Configure an initial 960×540 Origins profile.
- [ ] Complete first-run rootfs setup on device.
- [ ] Run a 64-bit Linux test process through Box64.
- [ ] Launch Wine console and GUI smoke applications.
- [ ] Create a Vortek Vulkan device on Mali-G615.
- [ ] Render a D3D11 sample through DXVK.
- [ ] Verify Origins reaches the title menu and gameplay.

## Mobile interaction and telemetry

- [x] Retain reusable virtual joystick and gamepad mapping primitives.
- [ ] Connect touch controls to the guest input pipeline.
- [ ] Add Origins movement, camera and action layouts.
- [ ] Add draggable controls, scale, opacity and handedness.
- [ ] Verify Bluetooth/USB controllers and input focus.
- [ ] Add measured FPS/frame-time, memory and thermal telemetry.
- [ ] Ensure all exposed graphics settings actually affect the runtime.
- [ ] Verify audio, pause/resume, rotation lock and crash recovery.

## Release acceptance

- [ ] Confirm game ownership/activation requirements are respected.
- [ ] Reach title menu with a user-owned game installation.
- [ ] Complete gameplay, touch, controller, audio and cutscene checks.
- [ ] Create and reload a save.
- [ ] Complete a sustained session without fatal crash, uncontrolled memory growth or thermal shutdown.
- [ ] Produce a documented release build only after all acceptance gates pass.

## Current status

The last previously verified full-engine artifact was build #36 (2026-12-23). It was compiled and package-verified but not tested on the phone. The first phone test subsequently exposed the executable-path crash described above. The source patch is now in the repository; it still needs a clean CI run, the dedicated front end, working game import/launch path, guest input integration and on-device acceptance testing.

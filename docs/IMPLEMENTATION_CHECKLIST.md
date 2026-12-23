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
- [x] Replace the visible upstream app shell with the SiwaDroid-owned Origins-only interface.
- [x] Keep the generic MainActivity internal and use it only for the touch-control editor.

## Launch stability

- [x] Trace the reported `StringIndexOutOfBoundsException` to `FileUtils.getDirname()`.
- [x] Add basename-only path handling and safe Wine command construction to the patcher.
- [x] Remove creation of the obsolete installer shortcut.
- [x] Delete an obsolete installer shortcut from an existing Origins profile when refreshed.
- [x] Point the generated game shortcut at the user-reported Downloads folder.
- [x] Add CI assertions for the fragment-free launcher branch, RootFS bootstrap, Origins profile and touch profile.
- [x] Confirm a successful alpha.5 CI build and verify its artifact digest.
- [ ] Retest install/update and direct game launch on the reference phone.

## Game installation

- [x] Keep bounded SAF executable discovery code.
- [x] Persist the SAF tree permission and resolve primary shared-storage paths.
- [x] Validate `ACOrigins.exe` and non-empty `DataPC*.forge` archives before enabling launch.
- [ ] Verify game data access and available-storage behavior on the reference phone.
- [ ] Keep game content out of the APK and repository.

## Runtime and graphics

- [x] Pin the engine source commit.
- [x] Build ARM64 with Box64/Wine/Vortek/Gladio/DXVK/audio/input components.
- [x] Configure an initial 960×540 Origins profile.
- [x] Connect the launcher to the upstream first-run RootFS installer/update path.
- [x] Create the named Origins container automatically after the pinned RootFS version is ready.
- [ ] Complete first-run rootfs setup on device.
- [ ] Run a 64-bit Linux test process through Box64.
- [ ] Launch Wine console and GUI smoke applications.
- [ ] Create a Vortek Vulkan device on Mali-G615.
- [ ] Render a D3D11 sample through DXVK.
- [ ] Verify Origins reaches the title menu and gameplay.

## Mobile interaction and telemetry

- [x] Retain reusable virtual joystick and gamepad mapping primitives.
- [x] Attach an Origins ControlsProfile to direct X-server game launches.
- [x] Generate Origins movement, camera and action controls.
- [x] Expose the upstream control editor for position/scale/opacity customization.
- [ ] Verify Bluetooth/USB controllers and input focus.
- [x] Enable the upstream full frame-rating HUD for FPS/GPU reporting.
- [ ] Measure memory and thermal behavior during a sustained device session.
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

The alpha.5 ARM64 artifact passed CI compilation, package identity, signing, alignment, runtime asset and launcher checks. The reported fragment-container crash is addressed by bypassing upstream fragment restoration only in launcher mode while retaining RootFS installation. The launcher creates the Origins container and touch profile, validates the executable and game archives, and launches directly into the X-server session. Android Back from the touch editor returns to the launcher. Device acceptance remains open: no POCO runtime, graphics, game boot, input, audio, save or sustained-session test has been performed.

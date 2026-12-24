# SiwaDroid — Final Playable APK Acceptance Checklist

**Release target:** Assassin's Creed Origins running locally through SiwaDroid's own ARM64 Android engine.
**Reference device:** POCO X7 5G, MediaTek Dimensity 7300-Ultra, Mali-G615 MC2, 8 GB RAM, Android 16.
**Hard runtime rule:** no Winlator, Wine, Box64, Proton, FEX, QEMU, Windows compatibility layer, Linux rootfs, or remote game streaming in the native execution path.

This is the release gate for any APK described as a complete, playable native port. A successful CI build, visible diagnostic screen, Vulkan clear, or small vertical slice does not satisfy it.

## Status rules

- [x] means repeatable evidence exists from the stated test.
- [~] means source code exists or CI compiles it, but the required device/content test has not passed. It does not count as release complete.
- [ ] means outstanding or not demonstrated.
- Every [x] must link to a test result, artifact hash, device log, capture, or documented manual test.
- A checkbox cannot be marked complete merely because a function exists, a file was committed, or a workflow passed compilation.
- A release candidate is rejected if any required item remains [ ] or [~].

## Current verified baseline

- [x] A native ARM64 Android/GameActivity application target exists.
- [x] GitHub Actions built and package-verified the ARM64 native prototype (run #150, commit aafab1919c669ddd9a40801c7604c611c028fc04).
- [x] The native-target CI scan rejects named compatibility-runtime dependencies in the app and native source trees.
- [x] Origins asset-reconnaissance Python tests run in CI.
- [x] The POCO X7 screenshot supplied during development shows the software-drawn SiwaDroid diagnostic surface instead of the previous black display.
- [~] A shader-driven Vulkan triangle pipeline is implemented in source (render pass, image views, framebuffers, embedded SPIR-V and draw call); the current CI build is pending and no triangle screenshot from the POCO X7 exists yet.
- [ ] A Vulkan triangle has been visibly demonstrated on the POCO X7, followed by a textured mesh and an Origins-derived asset renderer.

**Baseline conclusion:** the current APK is a native diagnostic prototype, not a playable Origins port. The diagnostic screenshot proves the fallback surface can draw; it does not prove 3D rendering or game functionality.

## Gate 0 — Project integrity, legal boundaries, and reproducible builds

- [ ] Keep the native implementation on its own branch and keep the legacy compatibility experiment isolated.
- [ ] Confirm the native APK has no executable dependency on Winlator, Wine, Box64, Proton, FEX, QEMU, a Windows executable, or a Linux root filesystem.
- [ ] Audit Gradle dependencies, CMake link inputs, native libraries, APK entries, startup code, and runtime process creation—not only text matches.
- [ ] Produce an SBOM and review every shipped third-party licence and notice.
- [ ] Confirm no Ubisoft game executable, proprietary source, private key, account credential, or commercial game asset is committed to the repository.
- [ ] Keep the user's game installation read-only; do not modify original archives or executable files.
- [ ] Confirm the user supplies and is entitled to use the game data. Do not implement DRM or account-authentication bypass.
- [ ] Verify the APK does not bundle copyrighted Origins content; provide a documented way to select the user's own game-data folder.
- [ ] Pin build tools and dependencies; make a clean build reproducible from a fresh checkout.
- [ ] Preserve native debug symbols and a way to collect tombstones/logs for release-candidate crashes.

**Gate 0 exit evidence:** dependency/SBOM report, clean build log, APK inspection report, licence review, and verified read-only game-data policy.

## Gate 1 — Origins data and asset pipeline

### 1A. Inventory and archive handling
- [ ] Identify supported Origins game builds and archive/index versions from user-supplied installation metadata.
- [ ] Inventory Forge, DATA, resource indexes, metadata, sound banks, and their dependencies without changing source data.
- [ ] Implement a version-aware parser for each supported archive/index structure; reject unknown versions rather than guessing.
- [ ] Validate offsets, lengths, counts, alignment, integer overflow, decompression sizes, and dependency references.
- [ ] Implement supported decompression only after identifying the exact codec and validating it with fixtures.
- [ ] Detect corruption and truncated payloads safely; malformed input must not crash the app or read outside a resource range.
- [ ] Build a test corpus identified by hashes and metadata; do not commit commercial game payloads.
- [ ] Record format confidence and unsupported types in an asset-support matrix.

### 1B. Required asset classes
- [ ] Static meshes: vertex attributes, index buffers, submeshes, coordinate system, scale, winding, and bounds.
- [ ] Skinned meshes: skin weights, joint indices, skeleton binding, and mesh partitions.
- [ ] Textures: dimensions, mipmaps, pixel formats, swizzles, colour space, normal maps, and compression.
- [ ] Materials: shader/material identifiers, parameters, texture slots, transparency, and render states.
- [ ] Skeletons: joint hierarchy, bind pose, inverse bind matrices, and animation references.
- [ ] Animations: clips, keyframes, interpolation, events, root motion, blending, and retargeting where required.
- [ ] Terrain/world data: heightfields, tiles/cells, layers, material maps, and world transforms.
- [ ] Vegetation/foliage and environment instances.
- [ ] Collision meshes and gameplay-relevant physical metadata.
- [ ] Audio: sound banks, dialogue, music, ambience, spatial metadata, and subtitle timing where available.
- [ ] UI/localisation resources and cinematic metadata required by the supported game build.

### 1C. Conversion and runtime loading
- [ ] Produce documented, versioned SiwaDroid intermediate formats for each proven asset class.
- [ ] Make offline conversion deterministic and repeatable from the same source data.
- [ ] Validate converted assets against reference captures and structural tests.
- [ ] Implement asynchronous runtime IO, dependency resolution, decompression limits, caching, cancellation, and error recovery.
- [ ] Support asset streaming from user-selected storage without copying the entire game installation into app-private storage.
- [ ] Implement a versioned cache with checksums, eviction, and recovery after interruption.
- [ ] Render at least one verified Origins mesh and its material/texture from the user's game data on the reference phone.
- [ ] Demonstrate one skinned character asset with a real imported animation.
- [ ] Demonstrate one representative environment/world cell loaded from verified source data.

**Gate 1 exit evidence:** asset support matrix, parser/converter tests, hash-referenced fixtures, malformed-input tests, and on-device rendering of verified user-supplied Origins assets.

## Gate 2 — Native engine foundation

- [ ] Implement a deterministic frame clock, fixed/update timestep policy, and frame pacing.
- [ ] Implement engine lifecycle states and safe initialization/shutdown.
- [ ] Implement a job system with bounded worker threads and cancellation.
- [ ] Implement memory allocators/pools and resource lifetime tracking.
- [ ] Implement logging, crash diagnostics, telemetry, and in-game performance counters.
- [ ] Implement scene/entity hierarchy, transforms, cameras, and component lifetime.
- [ ] Implement spatial queries, visibility/culling interfaces, and world streaming coordination.
- [ ] Implement input abstraction independent of Android UI classes.
- [ ] Implement save/config serialization with explicit schema versions.
- [ ] Add automated tests for engine state transitions, resource lifetimes, malformed data, and shutdown during loading.

**Gate 2 exit evidence:** host-side tests plus a native Android integration test that repeatedly creates, pauses, resumes, and destroys the engine without crashes or leaks.

## Gate 3 — Actual Vulkan renderer on Mali-G615

### 3A. Device and surface
- [ ] Select the POCO X7 Mali-G615 device and record the real Vulkan vendor/device/driver/API report.
- [ ] Query and enable only supported Vulkan features/extensions; do not assume optional features exist.
- [ ] Correctly handle Android surface creation, destruction, resize, rotation, pause/resume, and out-of-date swapchains.
- [ ] Validate render-finished semaphore reuse and queue synchronization under repeated presentation.
- [ ] Use an Android-supported surface format/colour space and verify visible output rather than trusting API success codes.
- [ ] Keep a diagnostic fallback if Vulkan creation or presentation fails.

### 3B. Graphics features
- [ ] Compile GLSL/HLSL source to validated SPIR-V during the reproducible build; validate shader modules and interface layouts.
- [ ] Create real graphics pipelines and pipeline layouts.
- [ ] Render a coloured triangle using a vertex and fragment shader.
- [ ] Render indexed geometry with vertex/index buffers.
- [ ] Implement depth testing, depth buffers, culling, viewport/scissor, and MSAA only when supported and useful.
- [ ] Implement descriptor sets, uniform/storage buffers, push constants where appropriate, and pipeline cache persistence.
- [ ] Implement texture upload, mip sampling, sampler state, and GPU-friendly texture formats.
- [ ] Implement mesh/material rendering with opaque, masked, and blended passes.
- [ ] Implement skinned vertex rendering and GPU animation data where beneficial.
- [ ] Implement shadows, lighting, reflections/post-processing, and atmospheric effects needed by supported Origins scenes.
- [ ] Implement terrain rendering, foliage rendering, LOD selection, frustum/occlusion culling, and instancing.
- [ ] Add GPU timestamps where supported and CPU/GPU frame-time telemetry.
- [ ] Verify every graphics feature used by the game is supported on Mali-G615 or has a tested fallback.

### 3C. Rendering acceptance
- [ ] Capture a screenshot/video of the triangle and textured 3D scene on the POCO X7.
- [ ] Capture an Android GPU Inspector trace or equivalent GPU diagnostic capture.
- [ ] Test repeated surface loss/recreation, backgrounding, incoming calls, and screen-off/on.
- [ ] Confirm no black frames, device-lost errors, validation errors, unbounded memory growth, or persistent GPU hangs during acceptance.

**Gate 3 exit evidence:** a visibly correct shader-rendered 3D scene and a textured Origins-derived mesh on the POCO X7, with frame captures and device/driver diagnostics. A software-drawn diagnostic image does not pass this gate.

## Gate 4 — World, character, and simulation

### 4A. World and environment
- [ ] Load/unload world cells and stream large environments without loading the entire world into RAM.
- [ ] Implement terrain, roads, water, buildings, interiors, vegetation, props, and environment instances for the supported world scope.
- [ ] Implement LODs, occlusion/frustum culling, instancing, and streaming priorities.
- [ ] Implement time-of-day, sky, fog, weather/environmental effects where needed by supported content.
- [ ] Implement world navigation, map coordinates, transitions, and persistent world state.
- [ ] Ensure collision/physics data corresponds to visible world geometry.

### 4B. Bayek and character systems
- [ ] Load the correct protagonist model, materials, skeleton, and animation sets from verified data.
- [ ] Implement idle, locomotion, turning, jump, climb, swim, fall, traversal, and contextual interaction animation states required by the supported game scope.
- [ ] Implement root motion/animation blending and transitions without foot sliding or pose corruption.
- [ ] Implement third-person camera, camera collision, target framing, and sensitivity settings.
- [ ] Implement character controller, collision, slopes, steps, and physics interactions where required.
- [ ] Implement mount/vehicle movement and animation for the supported content.
- [ ] Implement NPC character rendering, animation, and interaction.

### 4C. Gameplay and simulation systems
- [ ] Implement combat state, attacks, defence, timing, hit reactions, damage, equipment stats, and AI responses.
- [ ] Implement stealth, visibility/detection, alert states, takedowns, and recoveries.
- [ ] Implement NPC AI state machines, perception, navigation/pathfinding, schedules, and crowd behaviours needed by supported areas.
- [ ] Implement wildlife/animal behaviours and interactions where required.
- [ ] Implement interaction system, prompts, contextual actions, loot, doors, and world objects.
- [ ] Implement mission/quest state, objectives, triggers, fail/retry, rewards, and progression.
- [ ] Implement inventory, equipment, crafting/upgrades, skills, and character progression as required for the complete campaign.
- [ ] Implement exploration systems, points of interest, map markers, viewpoints, and travel systems required by the complete game.
- [ ] Ensure mission and world logic remains correct after save/load and scene transitions.

**Gate 4 exit evidence:** a controllable animated character in a representative Origins environment, with functional traversal, collision, interactions, combat/stealth, NPC AI, and mission state. This is still only a vertical slice until Gate 6 content coverage is complete.

## Gate 5 — Audio, UI, controls, and persistence

### Audio and presentation
- [ ] Implement music, ambience, dialogue, sound effects, spatialisation, attenuation, mixing, and audio focus.
- [ ] Synchronise dialogue, subtitles, animation events, and cinematics.
- [ ] Implement subtitle settings, language selection, volume controls, and audio-device changes.
- [ ] Implement pause/resume and audio recovery when the app backgrounds or Android audio focus changes.

### UI and accessibility
- [ ] Implement title/boot flow, main menu, save selection, settings, HUD, map, inventory, equipment, quest log, progression, and pause menu.
- [ ] Implement loading screens, error messages, confirmations, and recovery from missing/corrupt assets.
- [ ] Support scalable UI, safe areas, readable text, colour/contrast options, and remappable controls.
- [ ] Ensure menus and gameplay remain usable in landscape on the reference device.

### Input
- [ ] Implement configurable touch controls for movement, camera, combat, interaction, menus, and accessibility.
- [ ] Implement multi-touch without conflicts between movement and camera.
- [ ] Implement supported Bluetooth/USB controller input, reconnect, button mapping, and controller prompts.
- [ ] Implement input rebinding, dead zones, sensitivity, and optional haptics.
- [ ] Test touch and controller input during gameplay, menus, pause/resume, and device rotation.

### Save and recovery
- [ ] Implement versioned save files, profile settings, checkpoints, and safe writes (temporary file plus atomic replacement).
- [ ] Test save/load, interrupted save, low-storage failure, corrupted save, and upgrade migration.
- [ ] Restore mission, world, inventory, character, and settings state after process death/relaunch.
- [ ] Ensure the game never silently reports a successful save when persistence failed.

**Gate 5 exit evidence:** full menu/control/audio/settings flow, reliable save/load, and recovery tests completed on the POCO X7.

## Gate 6 — Complete playable game and content coverage

A small scene, one mission, or a proof-of-concept does not pass this gate.

- [ ] Establish an explicit content parity matrix against the supported Assassin's Creed Origins game build.
- [ ] Demonstrate boot to title screen, new game, save selection, and campaign start.
- [ ] Implement the complete main campaign mission chain with correct objectives, triggers, dialogue/cinematics, progression, and ending.
- [ ] Implement all required world areas and transitions for the declared complete-game scope.
- [ ] Implement the world map, exploration, travel, activities, and points of interest for the declared scope.
- [ ] Implement required side quests, NPC interactions, combat encounters, enemy behaviours, and progression dependencies.
- [ ] Implement all required character, enemy, animal, mount, weapon/equipment, material, animation, and audio resource classes for the declared scope.
- [ ] Confirm there are no placeholder scenes, missing critical assets, mocked AI, no-op gameplay buttons, or progression blockers.
- [ ] Verify mission chains can be completed in order and optional progression does not break campaign completion.
- [ ] Verify the game can be completed from a clean profile through the ending/credits using the native Android engine.
- [ ] Record unsupported content explicitly. If any major campaign/world/system content is missing, do not label the APK a complete port.

**Gate 6 exit evidence:** end-to-end campaign completion report, content parity matrix, save file from a completed run, and recorded gameplay sessions from the reference phone.

## Gate 7 — POCO X7 optimisation and device acceptance

### Performance and memory
- [ ] Establish measured CPU, GPU, RAM, storage IO, thermal, and battery baselines before tuning.
- [ ] Set a documented resolution/quality profile based on real Mali-G615 measurements.
- [ ] Implement dynamic resolution or scalable quality only if it improves measured frame pacing.
- [ ] Implement texture/mesh streaming budgets, bounded caches, prioritised IO, and back-pressure.
- [ ] Avoid unbounded allocations and per-frame heap churn in the render/game loop.
- [ ] Profile shader/pipeline compilation stalls and use a validated pipeline cache.
- [ ] Profile draw calls, overdraw, GPU bandwidth, texture memory, and CPU job scheduling.
- [ ] Maintain stable frame pacing at the declared target for supported content; report 1% lows and frame-time distributions, not only average FPS.
- [ ] Validate memory pressure, thermal throttling, battery drain, and sustained performance in long sessions.
- [ ] Implement graceful low-memory behaviour and safe asset streaming under storage pressure.
- [ ] Test cold boot and warm boot loading performance.

### Reliability and compatibility
- [ ] Test clean install, update install, uninstall/reinstall, permission revocation, and user game-folder reselection.
- [ ] Test Android 16 lifecycle events, process death, screen lock/unlock, app backgrounding, calls/notifications, and audio focus.
- [ ] Test low storage, corrupted/missing game data, unsupported archive versions, and interrupted conversion.
- [ ] Complete at least one sustained multi-hour gameplay test with crash/memory/thermal monitoring.
- [ ] Run a regression suite over representative scenes, missions, saves, and device lifecycle changes.
- [ ] Ensure diagnostic logging is useful but does not expose credentials or private user data.

**Gate 7 exit evidence:** measured performance report, sustained-session report, crash/tombstone review, memory and thermal captures, and completed device regression results.

## Gate 8 — Final APK packaging and release sign-off

- [ ] Build a release variant from a clean, pinned source commit.
- [ ] Include only required arm64-v8a native libraries and declared Android assets.
- [ ] Confirm no compatibility runtime, Windows executable, Linux rootfs, or remote-streaming code is packaged or invoked.
- [ ] Confirm application ID, version code/name, launcher label, icon, permissions, orientation, and storage flow.
- [ ] Sign with the designated release key; verify signature and zipalign.
- [ ] Generate APK SHA-256 and attach source commit, build workflow, SBOM, and test evidence.
- [ ] Install the exact final APK from the release artifact on the POCO X7 (not a locally modified build).
- [ ] Launch the exact release APK and complete the device acceptance smoke test.
- [ ] Complete the full campaign/content test on the release APK, not only a developer build.
- [ ] Verify the game-data selection path and required storage access after a clean install.
- [ ] Confirm update/rollback and save migration policy.
- [ ] Publish known limitations and the exact tested game-data build/device/Android version.
- [ ] Obtain final engineering sign-off only when every required gate is [x].

## Final release decision

The final APK may be called complete and playable native Assassin's Creed Origins only when Gates 0–8 are all passed with evidence. CI green status is necessary, not sufficient. A diagnostic fallback, Vulkan clear, triangle demo, asset viewer, or playable vertical slice is not a complete game.

The game installation is user-supplied and remains outside the APK. The APK must not redistribute Ubisoft's commercial game files.

## Evidence ledger

For every release candidate, attach a table with:

| Gate | Evidence link/hash | Device/game build | Result | Reviewer/date |
|---|---|---|---|---|
| 0 — Integrity/legal/build | TBD | TBD | NOT PASSED | TBD |
| 1 — Asset pipeline | TBD | TBD | NOT PASSED | TBD |
| 2 — Engine foundation | TBD | TBD | NOT PASSED | TBD |
| 3 — Vulkan renderer | TBD | POCO X7 / Mali-G615 | NOT PASSED | TBD |
| 4 — World/character/gameplay | TBD | POCO X7 / Mali-G615 | NOT PASSED | TBD |
| 5 — Audio/UI/input/save | TBD | POCO X7 / Android 16 | NOT PASSED | TBD |
| 6 — Complete campaign/content | TBD | Declared Origins build | NOT PASSED | TBD |
| 7 — Optimisation/device QA | TBD | POCO X7 / Android 16 | NOT PASSED | TBD |
| 8 — Final APK/release | TBD | Exact release APK | NOT PASSED | TBD |
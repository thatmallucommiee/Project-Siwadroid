# SiwaDroid native Android port checklist

This checklist tracks the native-only project on branch `native-android-port-architecture`. A checked item requires repository evidence; device acceptance requires a test report from the POCO X7 5G. The old alpha.5 compatibility APK is legacy and does not satisfy any native-port gate.

## Product boundary

- [x] Record the hard requirement: native ARM64 Android execution only.
- [x] Explicitly exclude Winlator, Wine, Box64, Proton, FEX, QEMU, Windows compatibility layers and remote streaming.
- [x] Separate the legacy alpha.5 compatibility experiment from the native target.
- [x] Define native architecture and phased milestones.
- [x] Define the execution roadmap and initial backlog.
- [ ] Add native Android GameActivity Gradle application module.
- [ ] Add native-only dependency/package allowlist and CI rejection scan.

## M0 — Feasibility and asset reconnaissance

- [ ] Inventory the user's legally obtained Origins installation using metadata and SHA-256 hashes only.
- [ ] Record game version and archive/index variants.
- [ ] Build the Origins asset support matrix for .forge/.data and resource classes.
- [ ] Verify one representative mesh extraction/conversion.
- [ ] Verify one representative texture extraction/conversion.
- [ ] Verify one skeleton/animation asset path.
- [ ] Verify one audio asset path.
- [ ] Review every external tool/library licence before reuse.
- [ ] Store no commercial game data or extracted assets in Git.

**Gate:** useful representative assets can be reproducibly extracted/converted and there is a plausible data path for a native vertical slice. If not, reassess scope before engine expansion.

## M1 — Native Android platform and Vulkan

- [ ] Integrate GameActivity and native lifecycle/input glue.
- [ ] Replace the temporary JNI-only lifecycle scaffold with the real GameActivity event loop.
- [ ] Create Vulkan instance and inspect physical-device capabilities.
- [ ] Create Android surface, swapchain and frame loop.
- [ ] Render clear, triangle, depth-tested mesh and textured mesh.
- [ ] Handle pause/resume, surface recreation, focus loss and memory pressure.
- [ ] Add frame-time/CPU/memory instrumentation.
- [ ] Capture an Android GPU Inspector trace from Mali-G615.
- [ ] Build/install/run on the POCO X7.
- [ ] Verify native APK contains no forbidden compatibility runtimes or rootfs.

**Gate:** repeatable native Vulkan scene on the reference phone. CI compile alone is insufficient.

## M2 — Asset conversion and native resource pipeline

- [ ] Build host-side read-only asset inspector.
- [ ] Add test corpus manifest and hashes.
- [ ] Document supported archive/index version(s).
- [ ] Implement bounded, validated extraction for one proven format.
- [ ] Convert one mesh to a documented runtime intermediate format.
- [ ] Convert one texture to a tested GPU-friendly format.
- [ ] Convert one audio sample.
- [ ] Implement native resource loading, dependency lookup and cache.
- [ ] Render an Origins-derived mesh and texture on the reference device.

**Gate:** a verified user-owned asset loads through SiwaDroid's own native resource pipeline and renders on device.

## M3 — Native scene and animation

- [ ] Implement scene graph and transforms.
- [ ] Implement materials and static/skinned mesh support.
- [ ] Import skeleton hierarchy and animation clips.
- [ ] Implement animation blending/root motion as required.
- [ ] Implement camera, collision and character capsule.
- [ ] Load a small environment/world cell.
- [ ] Measure memory, loading time and frame pacing.

**Gate:** controllable animated character in a representative native scene.

## M4 — Playable vertical slice

- [ ] Character locomotion and traversal prototype.
- [ ] Camera and interaction system.
- [ ] One NPC/AI behavior loop.
- [ ] One combat/stealth interaction.
- [ ] Touch/controller input and rebinding.
- [ ] Audio events/spatial playback.
- [ ] HUD/menu flow.
- [ ] Versioned save/load and checkpoint recovery.
- [ ] Repeatable local play test on POCO X7.

**Gate:** a tester can complete a limited native scene, save and reload, without any compatibility runtime or remote streaming.

## M5 — Origins systems and content expansion

- [ ] World partitioning and streaming.
- [ ] Terrain, vegetation, LOD and occlusion.
- [ ] Expanded character/animation support.
- [ ] Combat, stealth, perception, crowds and NPC systems.
- [ ] Quest, mission, progression and inventory systems.
- [ ] Dialogue, cinematics, audio and subtitles.
- [ ] Maps, menus and accessibility.
- [ ] Document feature parity and known differences.

**Gate:** explicitly defined Origins content scope passes regression tests.

## M6 — Release qualification

- [ ] Legal and licence review.
- [ ] Install/update/storage/input/audio lifecycle tests.
- [ ] Save/reload and recovery tests.
- [ ] Memory/thermal/battery profiling.
- [ ] Sustained session tests on target hardware.
- [ ] Native package scan and SBOM review.
- [ ] Release notes distinguish verified features from unsupported features.

**Gate:** reproducible device acceptance report and no forbidden compatibility components.

## Current status

The native architecture document, roadmap and initial C++20/JNI lifecycle scaffold have been committed on the native architecture branch. The scaffold does not yet render a frame, load an Origins asset or implement gameplay. M0 and M1 are not complete. The alpha.5 APK remains a Winlator-derived legacy experiment and must not be presented as the native port.

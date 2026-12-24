> **Final APK release gate:** use [FINAL_PLAYABLE_APK_ACCEPTANCE_CHECKLIST.md](FINAL_PLAYABLE_APK_ACCEPTANCE_CHECKLIST.md). A final playable release cannot be declared until every gate in that document is passed with evidence on the POCO X7. The current diagnostic prototype does not meet that bar.

# SiwaDroid native Android port checklist

This checklist tracks the native-only project on branch `native-android-port-architecture`. A checked source/CI item is not the same as device acceptance. Device acceptance requires evidence from the POCO X7 5G. The old alpha.5 compatibility APK remains legacy and does not satisfy native-port gates.

## Architecture decision

- [x] Select Option A: recreate required engine functionality in SiwaDroid's own C++20 native ARM64 engine.
- [x] Exclude ahead-of-time translation/recompilation of the original x86-64 executable as the runtime strategy.
- [x] Keep original game data as user-owned, read-only input for evidence-based asset research and conversion.
- [x] Retain the prohibition on Wine, Box64, Winlator, Proton, FEX, QEMU, Windows compatibility layers and remote streaming.

This is a clean-room engine implementation, not access to Ubisoft's AnvilNext source code. The choice supersedes the exploratory Option C discussion. It is an architectural commitment, not a release-date estimate.

## Product boundary

- [x] Record the hard requirement: native ARM64 Android execution only.
- [x] Explicitly exclude Winlator, Wine, Box64, Proton, FEX, QEMU, Windows compatibility layers and remote streaming.
- [x] Separate the legacy alpha.5 compatibility experiment from the native target.
- [x] Define native architecture, roadmap and measurable milestones.
- [x] Add native Android GameActivity Gradle application module.
- [x] Add native-only dependency/package rejection scan to CI.
- [x] Build and package ARM64 APK successfully in GitHub Actions run #12.

## M0 — Origins asset reconnaissance

- [x] Add read-only local inventory tool for file paths, sizes, extensions and signature hints.
- [x] Add optional SHA-256 hashing (explicit flag; not forced on large installations).
- [x] Add standard-library unit tests and CI test step.
- [x] Document external Origins archive-tool capabilities and reuse constraints.
- [x] Add metadata-only automatic LOD-family discovery from the Forge index.
- [x] Add bounded multi-family marker/name and post-name batch comparison.
- [x] Add regression tests for automatic family discovery and batch comparison.
- [ ] Run inventory against the user's actual legally obtained Origins folder.
- [ ] Record exact game build/version from the local installation.
- [ ] Review archive/index variants actually present (.forge/.data and related resources).
- [ ] Build asset support matrix for verified representative files.
- [ ] Verify one representative mesh extraction/conversion.
- [ ] Verify one representative texture extraction/conversion.
- [ ] Verify one skeleton/animation asset path.
- [ ] Verify one audio asset path.
- [ ] Store no commercial game files or extracted assets in Git.

**Gate:** useful representative assets can be reproducibly extracted/converted and there is a plausible data path for a native vertical slice. If not, reassess scope before engine expansion.

## M1 — Native Android platform and Vulkan

- [x] Integrate GameActivity and native lifecycle event loop in source.
- [x] Create Vulkan instance and Android surface.
- [x] Enumerate physical devices and select a graphics/present queue.
- [x] Create logical device, swapchain and command resources.
- [x] Implement swapchain clear-color command submission and presentation in source.
- [x] Build ARM64 APK and verify native library payload in CI.
- [x] Run compatibility-runtime dependency/package scan in CI.
- [ ] Install and launch on the POCO X7; verify `Download/SiwaDroid/logs/` is created and inspect the first-run log.
- [ ] Verify Mali-G615 device selection and Vulkan clear presentation on device.
- [ ] Handle pause/resume and surface recreation reliably on device.
- [x] Implement swapchain recreation for out-of-date/suboptimal states in source.
- [x] Add MediaStore-backed per-session diagnostic logs under `Download/SiwaDroid/logs` and mirror native startup/Vulkan lifecycle events into the session log (source implementation; device confirmation pending).
- [ ] Validate swapchain recreation and presentation synchronization on the POCO X7/Mali-G615.
- [ ] Render a triangle with a shader pipeline.
- [ ] Add depth-tested and textured-mesh rendering.
- [ ] Add frame-time/CPU/memory instrumentation.
- [ ] Capture an Android GPU Inspector trace from Mali-G615.

**Gate:** repeatable native Vulkan scene on the reference phone. CI compile alone is insufficient.

## M2 — Asset conversion and native resource pipeline

- [ ] Build host-side read-only archive inspector/parser for one verified format/version.
- [ ] Add test corpus manifest and hashes (metadata only in Git).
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

GitHub Actions run #12 passed after the AppCompat theme fix, including ARM64 APK compilation and payload verification. The repository now includes a read-only Origins inventory CLI, automatic LOD-family discovery, bounded batch LOD comparison, unit tests and CI execution for those tests. The supplied Egypt Forge index contains 2,350 name-grouped complete LOD families under the current LOD0–LOD3 discovery rule; this is an index-derived candidate count, not a verified mesh count. The actual Origins installation has not yet been scanned with the inventory CLI. The native app and Vulkan clear/present path have compiled, but the app has not been verified on the POCO X7. No Origins archive parser, extracted asset, triangle, textured mesh or gameplay is complete.

The branch remains a prototype. Do not describe the project as a playable native Origins port.

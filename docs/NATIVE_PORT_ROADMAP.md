# SiwaDroid Native Port — Execution Roadmap

**Target:** Assassin's Creed Origins running locally as native ARM64 Android code.
**Reference device:** POCO X7 5G, Dimensity 7300-Ultra, Mali-G615 MC2, 8 GB RAM, Android 16.
**Non-negotiable:** no Winlator, Wine, Box64, Proton, FEX, QEMU, Windows compatibility layer or remote gameplay streaming in the native execution path.
**Current state:** the Gradle/GameActivity ARM64 app and C++ Vulkan clear/present prototype are in the branch. CI run #12 passed APK compilation and package verification after the AppCompat theme fix. On-device launch/rendering has not been verified; there is no triangle, Origins asset loading, or gameplay yet.

## Architecture decision — clean-room engine recreation

**Selected approach: Option A.** SiwaDroid will recreate the required engine functionality in its own C++20 native ARM64 engine and Android platform layer. It will not translate, recompile or execute the original x86-64 game executable as its runtime strategy.

The original installation remains a source of user-owned game data for lawful, read-only reconnaissance and asset conversion. The project will implement compatible resource readers and engine systems only where their formats and behavior are established through evidence and tests. This is not a claim that Ubisoft's original AnvilNext source code is available.

This decision supersedes the exploratory Option C discussion. The existing native-only exclusions remain in force: no Wine, Box64, Winlator, Proton, FEX, QEMU, Windows compatibility layer or remote gameplay streaming.

**Trade-off:** this is the more demanding route and does not imply a shorter release schedule. It gives SiwaDroid a clear, auditable native architecture and avoids building the product around a Windows executable compatibility runtime.

## 1. Product goal and definition of success

The long-term goal is a native Android implementation capable of running Assassin's Creed Origins content and gameplay from the user's own game installation. The Android process must execute SiwaDroid's ARM64 code, render through the Android Vulkan driver, and implement the required engine systems itself.

Do not confuse these deliverables:
- **Asset viewer:** displays extracted models/textures. This is not a game port.
- **Native scene demo:** renders a world fragment and animated character. This is not a playable game.
- **Playable vertical slice:** has movement, camera, interactions, AI/combat, audio and save/load in a limited area. This proves a meaningful subset of the game.
- **Full native port:** implements the required game systems and content at a documented level of parity. This is the final ambition, not an assumption.

## 2. Hard architecture decisions

| Area | Decision | Reason / constraint |
|---|---|---|
| App/game lifecycle | Android GameActivity | Native lifecycle and input integration for C/C++ games. |
| Engine language | C++20 | Native ARM64 execution, explicit control over memory and threading. |
| Android layer | Kotlin/Java setup and platform services | Permissions, SAF, app lifecycle, controller discovery, diagnostics. |
| Graphics | Vulkan on Android | Native graphics path; query capabilities at runtime and avoid Adreno-only components. |
| Native boundary | JNI/GameActivity native glue | Keep Android UI concerns out of engine systems. |
| Asset pipeline | Offline inspection/conversion first; read-only runtime access later | Avoid implementing an unproven archive parser inside the game loop. |
| Intermediate assets | Documented mesh/animation, texture and audio formats | Keep import tools and runtime formats replaceable. |
| Save/config | SiwaDroid-owned versioned formats | Never depend on a Windows registry or Wine prefix. |
| Build | Gradle + Android NDK + CMake + automated tests | Reproducible ARM64 APK and host-side tooling. |

GameActivity is the recommended current Android native-game entry point. Vulkan device/API capabilities must be checked at runtime; support for Vulkan on Android does not imply that every optional feature is available on the target GPU. Reference: https://developer.android.com/games/agdk/game-activity and https://developer.android.com/games/develop/vulkan/native-engine-support.

## 3. Phase 0 — Feasibility and asset reconnaissance

**Purpose:** determine whether the data needed for a meaningful native vertical slice can be accessed and interpreted. This is the first gate; do not spend months building gameplay before passing it.

Tasks:
0. [Implemented in repository] Provide a read-only inventory CLI that records relative paths, sizes, extensions, 32-byte signature hints and optional SHA-256 hashes. It must not modify, unpack or decrypt the installation.
1. [Pending owner-side run] Inventory the user's legally obtained Origins installation: executable markers, file list, sizes and optionally SHA-256 hashes. Keep the manifest local; never commit game files.
2. Identify archive/index variants actually present in that installation: .forge, .data, resource indexes, compressed payloads and dependencies.
3. Select a tiny representative corpus: one static mesh, one material/texture, one skeleton, one animation, one audio asset, and one small world/terrain-related resource if available.
4. Inspect the selected resources with existing community tools as external references. Record exactly which tool/version/export path was used and the resulting format.
5. Review licences and reuse restrictions before incorporating any tool, library or source code. Blacksmith's public README describes asset viewing/extraction/conversion, identifies an MIT licence, and says later source versions are no longer published openly. AnvilToolkit lists Origins support for selected .forge/.data operations, but its current Nexus permissions prohibit modification, conversion, redistribution and use of its assets. Treat AnvilToolkit as a capability reference only unless the author grants additional written permission. Neither tool is a runtime engine or a guarantee that every asset type is supported.
6. Produce an asset support matrix: format, version, compression, dependencies, current tool support, conversion result, parser confidence and test fixture hash.
7. Identify legal boundaries. No leaked Ubisoft source, DRM circumvention, account bypass or redistribution of commercial assets. If an asset cannot be lawfully accessed, stop that workstream.

Deliverables:
- game-install-manifest.example.json (schema/sample only, no proprietary file names beyond what is necessary)
- formats/research/asset-support-matrix.md
- tools/origins_asset_recon/origins_asset_inventory.py: read-only inventory and metadata reporting
- docs/ORIGINS_ASSET_RECONNAISSANCE.md: external-tool research and evidence-gated parser plan
- test fixture manifest with hashes and expected conversion outputs
- a written feasibility report identifying unknown or unsupported data classes

**Exit gate F0:** independently reproduce extraction/conversion of at least one useful mesh and texture, and identify a path to at least one skeleton/animation and one small environment asset. If this fails, pause and reassess before building the game engine around guessed formats.

## 4. Phase 1 — Native Android platform and Vulkan renderer

**Purpose:** prove our engine executes natively on the target phone with no compatibility runtime.

**Source/CI status:** GameActivity app module, native event loop, Vulkan instance/device selection, Android surface/swapchain setup and a swapchain clear/present path are implemented in source. CI run #12 built and verified the ARM64 APK. POCO X7 device acceptance is still pending. Triangle, depth and textured-mesh rendering are not implemented.

Tasks:
1. Create the standalone Android app module using GameActivity.
2. Load a small C++20 engine shared library through the native app glue/JNI boundary.
3. Implement lifecycle handling: create/destroy surface, pause/resume, focus, resize, rotation lock, memory pressure and process recreation.
4. Create a Vulkan instance, enumerate physical devices, inspect extensions/features/limits, select the Mali device and create a logical device and swapchain.
5. Implement clear, triangle, depth, vertex/index buffers, texture sampling, descriptor sets, pipeline cache and a small render loop.
6. Add frame pacing and frame-time instrumentation. Do not target a claimed FPS until the baseline is measured.
7. Capture traces with Android GPU Inspector and retain representative traces in release diagnostics (not user game data).
8. Add a dependency/package audit that rejects Wine, Box64, Winlator, Proton, FEX, QEMU, glibc rootfs payloads and Windows compatibility launch code from the native APK.

Deliverables:
- native Android APK with no compatibility runtime
- Vulkan clear/triangle/textured-mesh sample
- device/driver capability report
- AGI frame trace and CPU/GPU/frame-time/memory baseline
- automated lifecycle and package dependency tests

**Exit gate F1:** the APK launches on the POCO X7, renders the test scene through native Vulkan, survives pause/resume and surface recreation, and passes the compatibility-runtime dependency scan. A CI build alone does not pass this gate.

## 5. Phase 2 — Asset conversion and native resource pipeline

**Purpose:** make verified Origins assets consumable by SiwaDroid without depending on an undocumented runtime file parser for every feature.

Tasks:
1. Build host-side asset conversion tools separately from the Android application.
2. Implement or integrate only format readers with verified licences and test coverage.
3. Convert one known static mesh to a documented SiwaDroid intermediate mesh format.
4. Convert one texture to KTX2 or another selected runtime format after quality, compression and device support tests.
5. Convert one audio sample to a supported runtime audio format.
6. Document coordinate handedness, units, vertex layout, material parameters, texture color space, skeleton hierarchy and animation timing.
7. Implement versioned asset metadata, dependency resolution, checksums, bounded decompression and malformed-input handling.
8. Create an offline cache/index; keep original game data read-only.

Deliverables:
- reproducible conversion CLI
- format specifications for only the proven resource classes
- known-good sample corpus described by hashes
- native resource loader and cache
- renderer test loading the converted Origins mesh and texture

**Exit gate F2:** a converted asset from the user's installation is loaded by SiwaDroid's native resource pipeline and rendered on the phone, with repeatable host tests and no game binaries stored in Git.

## 6. Phase 3 — Scene, character and animation

**Purpose:** move beyond a static asset viewer.

Tasks:
1. Implement scene graph, transforms, camera, culling, resource lifetime and asynchronous loading.
2. Implement static/skinned meshes and material variants.
3. Implement skeleton hierarchy, animation clips, blending, root motion and basic IK as needed.
4. Implement terrain/world-cell loading for one small environment section.
5. Add collision geometry and a controllable character capsule.
6. Validate animation timing, root motion, coordinate conversion and camera behavior against recorded references.

Deliverables:
- one small Origins-derived environment scene
- one animated character
- camera and collision test
- resource streaming/memory report

**Exit gate F3:** a controllable character moves through a small environment, animation plays correctly, collisions are stable, and the scene can be loaded/unloaded repeatedly without leaks or crashes.

## 7. Phase 4 — Playable gameplay vertical slice

**Purpose:** prove that the project can reproduce actual game behavior, not just graphics.

Tasks:
1. Character locomotion and traversal prototype.
2. Camera control and target interaction.
3. Interaction prompts and context actions.
4. One small enemy/NPC behavior loop with perception and state transitions.
5. One combat/stealth interaction sequence.
6. Audio events and spatial playback.
7. Minimal HUD/menu flow.
8. Versioned save/load and checkpoint recovery.
9. Touch and physical controller mapping with input rebinding.

Deliverables:
- a short playable scene with a start, objective, interaction/combat and completion state
- save/reload test
- input/audio/performance report

**Exit gate F4:** a tester can complete the vertical slice locally on the POCO X7, save and reload, and repeat the session without compatibility software or remote streaming.

## 8. Phase 5 — Origins systems and content expansion

Only start after F4. Expand in small tested slices:
- World partitioning, terrain, vegetation, LOD and streaming.
- Character roster, animation sets and movement variations.
- Combat, stealth, detection, crowds and AI behaviors.
- Quests, mission logic, progression, inventory and equipment.
- Dialogue, cinematic sequencing, spatial audio and subtitles.
- Map, menus, HUD and accessibility.
- Larger locations and travel/transition systems.

Maintain a feature-parity matrix with columns for original behavior, native implementation, supported content, known differences, performance and verification status. Never label a subsystem complete because one sample works.

**Exit gate F5:** agreed feature/content coverage for a defined Origins scope is implemented and regression-tested. Full game parity is a separate release decision.

## 9. Phase 6 — performance, reliability and release

Tasks:
- Profile CPU, GPU, RAM, storage IO, frame pacing, thermal behavior and battery on the reference device.
- Set internal render resolution and frame targets from measured data; begin with a low-resolution profile and scale only after profiling.
- Add memory budgets, streaming back-pressure, decompression limits and graceful low-memory behavior.
- Verify install/update, game-folder permissions, controller reconnect, audio focus, background/foreground, screen-off and process-death recovery.
- Run sustained play sessions and capture crash reports and traces.
- Complete legal/licence review of every shipped dependency and ensure commercial game assets remain outside the APK/repository.

**Exit gate F6:** reproducible on-device test report for every advertised feature, sustained-session stability, legal review and no compatibility runtime in the package.

## 10. Engineering rules

- One milestone at a time. Do not start gameplay before F1-F3 are proven.
- Keep format research, converter, engine and Android UI separate.
- Every asset parser needs real fixtures, version checks, bounds checks and malformed-file tests.
- No proprietary game files, extracted asset dumps, account credentials or private keys in Git.
- No copying code from external asset tools without a verified compatible licence.
- CI checks compilation and packaging; only the reference phone can pass device acceptance.
- The alpha.5 Winlator-derived build remains quarantined as legacy and must not be merged into the native app target.
- Report progress as implemented, built, device-tested or playable. These labels are not interchangeable.

## 11. First execution backlog

| ID | Task | Priority | Completion evidence |
|---|---|---|---|
| N0-01 | Create native Android/GameActivity Gradle app module | P0 | APK builds without legacy engine module |
| N0-02 | Replace the placeholder JNI lifecycle scaffold with GameActivity native glue | P0 | Lifecycle instrumentation tests pass |
| N0-03 | Add forbidden-runtime dependency and package scan | P0 | CI fails on injected forbidden payload |
| N0-04 | Add Vulkan device/feature capability report | P0 | POCO X7 report attached |
| N0-05 | Inventory game installation using hashes only | P0 | Sanitised manifest and hash report |
| N0-06 | Build asset support matrix for representative files | P0 | Reproducible conversion fixtures |
| N0-07 | Add read-only Origins inventory CLI and automated tests | P0 | Test suite passes in CI; local report generated from owned installation |
| N1-01 | Implement Vulkan instance/device/surface/swapchain | P1 | Native clear scene on device |
| N1-02 | Render triangle and textured cube/mesh | P1 | Frame capture and test |
| N1-03 | Add AGI frame profiling and performance baseline | P1 | Trace and baseline document |
| N2-01 | Convert one Origins mesh and texture | P1 | Hash-referenced conversion output |
| N2-02 | Load and render converted asset on device | P1 | Recorded on-device scene |
| N3-01 | Implement skeletal animation and small scene | P2 | Character animation test |
| N4-01 | Implement controllable character vertical slice | P2 | Playable local test |

## 12. Known project risk

This plan describes a clean-room reimplementation, not access to Ubisoft's original engine. A complete commercial open-world game is a very large undertaking. The feasibility gates deliberately test asset access and native rendering early so that the project can stop, narrow scope or change strategy before extensive work is sunk into an unsupported assumption.

## References

- Android GameActivity: https://developer.android.com/games/agdk/game-activity
- Android Vulkan native engine guidance: https://developer.android.com/games/develop/vulkan/native-engine-support
- Android GPU Inspector: https://developer.android.com/agi
- AnvilToolkit Origins support description: https://www.nexusmods.com/assassinscreedorigins/mods/238
- Blacksmith feature and licence/source availability description: https://github.com/theawesomecoder61/Blacksmith
- AnvilToolkit current version and permissions: https://www.nexusmods.com/site/mods/455
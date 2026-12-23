# SiwaDroid — Native Android Port Architecture

**Status:** proposed native implementation baseline.
**Target:** Assassin's Creed Origins on ARM64 Android.
**Hard constraint:** no Winlator, Wine, Box64, Proton, FEX, QEMU, Windows compatibility layer, or remote game streaming in the shipped execution path.

## 1. Product definition

SiwaDroid is to become a native Android game port/runtime for Assassin's Creed Origins. The Android process must execute ARM64-native code and render through Android's Vulkan driver. It must not start the Windows executable through a compatibility environment.

This is not a launcher-only change. Renaming or wrapping the existing Windows executable cannot satisfy this requirement. The existing alpha.5 compatibility-engine APK is a legacy experiment and is NOT the foundation of this architecture.

## 2. Feasibility boundary

Origins was released for Windows, PlayStation 4 and Xbox One and uses Ubisoft's proprietary AnvilNext 2.0 engine. No public AnvilNext 2.0 source tree or official Android porting SDK has been identified for this project. SiwaDroid therefore cannot simply recompile Ubisoft's original game.

The feasible independent route is a clean-room native runtime/reimplementation that parses supported user-supplied game data, converts supported assets, reimplements required engine systems in native ARM64 code, and reconstructs gameplay incrementally. It must not use Ubisoft game code, leaked source, copied proprietary engine implementation, DRM bypass, or redistribute commercial game assets.

Asset extraction is not an engine port. Community research/tools indicate that Origins .forge and .data archives can be explored and that selected meshes, textures and audio can be extracted/converted. They do not provide a complete runtime, world simulation, animation system, gameplay code or Android-ready build pipeline. Each format and asset class needs independent validation.

## 3. Target architecture

### Layer A — Android platform shell (Kotlin + GameActivity)
- Use Android GameActivity as the native game entry point and lifecycle/input bridge; a separate Kotlin setup screen can handle SAF selection, permissions and diagnostics.
- Landscape/immersive display, audio focus, thermal/memory signals and Android back handling.
- Controller discovery, touch overlay and accessibility.
- GameActivity native glue as the primary lifecycle/input event channel; JNI for narrow setup, diagnostics and service calls.
- Crash-safe save/config management and diagnostic export.
- No Windows process, Wine prefix, Linux rootfs or emulation bootstrap.

### Layer B — Native engine host (C++20, Android NDK, ARM64)
- Own the main game loop and frame pacing.
- Own resource handles, asynchronous IO, job scheduling and memory budgets.
- Provide stable interfaces for renderer, world, animation, physics, audio, input and gameplay.
- Load only explicitly supported asset formats.
- Expose a narrow JNI API; game systems must not depend on Android UI classes.

### Layer C — Rendering backend (Vulkan)
- Native Vulkan instance/device/swapchain against the Android Mali driver.
- Capability-based feature selection; no Adreno-only Turnip dependency.
- Render graph with explicit resource lifetime and synchronization.
- Texture streaming, mip selection, mesh buffers, skeletal skinning, shadows, terrain and post-processing developed incrementally.
- Shader sources compiled to SPIR-V as part of the native build.
- Device profiles for Mali-G615; dynamic resolution and frame pacing only after profiling.

Android Vulkan guidance: https://developer.android.com/games/develop/vulkan/native-engine-support

### Layer D — Asset ingestion and runtime data

Keep offline tools separate from the Android runtime.

**Offline asset pipeline**
- Inventory original user-owned game files and record hashes/sizes.
- Identify archive/index/container variants and game-version differences.
- Research .forge, .data, resource collections, compression, metadata, dependencies and streaming layout.
- Extract only assets needed for supported test scenes.
- Convert supported assets into SiwaDroid-owned intermediate formats (for example, glTF-like mesh/animation interchange, KTX2 textures, Ogg/Opus audio and documented metadata).
- Preserve provenance and never bundle copyrighted game data in public builds.

**On-device asset runtime**
- Read-only access to user-selected game data.
- Validated index/cache; bounded decompression and streaming.
- Explicit unsupported/corrupt asset errors.
- No assumption that every .forge entry is understood.

Research references (not runtime dependencies or permission to copy code/assets):
- AnvilToolkit documents Origins support for browsing and unpacking/repacking some .forge and .data content: https://www.nexusmods.com/assassinscreedorigins/mods/238
- Blacksmith documents extraction/conversion of selected Origins meshes, textures and sounds, and explicitly is not a repacker: https://github.com/theawesomecoder61/Blacksmith
- Review each project's licence and permissions before reuse.

### Layer E — Engine systems (native reimplementation)

Implement behind replaceable interfaces:
1. Core math, coordinate conventions, serialization and deterministic time.
2. Resource database, dependency graph and streaming scheduler.
3. Static/skinned mesh and material pipeline.
4. Skeletons, animation clips, blending, IK and root motion.
5. World partitioning, terrain, vegetation, LOD and occlusion.
6. Collision, character controller, rigid bodies and boat movement as needed.
7. Navigation, perception, combat, crowds and NPC state machines.
8. Camera, traversal, stealth, combat and interaction systems.
9. Mission/quest state, inventory, progression and UI.
10. Audio scene, spatial audio, dialogue and music playback.
11. Save/load, checkpoint and recovery.

These are independent implementations. Asset formats alone do not define these systems.

### Layer F — Game-specific reconstruction

Build narrow, observable vertical slices rather than attempting the whole map immediately:
- Boot/test scene with native Vulkan clear and diagnostics.
- One extracted static mesh and texture.
- One animated character with skeleton and animation.
- One small terrain/world cell with streaming.
- Character movement, camera and collision.
- A small interaction/combat loop.
- Save/reload of that slice.
- Expand into a representative Origins area only after the slice is stable.

Do not claim the full game is ported while only an asset viewer or static scene works.

## 4. Repository layout target

    android/
      app/                         # Kotlin app, permissions, lifecycle, UI
      jni/                         # JNI bridge
    native/
      CMakeLists.txt
      core/                        # memory, jobs, logging, math, time
      platform/android/            # Android native platform adapters
      renderer/vulkan/             # Mali-compatible Vulkan renderer
      assets/formats/              # independently implemented format readers
      assets/streaming/            # IO, decompression, cache
      scene/                       # world, entities, streaming
      animation/ physics/ audio/ input/ gameplay/ save/
    tools/
      asset-inspector/             # offline inventory and format research
      asset-converter/             # supported user-data conversion
    formats/research/              # documented observations and test fixtures
    tests/                         # format, renderer and gameplay tests
    docs/
      NATIVE_ANDROID_PORT_ARCHITECTURE.md
      NATIVE_PORT_FEASIBILITY.md

The current engine-shell, upstream Winlator patcher and compatibility workflow are legacy research. They must never be dependencies of the native APK.

## 5. Build and test stack

- Android Gradle Plugin + Kotlin for the app shell.
- Android NDK + CMake + C++20 for the engine.
- Android GameActivity/native_app_glue for native lifecycle/input events; JNI for narrow app/engine services.
- Android NDK Vulkan headers/loader; runtime feature detection on device.
- Unit tests for parsers, serializers, math, streaming and save data.
- Host-side asset tools/tests for fast format iteration.
- Instrumented Android tests for lifecycle, storage, controllers and audio.
- On-device GPU tests on the POCO X7 Mali-G615; CI compilation is not a substitute for device validation.

## 6. Milestones and hard exit gates

### M0 — Remove architectural ambiguity
- Mark alpha.5 Winlator/Wine/Box64 build as legacy and non-compliant.
- Create a clean native Android project target independent of the old engine.
- Add an architecture decision record and dependency allowlist.
- CI must fail if the native runtime links or packages Wine, Box64, Winlator, Proton, FEX or a Linux rootfs.
**Exit:** native APK builds with only Android/Kotlin/JNI/C++/Vulkan dependencies.

### M1 — Native platform and renderer
- Open Android surface and create Vulkan instance/device/swapchain.
- Render clear, triangle, textured mesh and test scene.
- Add GPU/CPU/frame-time/memory telemetry.
- Validate on Mali-G615.
**Exit:** repeatable native Vulkan scene on the reference device, with no compatibility runtime.

### M2 — Asset format research
- Inventory user-owned Origins installation and archive variants.
- Establish a test corpus with hashes and expected output.
- Implement a read-only archive/index parser and decompression for one proven format.
- Validate extraction and conversion of one mesh, texture and audio asset.
**Exit:** repeatable parser tests and one asset rendered natively on device. Do not progress based on filenames or guessed schemas.

### M3 — Native scene and animation
- Material/mesh resource model.
- Skeleton and animation import.
- Camera, transforms, collision and streaming prototype.
**Exit:** a small representative scene with an animated character and stable frame time.

### M4 — Gameplay reconstruction
- Character controller, traversal, combat/stealth primitives, NPC behavior, interactions and save/load.
- Test each subsystem independently.
**Exit:** coherent playable vertical slice; all behavior is native code.

### M5 — Origins content expansion
- Expand supported asset coverage and world streaming.
- Reconstruct mission/progression/UI/audio systems.
- Establish performance and thermal budgets for the target device.
**Exit:** documented feature matrix against the original game; unsupported systems remain explicit.

### M6 — Release qualification
- Legal review of code, tools, assets and licences.
- Device QA for install, update, storage, input, audio, save/load, suspend/resume, thermal behavior and long sessions.
- No unsupported claims of full-game parity.
**Exit:** release only features that pass reproducible device tests.

## 7. Non-negotiable acceptance criteria

A build is not native-compliant if it starts ACOrigins.exe or another Windows executable; contains/invokes Wine, Box64, Winlator, Proton, FEX, QEMU or a Windows compatibility environment; depends on a glibc rootfs to execute game code; or streams gameplay from another computer.

A native-compliant build must execute SiwaDroid's own ARM64 native engine code, render through Android Vulkan, load supported user-owned assets through SiwaDroid parsers, implement gameplay systems in native code, and pass package scans plus on-device tests.

## 8. Risks and stop conditions

This is a large clean-room engine/reimplementation effort, not a small Android packaging task. Full Origins parity may be infeasible for a small independent project, particularly without AnvilNext source, complete format specifications, engine metadata and extensive test references.

Stop and reassess if core world/mesh/animation formats cannot be interpreted lawfully and reliably; essential runtime behavior depends on unavailable proprietary engine logic that cannot reasonably be reconstructed; content cannot fit device memory/storage/thermal budgets; or legal review finds planned code/asset reuse is not permitted.

At every milestone, report what actually runs on the POCO X7 separately from what merely compiles on CI.
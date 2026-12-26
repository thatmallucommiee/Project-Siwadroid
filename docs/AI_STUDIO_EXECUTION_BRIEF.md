# AI Studio execution contract — SiwaDroid native Origins port

## Mission
Continue the existing SiwaDroid project toward a genuinely playable, native ARM64 Android implementation of the user's legally obtained Assassin's Creed Origins installation. This is an engineering task, not a request to produce a look-alike game or app mockup.

## Hard prohibitions
- **Do not build a Three.js game.** No Three.js, React Three Fiber, WebGL browser game, Babylon.js, HTML canvas game, WebView game, or browser-hosted substitute.
- Do not replace the existing project with a generic Unity/Godot sample, a 2D approximation, a static scene, a diagnostic screen, a triangle demo, a mesh viewer, or a UI-only APK.
- No Winlator, Wine, Box64, Proton, FEX, QEMU, Windows compatibility layer, PC streaming, or remote gameplay in the target runtime.
- Do not claim the game is playable from a successful Gradle build, CI run, APK install, renderer smoke test, or asset-parser unit test.
- Do not fabricate Drive access, extracted assets, device test results, screenshots, or gameplay evidence.

## Source of truth and change discipline
1. Treat this GitHub repository and the selected branch as the source of truth.
2. Work only on the selected branch. Preserve all existing files and commit history. Do not force-push, reset, overwrite another branch, or merge Track A with Track B.
3. Before editing, inspect the full repository tree, current branch, recent commits, existing issues/workflows, Android manifest, Gradle/CMake/NDK setup, JNI bridge, native renderer, asset tools, tests, and acceptance checklist.
4. Preserve the existing native Android architecture: Android lifecycle/input shell plus C++ native engine and Vulkan rendering. Keep changes small, reviewable, tested, and committed.
5. If Google AI Studio's Android builder cannot preserve or compile the repository's existing NDK/CMake/Vulkan/JNI components, do not scaffold a replacement Compose-only app. Use AI Studio only for repository analysis and code proposals, or hand the project back to a workflow that supports the native toolchain.
6. Do not remove existing functionality merely to make a generated project build. Report any conflict before changing architecture.

## Target and runtime
Reference hardware: POCO X7 5G, MediaTek Dimensity 7300-Ultra, Mali-G615 MC2, 8 GB RAM, Android 16, ARM64. The app must run locally on this device. Use Vulkan/native Android APIs and only features supported by the actual GPU/driver. Keep device-specific performance assumptions measured, not guessed.

## User's Google Drive game files
The user states that the original game installation and exported asset data are stored in their Google Drive. The user will provide the Drive folder/link and authorize access in the active AI Studio/Google account context.
- First attempt a read-only listing and identify the exact game root, archive files, export ZIPs, sibling manifests, and reports. Verify what is actually accessible before coding against it.
- Do not assume a Drive path is mounted merely because a link was supplied. If access is not available, report the exact access limitation and request the minimum required file or authorization; do not invent findings.
- Preserve originals. Perform extraction, repair, decoding, and conversion only into separate output directories.
- Validate ZIP central directories and run integrity checks before parsing. The prior Track B notes document ZIP exports that could not all be opened and manifests stored beside, not inside, ZIPs. Never silently treat these as valid.
- Identify exact archive/resource versions, bounds, offsets, codecs, dependency links, and hashes. Never guess compression codecs or binary layouts.
- Keep proprietary Ubisoft binaries, game assets, sound, textures, meshes, and extracted payloads out of GitHub, public CI artifacts, public releases, and the APK. The app should load data supplied by the user through Android's Storage Access Framework or another documented local user-authorized mechanism. Do not bypass DRM, ownership checks, or Ubisoft account authentication.

## Required engineering sequence
Work in short, measurable implementation loops. In each loop: inspect current code and data; choose the highest-value unfinished task; implement it; add/extend tests; run the relevant CI/build; inspect the actual result; commit only verified changes; update the implementation checklist with evidence. Continue without asking for routine approvals. Do not stop after writing plans or producing a prototype. If a task is blocked, finish all independent work and state the one precise blocker.

Priorities:
1. Establish reproducible native build and prove the Android app lifecycle/JNI bridge on the reference device; fix the previously reported GameActivity JNI load/initialization failure with device evidence.
2. Validate real game files and the exported asset corpus; repair/re-run export only to separate output and build a hash-indexed, versioned test corpus.
3. Implement parsers/converters for verified Origins resource classes. Distinguish Havok collision/tag data from render meshes; do not call collision shapes a character model.
4. Implement native Vulkan resource upload and render verified Origins-derived meshes, textures, materials, terrain/world cells, skeletons and animations.
5. Implement world streaming, collision/physics, character controller, camera, animation state machine, NPC/AI, combat, stealth, missions, progression, UI, audio and save/load for the defined campaign scope.
6. Profile and optimize on the specified phone; add stress, lifecycle, malformed-data, memory, thermal and long-session tests.
7. Produce release builds only after every acceptance gate below has concrete evidence.

## Mandatory playable-release acceptance
A release is not complete until all are proven:
- Installs, launches, survives pause/resume/background/foreground, and exits cleanly on the POCO X7 5G.
- The original user-supplied game data is detected and validated; missing/unsupported data produces a precise error rather than a fake scene.
- Real Origins-derived 3D assets render through the native Vulkan engine; not Three.js/WebGL, not software-drawn placeholders.
- A player-controlled protagonist can move and perform real supported gameplay actions in an actual Origins environment.
- Character animation, camera, collision, AI/gameplay loop, save/load, and the required campaign content function for the claimed release scope.
- No forbidden compatibility runtime, streaming dependency, or hidden external PC process is present.
- Repeatable clean ARM64 release build, signing verification, APK/AAB inspection, dependency/SBOM/licence review, crash-free device test evidence, gameplay capture, artifact hash, and release notes.
- Any feature not implemented is explicitly marked incomplete. Do not label a vertical slice as the complete game.

## Public release and licensing
The public release may include SiwaDroid's original source, build scripts, documentation, notices, and binaries that are legally distributable. It must not include Ubisoft's proprietary game files or assets. Require users to supply their own legally obtained game installation. Check every dependency licence and include notices. Do not publish signing keys, tokens, Drive credentials, private data, or user-specific Drive links.

## Agent work-loop / no false completion
Continue the current authorized work session through independent tasks and test/fix cycles, rather than stopping at a plan. Use GitHub Actions to build and test each branch after commits. Do not claim indefinite background execution: when this AI Studio session ends, work only resumes when explicitly run again or through a configured workflow. Never claim a public release until the acceptance criteria pass. If device-only acceptance cannot be performed in the cloud, produce the exact APK, installation steps, test checklist, and evidence capture instructions, then clearly mark release as awaiting physical-device verification.

## Track identity: Track B — independent Fuzzy-inspired experiment
Branch: `track-b-fuzzy-native-runtime`.

This is a separate experimental native-runtime workstream inspired by the Fuzzy Android port architecture. Preserve its existing renderer, Android shell, Oodle/Origins v2 tooling, Forge reconnaissance scripts, tests, notebook, and asset-export recovery notes. Do not merge Track B into Track A, rewrite Track A, or treat the Fuzzy reference as proof of compatibility with Origins. Validate every borrowed architectural idea against the real Origins formats and the POCO X7 target. Keep experimental changes isolated and document which findings are reusable by Track A. The legacy `.github/workflows/playable-runtime.yml` builds a compatibility-runtime artifact and is not a valid native release workflow. Never use that artifact as the native game.

### Track B-specific first tasks
1. Read `docs/ASSET_EXPORT_RECOVERY_2026-12-26.md` and the current Colab notebook before touching exports.
2. Audit each Drive export ZIP and its sibling `origins-decoded-v2-assets.zip.manifest.jsonl` independently. Do not assume any previously reported ZIP is intact.
3. Verify the Havok TAG0/SDKV20160200 records using real section-boundary rules and parser tests. Do not use adjacent-signature offsets as proven boundaries.
4. Separate collision/physics Tagfiles from visual mesh, skeleton, animation and material resources.
5. Demonstrate one verified Origins render asset through the existing native renderer before extending to additional content.

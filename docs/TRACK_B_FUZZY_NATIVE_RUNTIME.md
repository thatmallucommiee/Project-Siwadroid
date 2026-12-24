# Track B — Fuzzy-Inspired Native Android Runtime

**Branch:** `track-b-fuzzy-native-runtime`  
**Base:** `native-android-port-architecture`  
**Target:** Assassin's Creed Origins on POCO X7 5G (Dimensity 7300-Ultra, Mali-G615 MC2, 8 GB RAM, Android 16)  
**Status:** Experimental research and implementation track. This branch must not be merged into the main/Track A line until its work is independently reviewed.

## Mission

Investigate the engineering approach used by the Android project known as Fuzzy, then build and validate a separate SiwaDroid implementation track informed by verified findings.

The goal is not to copy Fuzzy's branding, binaries, proprietary code, assets, or undocumented assumptions. The goal is to identify the actual technical mechanisms behind its reported Android execution path and determine which ideas can lawfully and realistically be implemented for Origins.

## Isolation rules

- Work only on this branch for Track B.
- Do not modify `main` or Track A branches from this workstream.
- Do not replace or delete the existing compatibility-engine workflow.
- Keep experiments behind separate modules, build variants, and CI jobs.
- Do not merge experimental code into the release path until it builds, passes tests, and has a documented device result.
- Never treat CI compilation as proof of on-device operation.
- Do not redistribute Ubisoft game files, bypass DRM/authentication, or use leaked/proprietary source code.

## Evidence discipline

Every statement about Fuzzy must be classified as one of:

1. **Verified** — directly established by inspectable APK contents, reproducible runtime behaviour, developer-published source, or an attributable technical statement.
2. **Reported** — stated by the developer or a third-party investigator but not independently reproduced.
3. **Hypothesis** — a possible explanation that still needs evidence.

An ARM64 native library in an APK does not, by itself, prove that the original Windows game executable was recompiled for Android. A native launcher, a native engine, binary translation, compatibility components, and a hybrid design are distinct possibilities. Do not claim which one Fuzzy uses until binary and runtime evidence supports it.

## Existing baseline inherited from the architecture branch

The branch already contains an early Android/NDK/Vulkan prototype:

- Gradle Android app scaffold.
- JNI/native entry-point prototype.
- C++ engine host scaffold.
- Vulkan instance/device/swapchain and clear/present path.
- Early native renderer diagnostics.
- Origins asset-reconnaissance tools and documentation.

Known limitations:

- The renderer is not a complete scene renderer; no verified textured Origins mesh path exists.
- No Origins gameplay systems have been implemented.
- Mali-G615 on the reference phone has not yet passed a complete on-device acceptance test.
- The existing compatibility-engine APK is a separate legacy experiment and is not part of the native execution path.

## Investigation work packages

### B0 — Fuzzy APK and runtime reconnaissance

- Identify the exact APK/version under investigation and record its source and hash.
- Inspect package metadata, manifest, ABI splits, native libraries, ELF headers, imported symbols, bundled assets, shader caches, and dependency licences.
- Identify whether the package contains a game executable, a native engine, a translation layer, or a hybrid.
- Inspect process maps/logs and runtime-loaded libraries where legally and technically possible.
- Record graphics API calls and determine whether Vulkan is called directly by ARM64 code or reached through another layer.
- Identify the actual game-data interface and whether data is transformed offline or loaded directly.
- Separate developer claims from independently reproducible observations.

**Initial result:** The user-supplied APK was statically inspected. It identifies as `com.thegwchr.fuzzy` version `1.61.1`, ARM64-only. `libgtav.so` is an AArch64 native game engine library linked to `libfzvulkan.so`. The latter dynamically resolves Vulkan entry points from a system or custom driver library and references Adreno tooling. Hook libraries provide file-redirection and GSL allocator integration. The APK includes a launcher and game-data import/download workflow; it does not include a full game-data installation.

**Input SHA-256:** `faadd113ff4eeb51ed983ccb680c9426e51f426902ac9474020467b9b7c5cffa`

**Report:** `docs/FUZZY_APK_STATIC_ANALYSIS_1.61.1.md`

**Remaining B0 work:** APK provenance/signature verification against a developer-published reference, driver-selection flow tracing, pipeline-seed format identification, and runtime tracing in an isolated environment. The APK was not executed.

### B1 — SiwaDroid native baseline audit

- Build the current branch from a clean checkout.
- Inspect Gradle, NDK, CMake, JNI/native lifecycle, Vulkan setup, and CI workflows.
- Correct lifecycle and resource ownership defects before adding rendering features.
- Add structured startup diagnostics and explicit failure reporting.
- Confirm the APK contains only the intended ARM64 native components for this experimental build.
- Add a dependency/package audit that rejects accidental compatibility-runtime dependencies from the native variant.

**Current result:** CI built and verified the ARM64 debug APK on GitHub Actions (baseline run #38, commit `aa14a72`). The renderer now emits a startup Vulkan capability report covering device limits, queue properties, declared device-local heap capacity, selected optional-feature availability and Android surface bounds. Its Vulkan instance request is aligned to the manifest's Vulkan 1.0 minimum. The combined changes passed GitHub Actions run #51, including the Vulkan version-contract check, ARM64 APK build and payload verification. Artifact: `SiwaDroid-Native-Prototype-arm64` (run #51). These are CI/source results, not POCO X7 runtime results.

**Audit report:** `docs/TRACK_B_BASELINE_AUDIT.md`  
**POCO X7 test procedure:** `docs/TRACK_B_DEVICE_VALIDATION.md`

### B2 — Native platform and Mali Vulkan validation

- Use Android GameActivity/native app glue as the intended game lifecycle/input integration.
- Enumerate Vulkan physical devices, queues, formats, limits, and supported features at runtime.
- Record the exact Mali driver and Vulkan capability report on the POCO X7.
- Implement robust surface-loss, resize, pause/resume, memory-pressure, and swapchain-recreation handling.
- Render a triangle, depth-tested geometry, and a textured test mesh.
- Add frame-time, memory, and thermal telemetry.
- Avoid Adreno-only Turnip assumptions; use the Android Mali Vulkan driver and capability-gated features.

**Partial device evidence (24 Dec 2026):** A user-supplied POCO X7 screenshot's sampled centre colour (~RGB 11, 14, 24 after JPEG compression) closely matches the renderer's configured clear colour (RGB 9, 14, 23 in 8-bit UNORM). This is consistent with successful Vulkan clear/present at least once. It is not a full device acceptance test: driver diagnostics, 30-second stability and a rendered scene remain unverified.

**Exit:** repeatable on-device Vulkan scene with captured diagnostics.

### B3 — Asset ingestion proof

- Keep offline format research and conversion separate from the Android runtime.
- Use only user-supplied, lawfully obtained game data.
- Validate each Origins archive/index/compression format against actual test files.
- Produce a documented intermediate asset format for one static mesh and texture.
- Add parser tests, malformed-input tests, and fixture hashes.
- Load the converted test asset through a bounded native resource path.

**Exit:** one independently validated Origins-derived asset rendered by the native renderer on the phone. This is an asset proof, not a playable port.

### B4 — Native engine vertical slice

Implement only after B2 and B3 pass:

- Resource lifetime and streaming.
- Camera and transform systems.
- Static and skinned mesh support.
- Animation import and playback.
- Collision and character movement.
- Audio and input.
- A small test scene with a documented interaction loop.

**Exit:** a playable, limited native vertical slice with explicit feature boundaries.

## Native asset pipeline foundation

**Implemented on this branch:** SiwaMesh v1 is a bounded, versioned intermediate
static-mesh format. The host-side OBJ converter supports position/UV/normal
attributes, positive and negative indices, and polygon fan triangulation. The
reader/writer rejects unsupported headers, oversized counts, malformed payload
lengths, non-finite vertex values, and out-of-range indices. Unit tests cover
round trips and malformed inputs.

This is not a parser for Origins .forge archives. The Android Vulkan runtime does
not yet load SiwaMesh, and no Origins-derived asset has been rendered. The next
asset milestone is to connect a validated, user-owned source mesh to this
intermediate format, then add a bounded native loader and GPU upload path.

## Initial technical decisions

- Language: C++20 for engine/runtime code.
- Android integration: Kotlin/Java for platform services; GameActivity/native app glue for game lifecycle and input.
- Graphics: Android Vulkan with runtime capability detection.
- CPU target: ARM64.
- Reference GPU: Mali-G615 MC2.
- Build: Gradle + Android NDK + CMake.
- Asset pipeline: offline inspection/conversion first; read-only runtime loading after format validation.
- No remote gameplay streaming.
- No Windows compatibility runtime in the native Track B execution path.

These are SiwaDroid design decisions, not claims about Fuzzy's internal implementation.

## Current checklist

- [x] Create isolated Track B branch.
- [x] Preserve the existing native architecture prototype as the branch base.
- [x] Inspect user-supplied Fuzzy APK metadata and record SHA-256.
- [x] Complete initial APK/ELF dependency inventory.
- [x] Record initial verified/reported/hypothesis distinctions in the reconnaissance report.
- [x] Audit existing SiwaDroid native source and CI.
- [x] Build baseline ARM64 debug APK in GitHub Actions.
- [x] Verify APK payload contains the intended ARM64 native library and no compatibility-runtime payload.
- [x] Add startup Vulkan device-capability and Android surface diagnostics.\n- [x] Align Vulkan instance API request with the manifest's Vulkan 1.0 minimum.\n- [x] Pass CI validation for capability-report and API-version changes (run #51).
- [ ] Independently verify Fuzzy APK provenance/signature.
- [ ] Trace Fuzzy driver selection and Vulkan dispatch behavior at runtime.
- [ ] Validate Vulkan startup on the POCO X7.
- [ ] Render triangle and textured test mesh on Mali-G615.
- [ ] Prove one Origins-derived asset path.
- [ ] Build a small playable native vertical slice.

## Reporting format

Every progress report must state:

- **What changed**
- **Files and commit**
- **Build/test command**
- **Result**
- **Device tested or not tested**
- **Known failures**
- **Next blocking item**

Do not mark a task complete unless its stated test has actually passed.

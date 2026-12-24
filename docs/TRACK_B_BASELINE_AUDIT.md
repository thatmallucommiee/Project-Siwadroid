# Track B — Native Baseline Audit

**Branch:** `track-b-fuzzy-native-runtime`  
**Audit date:** 2026-12-24  
**Status:** Baseline and updated ARM64 CI builds verified. Vulkan capability diagnostics, Vulkan 1.0 minimum-version alignment and the CI version-contract check passed in workflow run #51. POCO X7 device validation has not been performed.

## Existing implementation

The branch's Android target is a GameActivity-based ARM64 APK. The native entry point uses GameActivity's native app glue. The renderer creates an Android Vulkan surface, selects a graphics/present queue, creates a logical device and swapchain, and clears/presents swapchain images.

The current rendering output is only a clear-color frame. There is no triangle pipeline, shader module, vertex/index buffer, depth buffer, material system, mesh loader, Origins asset loader, animation, audio or gameplay.

The CMake target currently compiles `android_main.cpp` and `vulkan_renderer.cpp`. The separate `EngineHost` and JNI bridge scaffolds are not linked into this app target; they are currently inactive prototype code. The app's active entry path is GameActivity/native app glue.

## Defects identified and changes made

### 1. Swapchain image layout tracking

**Finding:** Every acquired swapchain image was transitioned from `VK_IMAGE_LAYOUT_UNDEFINED` on every frame. Once an image has been presented, its tracked previous layout is `VK_IMAGE_LAYOUT_PRESENT_SRC_KHR`; repeatedly claiming `UNDEFINED` discards the actual layout history and is not a sound steady-state transition strategy.

**Change:** Added per-image layout tracking. New swapchain images begin as `UNDEFINED`; after a successful queue submission their tracked layout becomes `PRESENT_SRC_KHR`.

### 2. Swapchain recreation

**Finding:** `VK_ERROR_OUT_OF_DATE_KHR` and `VK_SUBOPTIMAL_KHR` previously caused frame failure without rebuilding the swapchain.

**Change:** Added a swapchain recreation path for out-of-date acquisition and out-of-date/suboptimal presentation. A suboptimal acquisition is allowed to complete its frame before recreation.

### 3. Vulkan feature negotiation

**Finding:** Fuzzy's developer reports a Mali device-creation crash fixed by removing requests for unused sparse-binding, geometry-shader and tessellation-shader features.

**Baseline status:** SiwaDroid's current device creation already requests no optional physical-device features. This is retained deliberately. Future renderer features must be queried and enabled only when actually required.

### 4. Android lifecycle and event polling

**Finding:** The original app state used one boolean for both resume and focus, and calculated the looper timeout before an inner event-draining loop. This made lifecycle transitions harder to reason about and could leave the loop blocking after processing a resume event.

**Change:** Resume and focus are now tracked separately. The native loop polls one event per outer iteration, recalculating its blocking behavior each time. A fatal renderer frame error is logged and the renderer is stopped rather than repeatedly submitting frames against a broken state.

### 5. CI branch isolation

**Finding:** The native prototype workflow originally triggered only for `native-android-port-architecture`; pushes to Track B would not automatically run its checks.

**Change:** Added `track-b-fuzzy-native-runtime` to push and pull-request branch filters.

### 6. Vulkan startup capability diagnostics

**Finding:** The renderer logged only the physical-device name, Vulkan API version, vendor ID and device ID. That was not enough to make a useful Mali compatibility assessment.

**Change:** Added a structured startup report for device type and driver version; key image, buffer and descriptor limits; graphics queue family/count/flags; device-extension count; device-local heap capacity; availability of geometry shader, tessellation shader, sparse binding and sampler anisotropy; and Android surface image/extent/format limits.

**Important interpretation:** Optional feature values are queried capability flags only; they are not enabled on the logical device. The reported device-local heap total is the size of Vulkan-declared device-local heaps, not free memory, a runtime memory budget, or guaranteed game-allocatable memory.

### 7. Vulkan API minimum alignment

**Finding:** The Android manifest declared Vulkan 1.0 as the required hardware version, while the native instance creation request asked for Vulkan 1.1.

**Change:** The renderer now requests Vulkan 1.0, matching the manifest. The current prototype uses Vulkan 1.0 core functionality plus the required Android surface and swapchain extensions; it does not currently depend on Vulkan 1.1 core features.

## Remaining baseline gaps

- Device launch and Vulkan clear presentation on POCO X7/Mali-G615 remain unverified.
- No Vulkan validation-layer run or Android GPU Inspector capture yet.
- The frame loop does not yet use Android Frame Pacing / Swappy or a measured pacing strategy.
- No touch/gamepad input callback is wired into engine input yet.
- No surface-loss recovery path; surface loss currently requires lifecycle/surface recreation.
- Startup Vulkan limits and declared device-local heap capacity are now logged; runtime free-memory budget, GPU/CPU utilization, frame-time and thermal telemetry remain absent.
- No triangle, depth, textured mesh or shader pipeline.
- `EngineHost` and JNI scaffolds need either deliberate integration or removal after the active app architecture is finalized.

## Changesets

- `2a969ec` — declare per-image layout tracking and swapchain recreation API.
- `676aad4` — implement layout tracking, swapchain recreation, optional-feature minimization and safer frame recording.
- `e232393` — enable the Track B CI workflow trigger.
- `4a0e8fe` — separate resume and focus state.
- `4d3d047` — make event polling recalculate after every event and stop after fatal frame errors.

## Validation status

- [x] Source review performed.
- [x] Swapchain layout tracking implemented.
- [x] Out-of-date/suboptimal swapchain recreation implemented.
- [x] Android resume/focus state separated.
- [x] CI push trigger added for Track B.
- [x] Baseline CI ARM64 build and APK verification passed on commit `aa14a72` (run #38).
- [x] CI validation of capability-report and Vulkan 1.0 alignment changes passed (run #44).\n- [x] CI Vulkan manifest/native version-contract check, ARM64 APK build and payload verification passed (run #51).
- [x] Add a repeatable POCO X7 installation and log-capture procedure (`docs/TRACK_B_DEVICE_VALIDATION.md`).
- [ ] POCO X7 app launch verified.
- [ ] Mali Vulkan clear/present verified.
- [ ] Triangle and textured-mesh rendering verified.

A source change is not considered complete until CI and the relevant device test pass.

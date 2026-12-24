# Native engine status

This directory contains the native ARM64 engine prototype. The active Android app uses GameActivity and a C++20 native entry point.

## Implemented in source and compiled by CI

- Android GameActivity native event loop and app lifecycle callbacks.
- Vulkan instance creation with Android surface extensions.
- Physical-device enumeration and selection of a graphics queue that can present to the Android surface.
- Logical device and swapchain creation.
- Command buffer, semaphore and fence setup.
- A shader-driven Vulkan triangle pipeline using a render pass, image views, framebuffers, embedded SPIR-V, and per-swapchain-image presentation semaphores (new source; validation build/device proof pending).
- A one-shot Android native-window diagnostic fallback if Vulkan initialization or frame presentation fails; it paints a visible Egypt-colour test card and logs the Vulkan failure.
- A 16 ms active event-poll interval to avoid the previous zero-timeout busy loop while the FIFO-present path is active.
- Swapchain out-of-date/suboptimal recovery path in source.
- Per-swapchain-image render-finished semaphores to avoid reusing a present-wait semaphore solely on the graphics-submit fence.
- ARM64-v8a shared-library packaging in the Android APK.
- Compatibility-runtime dependency scan in GitHub Actions.

The theme crash fix is included in commit 09217fcd. GitHub Actions run #12 completed successfully, including APK compilation and payload verification:
https://github.com/thatmallucommiee/Project-Siwadroid/actions/runs/51537848540

## Not yet verified or implemented

- The visible diagnostic fallback and new persistent session log path compile in CI but have not yet been confirmed on the POCO X7 5G.
- The primary Vulkan path still presents a flat clear colour only; the fallback is a one-shot CPU-drawn diagnostic card, not a Vulkan scene or game renderer.
- The POCO X7 has shown the native software diagnostic fallback, but the new Vulkan triangle path has not yet been validated on the device.
- Vulkan device selection, swapchain creation and clear presentation have not been device-verified on Mali-G615.
- The first shader-driven triangle pipeline is now in source; depth buffering, textured meshes, materials and GPU device validation remain outstanding.
- No Origins archive parser, asset converter or native asset loader yet.
- No scene graph, animation, physics, audio or gameplay.
- Swapchain recreation and per-image presentation synchronization are implemented in source but still require validation on the POCO X7/Mali-G615.

A green CI build proves source compilation and APK packaging only. It does not prove the app launches on the target phone or that the Vulkan clear is displayed correctly.

## Next gates

1. Install the CI APK on POCO X7, confirm `Download/SiwaDroid/logs/` contains a session `.log`, and inspect the recorded lifecycle/Vulkan milestones.
2. Validate swapchain recreation and per-image presentation synchronization under resize, pause/resume and surface loss on the POCO X7.
3. Add a Vulkan triangle and textured mesh sample.
4. Continue Origins asset reconnaissance with the host-side read-only inventory tool in tools/origins_asset_recon/.

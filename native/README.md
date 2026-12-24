# Native engine status

This directory contains the native ARM64 engine prototype. The active Android app uses GameActivity and a C++20 native entry point.

## Implemented in source and compiled by CI

- Android GameActivity native event loop and app lifecycle callbacks.
- Vulkan instance creation with Android surface extensions.
- Physical-device enumeration and selection of a graphics queue that can present to the Android surface.
- Logical device and swapchain creation.
- Command buffer, semaphore and fence setup.
- One clear-color render/present path using swapchain transfer-destination images.
- ARM64-v8a shared-library packaging in the Android APK.
- Compatibility-runtime dependency scan in GitHub Actions.

The theme crash fix is included in commit 09217fcd. GitHub Actions run #12 completed successfully, including APK compilation and payload verification:
https://github.com/thatmallucommiee/Project-Siwadroid/actions/runs/51537848540

## Not yet verified or implemented

- The app has not yet been confirmed running on the POCO X7 5G.
- Vulkan device selection, swapchain creation and clear presentation have not been device-verified on Mali-G615.
- No triangle, depth buffer, shader pipeline, material system or textured mesh yet.
- No Origins archive parser, asset converter or native asset loader yet.
- No scene graph, animation, physics, audio or gameplay.
- Swapchain recreation after out-of-date/suboptimal results is not implemented.

A green CI build proves source compilation and APK packaging only. It does not prove the app launches on the target phone or that the Vulkan clear is displayed correctly.

## Next gates

1. Install the CI APK on POCO X7 and capture native logs/device capability report.
2. Fix any device-specific surface/swapchain issues and implement robust swapchain recreation.
3. Add a Vulkan triangle and textured mesh sample.
4. Continue Origins asset reconnaissance with the host-side read-only inventory tool in tools/origins_asset_recon/.

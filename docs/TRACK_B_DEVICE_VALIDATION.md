# Track B — POCO X7 Vulkan Device Validation

**Target device:** POCO X7 5G, MediaTek Dimensity 7300-Ultra, Mali-G615 MC2, Android 16  
**Branch:** `track-b-fuzzy-native-runtime`  
**Purpose:** Validate the native Android shell, Vulkan initialization and clear/present path. This is not a game-playability test.

## Build to install

Use the ARM64 debug APK artifact named `SiwaDroid-Native-Prototype-arm64` from the latest successful **SiwaDroid Native Prototype** workflow run on this branch. Do not use an APK from an older run when validating a newer commit.

The package ID is `com.siwadroid.nativeapp`. The APK is a debug prototype and is not a release build.

## Windows / PowerShell test

1. Enable USB debugging on the POCO X7 and connect it to a PC with Android Platform Tools installed.
2. Download the workflow artifact and extract `app-debug.apk`.
3. Confirm that ADB sees the device:

   ```powershell
   adb devices
   ```

4. Install or replace the prototype:

   ```powershell
   adb install -r .\app-debug.apk
   ```

5. Clear old logs, launch SiwaDroid, and leave it in the foreground for at least 30 seconds:

   ```powershell
   adb logcat -c
   adb shell monkey -p com.siwadroid.nativeapp 1
   ```

6. Capture the native renderer log:

   ```powershell
   adb logcat -d -v time -s SiwaDroidNative:I > .\siwadroid-vulkan-log.txt
   ```

7. If the app exits, shows a blank screen, or reports an initialization failure, also capture the crash buffer:

   ```powershell
   adb logcat -b crash -d -v time > .\siwadroid-crash-log.txt
   ```

## Expected startup diagnostics

A successful renderer initialization should emit these log records:

- `Vulkan device:` — device name, API version, device type, driver version, vendor and device IDs.
- `Vulkan limits:` — image/buffer/descriptor limits and the sum of declared device-local heap sizes.
- `Vulkan queue:` — graphics/present queue family, queue count, flags and device-extension count.
- `Vulkan optional features available (not enabled):` — capability flags for geometry shaders, tessellation, sparse binding and sampler anisotropy.
- `Vulkan surface:` — image-count limits, extent limits and surface-format count.

The optional-feature line reports support only. Those features are not enabled by the current prototype.

The device-local heap value is Vulkan-declared heap capacity; it is not free RAM, free VRAM or a memory-budget measurement.

## Pass / fail criteria

**Pass for this milestone:**

- The APK installs and launches on the POCO X7.
- The native renderer initializes without an error.
- The app remains active for 30 seconds and displays the current clear-color output.
- All five diagnostic records are present in the captured log.
- No crash is recorded during the test.

**Fail / blocked:**

- Installation is rejected due to device feature compatibility.
- Vulkan instance, physical-device, surface, logical-device or swapchain initialization fails.
- The process crashes or the renderer stops before the clear/present loop remains stable.
- Required diagnostic records are missing.

Record the exact failure line and attach the relevant log. Do not report this milestone as passed based only on a successful CI build.

## Current scope boundary

The current output is a Vulkan clear-color frame. It is not an Origins renderer and does not contain Origins assets, a triangle pipeline, a textured mesh, gameplay or a playable game build. Successful completion of this test validates only the Android/Vulkan platform baseline.


## GameActivity JNI startup failure

If launch fails with:

`UnsatisfiedLinkError: No implementation found for ... GameActivity.initializeNativeCode(...)`

the Java GameActivity class was reached, but its JNI implementation was not retained/resolved in the app's native shared library. The native target links GameActivity's Prefab static archive; because the application does not call this Java-native entry point from C++, the linker may discard the object that defines it.

Track B now applies the Android GameActivity documented linker workaround in `native/CMakeLists.txt`:

```cmake
set(CMAKE_SHARED_LINKER_FLAGS
    "${CMAKE_SHARED_LINKER_FLAGS} -u Java_com_google_androidgamesdk_GameActivity_initializeNativeCode"
)
```

Install an APK built from the commit containing this change. Do not test an older artifact. If the same exception persists, capture the crash buffer and inspect the final shared library's exported/dynamic symbols for `Java_com_google_androidgamesdk_GameActivity_initializeNativeCode`; also confirm that the installed APK contains `lib/arm64-v8a/libsiwadroid_native.so`. This fix addresses the reported JNI symbol-resolution failure only; it does not establish Vulkan or game-rendering success.


## Visual confirmation received — 24 December 2026

A user-supplied POCO X7 screenshot shows a uniform dark navy app surface. A sampled centre pixel is approximately RGB (11, 14, 24) after screenshot JPEG compression. The renderer's current `VkClearColorValue` is (0.035, 0.055, 0.09, 1.0), corresponding to approximately RGB (9, 14, 23) in 8-bit UNORM output.

This close match is consistent with the native renderer clearing a swapchain image and presenting it. It is strong visual evidence that the app passed the earlier GameActivity JNI failure and displayed the current Vulkan clear-color output at least once. The apparently frozen/blank screen is the expected output of this clear-only prototype: there is no graphics pipeline, triangle, mesh, HUD or game scene yet.

**Evidence boundary:** a still screenshot cannot establish 30-second stability, report the selected Mali driver/device properties, or rule out later frame-loop failure. The full device acceptance criteria above remain open until runtime logs or a longer observable test are available.

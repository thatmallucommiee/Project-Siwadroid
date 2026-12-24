# Fuzzy APK — Direct Static Analysis Report

**Input file:** `game_android_final.apk`  
**APK size:** 81,270,491 bytes (77.51 MiB)  
**SHA-256:** `faadd113ff4eeb51ed983ccb680c9426e51f426902ac9474020467b9b7c5cffa`  
**Package:** `com.thegwchr.fuzzy`  
**Version:** `1.61.1` (versionCode 2)  
**Minimum Android API:** 30  
**Target Android API:** 36  
**ABI packaged:** ARM64 only (`arm64-v8a`)  
**Analysis type:** Static inspection only. The APK was not installed or executed.

## 1. High-confidence facts from this exact APK

- The package manifest identifies the app as `com.thegwchr.fuzzy`, label `Grand Theft Auto V`, version `1.61.1`.
- It contains one ARM64 ABI directory and six native shared libraries.
- The largest native library is `libgtav.so`, 70,893,616 bytes (about 67.6 MiB).
- `libgtav.so` is an ELF64 AArch64 shared object, SONAME `libgtav.so`.
- `libgtav.so` has a direct dynamic dependency on `libfzvulkan.so`, plus Android system libraries and `libaaudio.so`.
- `libgtav.so` exports JNI entry points named for `com.thegwchr.fuzzy.GTAVNativeActivity`, including touch-control, refresh-rate, text-input, online-session and crash-relay functions.
- `libgtav.so` imports Android asset-manager functions such as `AAssetManager_open`, `AAsset_read` and `AAsset_close`, and imports Vulkan memory, surface, swapchain and shader functions.
- The manifest declares a separate `:game` process for `GTAVNativeActivity` and sets `android.app.lib_name` to `gtav`.
- The manifest marks the application as debuggable and sets `extractNativeLibs=false`.
- The APK includes launcher/UI/touch resources and a 2,080,524-byte file named `assets/pipeline-seed.list` beginning with magic bytes `GVPL`. Its format and use have not been reverse-engineered.
- DEX strings show explicit game-data location/import/download flows, a game-data verification/repair flow, Vulkan driver import/removal UI, and environment variable names including `GTAV_GAME_DIR`, `GTAV_USER_DIR` and `GTAV_VULKAN_DRIVER`.

## 2. Native library inventory

| Library | Uncompressed size | Observed role from ELF metadata and strings |
|---|---:|---|
| `libgtav.so` | 70,893,616 B | Main ARM64 game engine/runtime; Android JNI integration; Vulkan calls |
| `libfzvulkan.so` | 339,512 B | Vulkan dispatch/loader shim; resolves Vulkan entry points from a system or selected driver library |
| `libhook_impl.so` | 251,440 B | Shared hook implementation used by the loader and helper libraries |
| `libfile_redirect_hook.so` | 4,184 B | Exports an intercepted `fopen` entry point; strings indicate file-path redirection |
| `libgsl_alloc_hook.so` | 4,496 B | Exports GSL allocation/free hook functions |
| `libmain_hook.so` | 4,400 B | Exports Android dynamic-loader hook entry points |

All six are ELF64 little-endian AArch64 shared objects. This proves the APK packages native ARM64 code; it does not reveal the complete provenance or source history of that code.

## 3. The Vulkan path — strongest useful finding

`libgtav.so` depends on `libfzvulkan.so`, not directly on a packaged `libvulkan.so`.

Static strings and symbols in `libfzvulkan.so` show:

- Vulkan API entry points are exported by `libfzvulkan.so`.
- It dynamically loads a Vulkan implementation and resolves function pointers with `dlopen`/`dlsym`.
- It contains references to `libvulkan.so` and `/system/lib64/libvulkan.so`.
- It references `adrenotools_open_libvulkan`.
- It logs which Vulkan driver was selected and how many entry points were acquired.
- It contains an error path for failure to open a custom driver and a separate error path for failure to load the system Vulkan library.

**Interpretation:** `libfzvulkan.so` is best described as a Vulkan loader/dispatch or forwarding shim that selects/loads a driver and exposes Vulkan entry points to the game engine. The strings support a custom-driver path as well as a system-driver path. It should not be casually described as the GPU driver itself.

The exact driver-selection algorithm, supported driver-pack format, and complete Vulkan function coverage have not been established from strings alone.

## 4. Hook and memory integration

The hook library contains strings and symbols for:

- `android_dlopen_ext` and Android linker namespace operations.
- Loading a custom driver and falling back to the default driver.
- Applying the file-redirection and GSL allocation hooks.
- GSL allocation/free entry points.
- Redirecting `fopen` paths.

This indicates a deliberate Android dynamic-linker integration layer rather than a simple standalone game library. The exact hook installation order, interception scope and runtime behavior still require controlled execution tracing.

## 5. Android app architecture visible in the manifest and DEX

The APK declares:

- `LauncherActivity` as the launcher activity.
- `GTAVNativeActivity` in a separate `:game` process.
- A `DownloadService` foreground service.
- An update activity and install-result receiver.
- Optional gamepad and Vulkan hardware features.
- A minimum Android API of 30 and target API of 36.

The DEX contains game-data selection, import, download, update, verification and repair workflows. It also exposes user-facing Vulkan driver import/removal controls. These are consistent with an Android launcher plus a separate native game process and externally stored game data.

The APK does not contain a complete multi-gigabyte GTA V installation. Its largest payload is the native engine library; the next major payload is a touch-control atlas. Game data is managed separately by the launcher.

## 6. Signing and trust observations

The APK contains JAR-signature metadata under `META-INF`. The embedded certificate is self-signed and identifies its subject as:

`C=CN, O=GTAV Source, CN=Android Debug`

Certificate SHA-256 fingerprint:

`28:B0:54:BC:29:F9:C9:ED:28:10:58:7E:DE:E6:7A:3E:19:DF:31:F5:C9:C1:1B:F1:17:22:49:03:F5:09:6B:0B`

The manifest's `debuggable=true` flag and the debug-style certificate mean this file should not be treated as a production-authenticated release solely on the basis of its package name or filename. The certificate does not establish who supplied the APK or whether it is an official developer build. Do not install it on a primary device merely because static inspection found plausible native components.

## 7. What this means for SiwaDroid Track B

### Transferable engineering ideas

1. **Separate the game-facing Vulkan ABI from driver loading.** A dedicated dispatch layer can keep the engine linked against a stable internal entry-point surface while selecting the system driver or a compatible custom driver at runtime.
2. **Keep custom driver support optional.** For the POCO X7's Mali-G615, the default system Vulkan driver is the first path to validate. Do not assume Adreno-specific custom driver packs apply to Mali.
3. **Treat the Android linker as an explicit subsystem.** Library namespaces, load order, symbol resolution and fallback behavior need diagnostics and test coverage.
4. **Keep file redirection narrow and observable.** The observed `fopen` hook suggests path adaptation between game expectations and Android storage. SiwaDroid should implement a documented, least-privilege data-root mapping, not copy unknown hooks.
5. **Instrument allocation hooks and memory budgets.** Fuzzy's allocation hook names show an explicit integration point for the engine allocator. SiwaDroid should build its own measurable allocator and memory telemetry.
6. **Separate launcher and game process.** This can isolate the native runtime from UI/download work, but process lifecycle, shared storage and crash reporting must be designed deliberately.
7. **Treat pipeline seed data as an optimization, not proof of a renderer.** The presence of a seed file does not establish how pipelines are generated, cached or invalidated.

### Do not copy

- Fuzzy's proprietary `libgtav.so` or other binaries.
- Decompiled proprietary implementation code.
- Unknown hook offsets or undocumented patching logic.
- Commercial game assets or data.
- Any authentication/DRM bypass.

Use the findings to design independently implemented SiwaDroid components. This report does not authorize or recommend transplanting Fuzzy binaries into SiwaDroid.

## 8. Unresolved questions

- What exact source lineage produced `libgtav.so`?
- Is the engine rebuilt from a source tree, adapted from another native port, or generated through another process? The APK alone does not answer this.
- What precise functions does `libfzvulkan.so` wrap, and what is its custom-driver metadata schema?
- How does the launcher select system versus imported drivers on Mali and Adreno?
- What are the exact file-redirection rules and game-data manifest/hash rules?
- What does the `GVPL` pipeline seed format encode?
- What are the runtime process maps, loaded library paths, actual GPU/driver identity and Vulkan API version on device?

## 9. Next investigation tasks

- [ ] Obtain developer-confirmed provenance/version for this exact APK.
- [ ] Compare certificate fingerprint with a developer-published fingerprint, if one exists.
- [ ] Decode the launcher DEX control flow for library loading and driver selection.
- [ ] Map `libfzvulkan.so` exported Vulkan entry points against the Vulkan 1.3 core and extension surface.
- [ ] Identify the `GVPL` file header and record layout without redistributing its contents.
- [ ] Inspect custom driver ZIP metadata schema from documented public material or a user-provided sample.
- [ ] Perform runtime tracing only in an isolated test environment and only with lawful game data.
- [ ] Validate SiwaDroid's own system-driver path on Mali-G615.

## 10. Reproducibility

This report was generated from the uploaded APK using ZIP inventory, Android binary-manifest parsing, ELF header/dynamic-symbol inspection, and string extraction. No APK code was executed. The uploaded APK was not committed to the SiwaDroid repository.

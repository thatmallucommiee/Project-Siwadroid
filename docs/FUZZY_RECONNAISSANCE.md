# Fuzzy Port — Initial Technical Reconnaissance

**Subject:** Project Fuzzy / thegwchr Android GTA V port  
**Package reported by third-party static inspection:** `com.thegwchr.fuzzy`  
**Primary developer channel:** https://t.me/thegooneralwheelchair  
**Status:** Preliminary; no APK binary has yet been independently acquired and hashed by SiwaDroid.

## Executive finding

The available evidence supports treating Fuzzy as a native ARM64 Android game port, not a conventional Winlator/Wine/Box64 launch of the Windows executable. The developer explicitly describes its executable and rendering as native. A third-party static APK inspection reports ARM64 native game-engine code and helper libraries. The exact process by which the original game engine became an Android ARM64 executable is not publicly established by the material reviewed so far.

Do not describe it as a clean recompile of public Rockstar source. No complete public Fuzzy engine source or reproducible build recipe has been located.

## Evidence ledger

### Direct developer statements and changelogs

Source: https://t.me/s/thegooneralwheelchair/196

The developer states:
- Touch controls are native.
- Rendering is native.
- The executable is native.
- Mali GPUs are supported.

The same channel reports engineering work including:
- Memory exhaustion and aggressive swapping on 8 GB devices were reported as fixed.
- Mission-specific touch input and camera-positioning defects were addressed.
- CSM grass batching and adaptive depth-of-field work.
- Vulkan shader-pipeline cache updates.
- Touch controls moved from a conventional overlay into the renderer/swapchain.
- A Mali Vulkan device-creation crash was fixed by no longer requesting unused sparse-binding, geometry-shader and tessellation-shader features.
- A texture-streaming memory-corruption issue and a 64 KB virtual-heap alignment issue were fixed.
- A periodic frame-time spike was addressed by moving Android battery polling off the UI thread.
- A swapchain failure on devices exposing more than eight images was addressed.
- Vulkan timeout crashes during heavy loading/shader hitches were addressed.

These are developer-reported changes. They are not independently reproduced by SiwaDroid yet.

Additional direct channel source: https://t.me/s/thegooneralwheelchair/268

### Third-party APK static inspection

Source: https://www.ccaster.com/gta-5-android-apk-online-mode-truth/

The report describes a roughly 77 MB APK, package `com.thegwchr.fuzzy`, version 1.61.1, containing roughly 71 MB of ARM64 native engine code and helper libraries. It reports:
- A native ARM64 game engine.
- Vulkan-related graphics components and a shader pipeline cache.
- Touch-control layouts and launcher resources.
- Helper libraries for file-path redirection and custom graphics-driver loading.
- Separate game-data download/package rather than the complete game embedded in the APK.

Important limitation: the article says the APK was inspected statically and was not installed or executed by its author. Its claims must not be treated as a runtime trace or independent proof of gameplay quality. The APK itself still needs direct acquisition, hashing and ELF inspection.

An APK metadata listing also reports native libraries named `libgtav.so`, `libfzvulkan.so`, `libfile_redirect_hook.so`, `libgsl_alloc_hook.so`, `libhook_impl.so` and `libmain_hook.so`: https://apktrusted.com/appinfo/thegwchr-fuzzy-dIqNRr93CyJtUMNvbl9tmU. Treat this as a secondary inventory until independently checked against the exact APK.

### Graphics path and Mali implications

A third-party driver guide reports that Fuzzy requires Vulkan 1.3 or newer, uses Vulkan as its graphics path, and uses `libadrenotools` to load custom drivers on Adreno devices. Mali devices use the system Vulkan driver rather than those Adreno driver packages: https://gtavlite.github.io/driver/

The developer's own channel specifically advises Mali users with Vulkan 1.3 system drivers to remain on the system driver and not use PanVK. The developer also reports fixing a Mali device-creation crash by avoiding optional Vulkan features the game did not use.

For SiwaDroid's POCO X7 (Mali-G615 MC2), the transferable lesson is capability-driven Vulkan initialization and strict feature negotiation, not importing Turnip or Adreno driver packs.

## Architecture inferred so far

The strongest supported high-level model is:

```text
Android launcher / platform integration
        |
        +-- native ARM64 game-engine library
        |
        +-- file/data path integration
        |
        +-- Vulkan graphics implementation
        |       |
        |       +-- system Vulkan driver on Mali
        |       +-- optional custom driver loader on supported Adreno devices
        |
        +-- touch/controller integration
        |
        +-- external game-data directory
```

This is a working model assembled from developer statements and third-party package inspection. It is not a confirmed source-level component diagram.

## What remains unknown

- The exact origin and provenance of the ARM64 game-engine binary.
- Whether the game engine was recompiled from a source tree, adapted from another native port, or produced by another lawful or unlawful process.
- The exact source revisions and patches used by the Fuzzy developer.
- The internal ABI between launcher, native game engine, Vulkan component and helper libraries.
- Whether Fuzzy uses a custom renderer, a native Vulkan implementation, a D3D-to-Vulkan layer, or multiple paths in different builds. Public statements alone do not settle this.
- The full game-data conversion and packaging pipeline.
- The precise scope of the custom file-redirection, memory-allocation and driver-loading hooks.
- A reproducible source build and independent runtime traces.

## Do not conflate these projects

- **Fuzzy / thegwchr:** package `com.thegwchr.fuzzy`; developer channel above.
- **XHYN V Reborn:** a separate project explicitly based on a Chinese Android port. Its public repository documents an ARM64 `libgtav.so` runtime and DXVK graphics translation, but that is not proof of Fuzzy's internal implementation: https://github.com/XHYN-PH/XHYN-V-reborn
- **M0jso / Paralympics Productions:** a separate announced native Android/Switch effort that was reported canceled after a cease-and-desist. Do not assume it is the same project as Fuzzy: https://www.techpowerup.com/353212/take-two-sends-cease-and-desist-to-gta-5-switch-port-modder-android-version-canceled

## SiwaDroid implementation lessons

1. Keep CPU execution, graphics API translation, Android integration and asset loading as separate architectural questions.
2. Build and validate a native ARM64 platform shell before attempting game integration.
3. Query Vulkan features and extensions at runtime; request only what the renderer actually uses.
4. Treat Mali as a first-class target with its own driver capabilities; do not use Adreno-only driver solutions.
5. Implement robust texture streaming, alignment-safe allocations and bounded memory budgets from the beginning.
6. Render touch controls in the engine's own render path when appropriate, rather than assuming an Android UI overlay is sufficient.
7. Use shader/pipeline caches, but version them against GPU, driver, shader and renderer identity.
8. Keep all game-data access read-only and user-supplied; do not bundle or redistribute commercial game assets.
9. Do not copy proprietary engine code, private binaries, undocumented patch offsets or DRM/authentication workarounds.
10. Do not claim that Fuzzy's exact internal method is known until the APK and runtime are independently inspected.

## Next evidence-gathering tasks

- [ ] Obtain the exact Fuzzy APK from a verifiable primary source, without installing it on the primary phone.
- [ ] Record SHA-256, package metadata, signing certificate and ABI inventory.
- [ ] Extract and inspect ELF headers, dynamic dependencies, exported/imported symbols and build IDs.
- [ ] Identify Vulkan entry points and loaded graphics libraries.
- [ ] Inspect Android manifest, SDL/native entry points and file-access mechanisms.
- [ ] Capture runtime logs and loaded-library maps in an isolated test environment if a lawful, safe test copy is available.
- [ ] Compare Fuzzy's observed Vulkan feature requests with SiwaDroid's current renderer.
- [ ] Update the evidence ledger with exact build identifiers and reproducible observations.

## Source list

- Developer channel, Fuzzy claims and update notes: https://t.me/s/thegooneralwheelchair/196
- Developer channel, Mali and Vulkan fixes: https://t.me/s/thegooneralwheelchair/268
- Third-party APK static inspection: https://www.ccaster.com/gta-5-android-apk-online-mode-truth/
- Third-party Vulkan driver guide: https://gtavlite.github.io/driver/
- Separate XHYN V Reborn source documentation: https://github.com/XHYN-PH/XHYN-V-reborn

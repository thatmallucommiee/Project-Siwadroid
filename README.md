# Project SiwaDroid

**SiwaDroid's target is Assassin's Creed Origins running locally as native ARM64 Android code.**

## Non-negotiable product requirement

No Winlator, Wine, Box64, Proton, FEX, QEMU, Windows compatibility layer or remote gameplay streaming in the native execution path. The existing alpha.5 APK is a legacy compatibility experiment and is not the native-port foundation.

## Current engineering status

The native Android app, GameActivity event loop and Vulkan clear/present prototype are present on branch `native-android-port-architecture`. GitHub Actions run #12 successfully compiled and packaged the ARM64 APK after the AppCompat theme fix. The APK has not yet been verified on the POCO X7; no triangle, Origins asset, or gameplay has been demonstrated.

No playable native Origins build exists yet.

## Architecture and roadmap

- `docs/NATIVE_ANDROID_PORT_ARCHITECTURE.md` — native-only architecture and subsystem boundaries.
- `docs/NATIVE_PORT_ROADMAP.md` — phase-by-phase execution plan, exit gates and initial task backlog.
- `docs/decisions/ADR-0001-native-only-port.md` — accepted native-only architecture decision.
- `docs/NATIVE_PORT_ROADMAP.md` — phased plan, exit gates and first execution backlog.
- `docs/IMPLEMENTATION_CHECKLIST.md` — evidence-based implementation status.
- `native/README.md` — exact scope of the initial native engine scaffold.
- `native/` — C++20 GameActivity entry point and Vulkan clear/present prototype.
- `docs/ORIGINS_ASSET_RECONNAISSANCE.md` — public format-tool research and M0 plan.
- `tools/origins_asset_recon/` — read-only local Origins file inventory and tests.
- `android-shell/src/main/java/com/siwadroid/nativebridge/NativeEngine.kt` — temporary native bridge declaration.

## Target device

- POCO X7 5G
- MediaTek Dimensity 7300-Ultra
- Mali-G615 MC2
- 8 GB RAM
- Android 16
- ARM64

These specifications define the reference test device; they do not prove performance or game compatibility.

## Development order

1. Run the read-only Origins asset inventory and inspect the local report.
2. Complete on-device verification of the existing Vulkan clear renderer.
3. Implement the Vulkan triangle/textured-mesh renderer.
3. Verified asset conversion and native resource loading.
4. Native scene, character and animation.
5. Playable gameplay vertical slice.
6. Origins systems/content expansion and release qualification.

Each phase has a measurable exit gate. Do not build large gameplay systems on top of unverified asset assumptions.

## Legacy compatibility experiment

The old alpha.5 build and `.github/workflows/playable-runtime.yml` are retained only as historical compatibility research. They include a Windows compatibility runtime and violate the native-only target. They must not be dependencies of the native APK.

## Legal and asset handling

Use only the user's legally obtained game files. Keep original and extracted commercial game assets out of Git and public APKs. Review licences before reusing external tools or source code. Do not bypass DRM, account authentication or ownership checks.

A green CI build proves compilation and packaging only. Native rendering, asset loading and gameplay each require tests on the reference phone.

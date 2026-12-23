# Project SiwaDroid

**SiwaDroid is a dedicated Android application for running Assassin's Creed Origins on Android.** It is not intended to be a general Windows-app launcher or a desktop emulator interface.

## Product boundary

The APK should open directly into the Origins experience: game-install detection, launch, game-specific settings, touch/controller controls and performance information. It should not expose a generic desktop, a general-purpose app library, or installer shortcuts unrelated to the game.

The Windows PC build still needs a compatibility runtime on Android. The current experimental engine uses an upstream Android compatibility stack with Box64, Wine, Vortek, Gladio, DXVK and audio/input components. Those are execution technologies behind the app; they are not the product interface. This is not a native Android recompilation of Origins.

**Current status:** the repository now contains a SiwaDroid-owned Origins-only launcher. It bypasses upstream fragment restoration while retaining the pinned engine's first-run rootfs installer, creates the Origins container automatically, generates a dedicated touch profile, validates the executable and non-empty `DataPC*.forge` archives, and launches the game through the upstream X server activity. The reported fragment-container crash and the earlier basename path bug have source-level fixes. The ARM64 alpha.5 build is CI-verified and uploaded. Its source and package checks pass; phone runtime and game compatibility remain unverified. Neither runtime startup nor game playability has been proven on the phone.

## Target device

- POCO X7 5G
- MediaTek Dimensity 7300-Ultra
- Mali-G615 MC2
- 8 GB RAM
- Android 16
- ARM64 runtime target

The game files are not included. The game folder reported during device testing is:

`Download/ACOrigins/Assassins Creed Origins/`

The generated profile targets:

`D:/ACOrigins/Assassins Creed Origins/ACOrigins.exe`

Game ownership, activation and any required official authentication remain the user's responsibility. SiwaDroid does not distribute game data or bypass DRM, account checks or entitlement checks.

## Repository layout

- `.github/workflows/playable-runtime.yml` — reproducible ARM64 engine build and APK verification.
- `tools/prepare_siwadroid_runtime.py` — applies the SiwaDroid identity, Origins profile, launch-path hardening and branding to the pinned engine source.
- `branding/` — canonical launcher artwork and Android icon resources.
- `engine-shell/OriginsActivity.java` — dedicated launcher, first-run runtime bootstrap handoff, game-folder selection/validation, Origins profile creation, settings and direct launch.
- `android-shell/` — reusable Android input, controller and game-folder discovery primitives retained from the earlier prototype. The shipped engine uses its own upstream guest-input path; these prototype classes are not the current input transport.
- `runtime/components.json` — machine-readable runtime component inventory and validation state.
- `docs/PRODUCT_PLAN.md` — product definition and implementation sequence.
- `docs/PLAYABLE_ENGINE.md` — current engine base, build details and test gates.
- `docs/THIRD_PARTY_NOTICES.md` and `licenses/` — dependency notices and licence texts.

The old dashboard app, standalone Vulkan cube and incomplete parallel rootfs installer have been removed. They were not part of the APK built by the full-engine workflow.

## Build and validation

Run the **SiwaDroid Origins APK Build** workflow. It checks out a pinned engine source revision, applies the repository-owned patch, builds an ARM64 APK, verifies package identity/signature/alignment and checks that the runtime components and SiwaDroid icon are packaged.

A green workflow means compile/package checks passed. It does **not** prove that Android can start the runtime, that the Mali graphics path works, or that Origins reaches gameplay. Those are separate device acceptance gates in `docs/IMPLEMENTATION_CHECKLIST.md`.

No commercial game files, cracks, DRM-bypass components or unlicensed third-party binaries belong in this repository.

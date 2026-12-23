# SiwaDroid runtime architecture

## Product boundary

SiwaDroid is an Origins-specific Android application. The target APK has one game library entry, one game setup flow and one Play action. The user-facing app must not expose a generic Windows desktop, container manager or unrelated installer shortcuts.

Origins remains a Windows PC executable. Running it on Android requires compatibility technology unless a separate native Android port is produced. The current prototype uses a pinned upstream Android compatibility engine; the SiwaDroid-owned Origins launcher calls the engine through its internal XServerDisplayActivity launch path.

## Intended layers

1. **SiwaDroid Android shell** — launcher, game-folder selection, install validation, game settings, touch controls and a minimal diagnostics/error view.
2. **Origins profile and launch adapter** — resolves the selected game folder, applies the Origins container configuration, passes an absolute executable path and working directory, starts and monitors a session.
3. **Compatibility execution** — Android host process management, app-private Linux/glibc rootfs, Box64 x86-64 translation and Wine Windows API implementation.
4. **Graphics bridge** — Vortek mediates guest Vulkan work to the Android Vulkan driver; Gladio provides the selected OpenGL path; DXVK translates D3D11 to Vulkan.
5. **Audio and input adapters** — guest audio output, Android touch input, physical controllers and focus/lifecycle handling.

The current delivery uses a SiwaDroid-owned launcher for layer 1 and the pinned upstream app for the compatibility services. Launcher mode bypasses upstream fragment/navigation creation but retains the RootFSInstaller bootstrap. The runtime layers are not evidence of a native game port.

## Current execution path

The pinned engine is based on `brunodev85/winlator-app` commit `94a5a4ee02a775705d421fa45f05110baf4bcf0d`.

- Android host runs with Bionic and the vendor Mali Vulkan driver.
- Guest Linux userspace uses glibc inside the app-private rootfs.
- Box64 translates x86-64 Linux userspace instructions on the ARM64 host.
- Wine implements the Windows API expected by the x86-64 game.
- Vortek bridges guest Vulkan requests through Android-side IPC.
- DXVK handles the D3D11-to-Vulkan translation path.
- Upstream audio and guest-input components connect the session to Android.

Do not copy Android Bionic driver libraries into the glibc rootfs. The graphics bridge exists to mediate that boundary.

## Origins profile and paths

Reference device: POCO X7 5G, Dimensity 7300-Ultra, Mali-G615 MC2, 8 GB RAM, Android 16.

Initial settings are 960×540, Box64 PERFORMANCE, Vortek 3.0, Gladio 1.2 and DXVK 2.4.1. They remain provisional until tested on the phone.

The user-reported game directory is `Download/ACOrigins/Assassins Creed Origins/`. The corresponding Downloads-drive path is `D:/ACOrigins/Assassins Creed Origins/ACOrigins.exe`. The launcher requests All files access, persists a SAF tree grant, resolves primary shared-storage document IDs to a host filesystem path, validates `ACOrigins.exe` and non-empty `DataPC*.forge` archives, and starts the executable through the Downloads drive mapping. This filesystem bridge has not yet been verified on the reference phone.

## Input architecture

Reusable prototype code retained under `android-shell/src/main/java/com/siwadroid/`:
- `GameInputBridge`: normalised action and axis events.
- `AndroidController`: Android physical gamepad mapping.
- `VirtualJoystickView`: touch joystick/control primitive.
- `GameLibraryStore`: bounded SAF directory scan for `ACOrigins.exe`.

The shipped launcher generates a ControlsProfile using upstream ControlElement bindings (WASD stick, mouse camera trackpad and game actions) and attaches it to direct X-server launches. The upstream engine also handles Android external controllers. The separate `android-shell/` bridge classes remain prototype code and are not the transport used by the current APK. Actual in-game response still requires device testing.

## Build and legal boundaries

The build uses pinned sources and must retain third-party notices. See `docs/THIRD_PARTY_NOTICES.md` and `licenses/`. The APK must not include commercial game files, cracks or DRM-bypass components. Each runtime payload has its own architecture and licence requirements.

## Playable definition

Do not call SiwaDroid playable until the reference phone passes runtime setup, Box64 and Wine smoke tests, Mali Vulkan/DXVK sample rendering, Origins title/gameplay launch, touch/controller/audio/save checks and a sustained session without fatal crashes or uncontrolled thermal/memory failure.

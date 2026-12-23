# Retained Android shell primitives

These files were salvaged from the earlier SiwaDroid prototype because they contain useful single-game Android building blocks:

- `GameInputBridge` — normalised press/release and axis events.
- `AndroidController` — physical Android gamepad mapping into the bridge.
- `VirtualJoystickView` — touch joystick/control view.
- `GameLibraryStore` — bounded Storage Access Framework scan for `ACOrigins.exe`.
- `GameInputBridgeTest` — unit test for the pure input bridge.

They are **not yet wired into the current full-engine APK**. In particular, the bridge currently stops at a Java listener and does not inject events into the Windows guest. The SAF scanner finds an executable but does not mount or copy the complete game folder into a runtime-visible path. Keep these as source material for the SiwaDroid-owned front end; do not describe them as completed gameplay features until integration tests pass.

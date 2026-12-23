# ADR-0001: Native-only Origins implementation

- **Status:** Accepted
- **Branch:** `native-android-port-architecture`
- **Decision date:** 2026-12-23

## Context

The product requirement is local native Android gameplay. A Windows executable launched through Winlator, Wine, Box64, Proton, FEX, QEMU or another compatibility runtime does not satisfy the requirement. Remote PC streaming also does not satisfy it.

The existing alpha.5 package is a compatibility-engine prototype and is explicitly out of scope for the native execution path.

## Decision

SiwaDroid will be implemented as a clean-room native ARM64 Android application:

- Android GameActivity handles native game lifecycle and input integration.
- Kotlin/Java handles Android setup, permissions, storage access and platform services.
- C++20/Android NDK implements the engine and gameplay systems.
- Vulkan renders directly through the Android device driver.
- User-owned Origins data is processed through independently validated read-only asset tooling.
- The engine reimplements the systems required by the selected playable scope.

The existing C++/JNI lifecycle scaffold is temporary and must be adapted to GameActivity/native_app_glue before the first renderer milestone.

## Consequences

Positive:
- The shipped execution path has no Windows compatibility stack.
- Performance and GPU behavior are directly measurable on Mali.
- Engine, asset conversion and Android platform code remain separate.

Negative:
- This is a major clean-room engine/reimplementation effort.
- The original executable and proprietary engine code cannot simply be reused.
- Asset-format research does not provide gameplay logic, physics, animation, AI, missions or world streaming.
- Full game parity may not be feasible without additional engineering resources and lawful technical references.

## Rejected alternatives

- Rebranding or further patching Winlator.
- Replacing Box64 or Wine with a different compatibility runtime.
- Remote streaming from a Windows PC.
- Claiming an asset viewer or static scene as a game port.

## Acceptance

A native-compliant build must:
1. Execute SiwaDroid-owned ARM64 code.
2. Render through Android Vulkan.
3. Load supported user-owned Origins assets through SiwaDroid's own validated pipeline.
4. Implement the advertised gameplay systems natively.
5. Pass dependency/package scans proving that forbidden compatibility runtimes are absent.
6. Pass on-device tests on the reference phone.


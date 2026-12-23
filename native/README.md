# Native engine scaffold status

This directory is the first code scaffold for the native-only SiwaDroid architecture. It is a temporary lifecycle/JNI prototype; the production loop is planned around Android GameActivity/native_app_glue.

Implemented:
- C++20 EngineHost lifecycle state machine.
- Android JNI bridge for create, surface-size notification, start, frame tick, stop and destroy.
- Android NDK CMake target linked against Android, log and Vulkan system libraries.
- Kotlin NativeEngine declaration matching the JNI entry points.

Not implemented yet:
- Vulkan instance/device/swapchain or rendering.
- Asset/archive parsers.
- Game data conversion.
- Scene graph, animation, physics, audio or gameplay.
- A complete Android Gradle application target that packages this native library.
- Device execution or Origins compatibility.

The frame tick currently increments a diagnostic counter only. It does not render pixels or run game logic. This scaffold must not be described as a playable port.

Next engineering gate: add a standalone Android app module using GameActivity/native_app_glue, build this native target, then implement and test a Vulkan clear/triangle scene on the POCO X7 before beginning Origins asset format work.

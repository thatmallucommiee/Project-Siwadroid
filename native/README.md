# Native engine status

This directory contains the ARM64 Android engine prototype used by the Track B experiment. The app uses Android GameActivity, C++20 and Vulkan. Track B is independent of Track A (`native-android-port-architecture`).

## Implemented

- Android GameActivity native lifecycle and event loop.
- Vulkan Android surface, physical-device and present-queue selection.
- Swapchain creation/recreation, depth attachment, render pass and graphics pipeline.
- Indexed vertex-buffer drawing with a perspective camera and animated model transform.
- Texture upload, sampler and descriptor-set binding.
- A bounded `SDM1` mesh loader.
- Origins Forge v28 index parsing and bounded resource reads.
- Origins v2 wrapper parsing and codec-8/Oodle decode dispatch.
- Havok TAG0 metadata, type, item and array-field parsing.
- SAF game-folder selection and JNI scanning/reporting for a small set of named Origins resources.
- ARM64-v8a APK packaging and CI gates for the native parsers, APK payload and four game-data JNI exports.

## What the current APK actually renders

The Gradle build creates `assets/demo.sdm` from four hard-coded vertices and six indices. The Vulkan renderer uploads that synthetic mesh and a generated 64x64 checkerboard texture, then draws it with a rotating transform.

**This is a renderer smoke/demo asset, not Assassin's Creed Origins geometry.** It is not a placeholder representation of the game's world, and it must not be described as gameplay.

## Origins asset pipeline: current boundary

The app can index Forge v28 archives, locate selected resource names, parse the observed Origins v2 framing, dispatch supported Oodle blocks, and inspect supported Havok TAG0 metadata. The current JNI scan reports decoded chunk sizes, hashes, Havok type names and field/array metadata.

The pipeline does **not** yet translate the target Origins LOD payload into vertex/index buffers or game materials. The existing `SiwaMeshData` path consumes only the generated `demo.sdm`; it is not connected to the Origins asset decoder.

## Actual decoded-resource export

The app retains every codec-8 resource chunk it successfully decodes during the selected-resource scan, including equal-size raw chunks. The report dialog exposes **Export decoded chunks**. The user selects an output folder through Android's Storage Access Framework; SiwaDroid writes a separate `.sdod` bundle and leaves the original game archives untouched.

The bundle contains each resource name, wrapper/chunk index, codec, stored/decoded byte counts, an FNV-1a integrity value and the decoded bytes. It is an evidence/transport format, **not** a mesh format. The next step is to inspect the actual decompressed bytes, validate the in-file Havok layout, and only then convert verified vertex/index data to renderer buffers.

Important correction: strings such as `TAG0` and Havok class names seen in an earlier raw Forge preview were found inside the still-compressed Oodle payload. They are not proof that the stored preview itself is a parseable Havok file. Parsing must happen after decompression.

## Not implemented or not verified

- A complete Origins mesh/vertex/index decoder and conversion into renderer buffers.
- Origins texture, material, shader and skeleton conversion.
- World/level streaming, scene graph, animation, collision, combat, AI, audio or save-game systems.
- A complete playable Origins gameplay loop.
- Target-device verification of the current rendered synthetic mesh on the POCO X7 5G. Earlier device Vulkan logs establish only that a native Vulkan surface/frame was presented; they do not prove this mesh renderer or Origins assets work on-device.

## CI evidence

The Track B repair PR (#2) was merged into `fuzzy-android-experimental`. Its pre-merge PR workflow run #339 completed successfully, including all native parser tests, ARM64 APK compilation, APK payload verification, JNI symbol-export verification and artifact upload:

https://github.com/thatmallucommiee/Project-Siwadroid/actions/runs/51851519879

A successful CI build proves compilation and packaging. It does not prove device launch, Origins asset rendering or gameplay.

## Next technical gate

Recover the actual decoded LOD binary payloads and establish the Havok/mesh vertex and index semantics. Implement a bounded converter that outputs validated `SiwaMeshData`, add tests against the user's resource data without committing proprietary game assets, then connect that converter to the Vulkan renderer. The first meaningful asset milestone is a real Origins-derived LOD rendered on the target phone—not another synthetic shape or metadata report.

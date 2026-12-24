# Public native preview release

This release is deliberately classified as a development preview.

## Included

- ARM64 Android GameActivity application.
- C++20 native entry point and Vulkan swapchain/pipeline prototype.
- Timestamped Java session logging in `Download/SiwaDroid/logs/` through MediaStore.
- Native lifecycle and Vulkan state mirrored into the session log.
- Java uncaught-exception logging.
- Brighter diagnostic Vulkan clear colour and CPU-drawn fallback.

## Not included

This is not a playable Assassin's Creed Origins port. It does not yet contain a verified Origins Forge parser/converter, Origins-derived runtime assets, a complete scene/world, Bayek and NPC animation, character control, AI, combat, quests, campaign flow, audio integration, or game save/load.

The current APK is a debug-signed prototype. CI success proves compilation, ARM64 packaging, and the configured payload checks. It does not prove that Vulkan presents correctly on every device, and the latest POCO X7 screenshot still needs to be replaced by a successful on-device validation capture.

## Automated publication gate

The public preview workflow listens for a successful push build on `native-android-port-architecture`. It only publishes when the triggering commit message contains `[public-preview]`. It creates a GitHub prerelease with the APK, SHA-256 checksum, and this status disclosure.

## Release workflow

The publisher checks out the exact source commit before using GitHub CLI, downloads only that successful run's artifact, and includes a SHA-256 checksum.

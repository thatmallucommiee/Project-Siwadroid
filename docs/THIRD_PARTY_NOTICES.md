# Third-party notices

SiwaDroid's original Android host code is separate from the third-party libraries and runtime payloads listed below. These notices identify upstream sources and the applicable licence texts. They do not claim that every package inside the downloaded Linux root filesystem has been individually audited.

## Runtime payloads downloaded on user request

The app downloads its base Linux/glibc rootfs, Box64 0.4.4 archive and Box64 configuration from this immutable Winlator app source commit:

- Repository: https://github.com/brunodev85/winlator-app
- Commit: `94a5a4ee02a775705d421fa45f05110baf4bcf0d`
- Upstream project licence text: `licenses/WINLATOR-LGPL-2.1.txt` (GNU LGPL 2.1)
- Rootfs: `app/src/main/assets/rootfs.tzst`
- Box64 archive: `app/src/main/assets/box64/box64-0.4.4.tzst`
- Box64 configuration: `app/src/main/assets/box64/default.box64rc`

The installer downloads these payloads only after the user explicitly taps the install action; they are not embedded in the APK. Each download is pinned by exact byte size and Git blob SHA-1 in `RuntimeBundleInstaller.java`.

Box64 is credited to ptitSeb and is MIT-licensed. The licence text is included at `licenses/BOX64-MIT.txt`. The archive is supplied by the pinned Winlator app repository. The app repository's LGPL licence does not automatically relicense the individual operating-system packages inside the rootfs. Those packages may carry their own GPL, LGPL, MIT, BSD and other licence terms. A release that mirrors, repackages or redistributes the rootfs must preserve and provide the package-level notices and source rights applicable to that image.

## APK build dependencies

- **Apache Commons Compress 1.28.0** — Apache License 2.0. Licence and NOTICE files: `licenses/COMMONS-COMPRESS-APACHE-2.0.txt`, `licenses/COMMONS-COMPRESS-NOTICE.txt`.
- **zstd-jni 1.5.6-10** — BSD 2-Clause JNI bindings; the bundled Zstandard native library is distributed under BSD 3-Clause terms. Licence texts: `licenses/ZSTD-JNI-BSD-2-Clause.txt` and `licenses/ZSTANDARD-BSD-3-Clause.txt`. The upstream zstd-jni source repository also includes a GPL-2.0 text for applicable components at `licenses/ZSTD-NATIVE-GPL-2.0.txt`.

No Assassin's Creed game files are included or distributed by SiwaDroid. Users must provide their own licensed game installation.

## Full Android compatibility engine

The optional playable-runtime build clones and modifies the complete Android application source from the same pinned Winlator app commit listed above. This includes its Java X server, Box64 launcher integration, Wine launch pipeline, Vortek and Gladio graphics bridges, ALSA/PulseAudio services, input controls and Direct3D wrapper management. The project source is built from the pinned source revision; it is not copied from a third-party APK.

- Upstream source and LGPL-2.1 licence: `https://github.com/brunodev85/winlator-app/tree/94a5a4ee02a775705d421fa45f05110baf4bcf0d`
- Vortek renderer code is contained in that source tree under `app/src/main/cpp/vortekrenderer` and is built as part of the ARM64 application.
- Box64's MIT licence notice remains at `licenses/BOX64-MIT.txt`.
- The game payload is never downloaded, bundled or redistributed.

SiwaDroid's patcher is `tools/prepare_siwadroid_runtime.py`. It modifies the source checkout during CI, so the exact upstream source remains reproducible and the resulting changed source can be regenerated. Any distributed engine APK must be accompanied by the corresponding modified LGPL-covered source and required notices/source offer under LGPL 2.1. The individual Linux packages in the rootfs retain their own licences; the rootfs package-level licence audit is still outstanding.

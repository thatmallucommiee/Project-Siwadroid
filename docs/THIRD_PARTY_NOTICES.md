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

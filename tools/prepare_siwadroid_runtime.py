#!/usr/bin/env python3
"""Prepare the pinned Winlator runtime engine as a SiwaDroid-branded application.

This script patches a clean checkout of brunodev85/winlator-app at the exact
commit documented in docs/PLAYABLE_ENGINE.md. It deliberately leaves upstream
Java package names intact (com.winlator) while changing the Android package ID.
"""
from __future__ import annotations

import base64
import pathlib
import re
import sys


PINNED_COMMIT = "94a5a4ee02a775705d421fa45f05110baf4bcf0d"


def replace_once(path: pathlib.Path, old: str, new: str, label: str) -> None:
    text = path.read_text(encoding="utf-8")
    if new in text:
        return
    if old not in text:
        raise RuntimeError(f"Expected patch anchor missing in {path}: {label}")
    path.write_text(text.replace(old, new, 1), encoding="utf-8")


def main() -> None:
    if len(sys.argv) != 2:
        raise SystemExit("Usage: prepare_siwadroid_runtime.py <winlator-app-checkout>")

    root = pathlib.Path(sys.argv[1]).resolve()
    app = root / "app"
    if not (app / "src/main/java/com/winlator/MainActivity.java").is_file():
        raise RuntimeError(f"Not a Winlator app checkout: {root}")

    # The source checkout is pinned by the workflow; refuse an accidental drift.
    import subprocess
    commit = subprocess.check_output(
        ["git", "-C", str(root), "rev-parse", "HEAD"], text=True
    ).strip()
    if commit != PINNED_COMMIT:
        raise RuntimeError(f"Unexpected Winlator source commit: {commit}")

    build_gradle = app / "build.gradle"
    replace_once(build_gradle, "applicationId 'com.winlator'",
                 "applicationId 'com.siwadroid'", "application ID")
    replace_once(build_gradle, "versionCode 34", "versionCode 15", "version code")
    replace_once(build_gradle, 'versionName "11.3"',
                 'versionName "1.0.0-alpha.5"', "version name")

    gradle = build_gradle.read_text(encoding="utf-8")
    if "SIWADROID_KEYSTORE_PATH" not in gradle:
        marker = """    buildTypes {
        debug {
            minifyEnabled true"""
        replacement = """    signingConfigs {
        siwadroid {
            storeFile file(System.getenv("SIWADROID_KEYSTORE_PATH") ?: "siwadroid-release.jks")
            storePassword System.getenv("SIWADROID_KEYSTORE_PASSWORD")
            keyAlias System.getenv("SIWADROID_KEY_ALIAS")
            keyPassword System.getenv("SIWADROID_KEY_PASSWORD")
        }
    }

    buildTypes {
        debug {
            if (System.getenv("SIWADROID_KEYSTORE_PATH")) {
                signingConfig signingConfigs.siwadroid
            }
            minifyEnabled true"""
        if marker not in gradle:
            raise RuntimeError("Winlator debug build type changed; cannot apply signing patch")
        gradle = gradle.replace(marker, replacement, 1)
        build_gradle.write_text(gradle, encoding="utf-8")

    # Give SiwaDroid its own Android content-provider authority and private path.
    manifest = app / "src/main/AndroidManifest.xml"
    replace_once(manifest, 'android:authorities="com.winlator.FileProvider"',
                 'android:authorities="com.siwadroid.FileProvider"',
                 "FileProvider authority")

    replace_once(
        manifest,
        '    <uses-permission android:name="android.permission.INTERNET"/>',
        '    <uses-permission android:name="android.permission.INTERNET"/>\n'
        '    <uses-permission android:name="android.permission.MANAGE_EXTERNAL_STORAGE"/>',
        "game-folder storage access permission",
    )

    launcher_activity = """        <activity android:name="com.winlator.MainActivity"
            android:theme="@style/AppThemeDark"
            android:exported="true"
            android:screenOrientation="sensor"
            android:configChanges="keyboard|keyboardHidden|orientation|screenSize|screenLayout|smallestScreenSize|density|navigation">
            <intent-filter>
                <action android:name="android.intent.action.MAIN"/>
                <category android:name="android.intent.category.LAUNCHER"/>
            </intent-filter>
        </activity>"""
    siwadroid_activities = """        <activity android:name="com.winlator.MainActivity"
            android:theme="@style/AppThemeDark"
            android:exported="false"
            android:screenOrientation="sensor"
            android:configChanges="keyboard|keyboardHidden|orientation|screenSize|screenLayout|smallestScreenSize|density|navigation" />

        <activity android:name="com.winlator.OriginsActivity"
            android:theme="@style/AppThemeDark"
            android:exported="true"
            android:screenOrientation="landscape"
            android:configChanges="keyboard|keyboardHidden|orientation|screenSize|screenLayout|smallestScreenSize|density|navigation">
            <intent-filter>
                <action android:name="android.intent.action.MAIN"/>
                <category android:name="android.intent.category.LAUNCHER"/>
            </intent-filter>
        </activity>"""
    replace_once(manifest, launcher_activity, siwadroid_activities,
                 "Origins-only launcher activity")

    strings = app / "src/main/res/values/strings.xml"
    replace_once(strings, "<string name=\"app_name\">Winlator</string>",
                 "<string name=\"app_name\">SiwaDroid</string>", "launcher label")

    app_utils = app / "src/main/java/com/winlator/core/AppUtils.java"
    replace_once(app_utils,
                 'public static final String INTERNAL_STORAGE = "/data/data/com.winlator/storage";',
                 'public static final String INTERNAL_STORAGE = "/data/data/com.siwadroid/storage";',
                 "private internal-storage path")

    file_utils = app / "src/main/java/com/winlator/core/FileUtils.java"
    replace_once(file_utils, '"com.winlator.FileProvider"',
                 'activity.getPackageName()+".FileProvider"',
                 "FileProvider URI authority")

    # The upstream helper assumes a slash exists. Scope the edit to getDirname()
    # so a bare executable filename cannot trigger substring(0, -1).
    file_utils_source = file_utils.read_text(encoding="utf-8")
    dirname_start = file_utils_source.find("public static String getDirname(String path)")
    if dirname_start < 0:
        raise RuntimeError("FileUtils.getDirname() was not found in the pinned source")
    dirname_guard = '        return index < 0 ? "" : path.substring(0, index);'
    dirname_return = "        return path.substring(0, index);"
    if dirname_guard not in file_utils_source[dirname_start:]:
        return_at = file_utils_source.find(dirname_return, dirname_start)
        if return_at < 0:
            raise RuntimeError("Unexpected FileUtils.getDirname() implementation")
        file_utils_source = (file_utils_source[:return_at] + dirname_guard
                             + file_utils_source[return_at + len(dirname_return):])
        file_utils.write_text(file_utils_source, encoding="utf-8")

    # Keep the upstream first-run rootfs installer, but bypass the generic
    # fragment/navigation setup when the dedicated launcher is active. This
    # prevents restored Shortcuts/Containers fragments from targeting a layout
    # that OriginsActivity replaces.
    main_activity = app / "src/main/java/com/winlator/MainActivity.java"
    replace_once(
        main_activity,
        """        AppUtils.setActivityTheme(this);
        super.onCreate(savedInstanceState);""",
        """        boolean originsLauncherMode = getIntent().getBooleanExtra("siwadroid_origins_launcher", false);
        AppUtils.setActivityTheme(this);
        super.onCreate(originsLauncherMode ? null : savedInstanceState);
        if (originsLauncherMode) {
            RootFSInstaller.installIfNeeded(this);
            return;
        }""",
        "launcher-only MainActivity lifecycle and rootfs bootstrap",
    )
    replace_once(
        main_activity,
        """    public void onBackPressed() {
        if (currentFragment != null && currentFragment.isVisible()) {""",
        """    public void onBackPressed() {
        if (editInputControls) {
            setResult(RESULT_OK);
            finish();
            return;
        }
        if (currentFragment != null && currentFragment.isVisible()) {""",
        "return from touch editor on Android Back",
    )

    xserver_activity = app / "src/main/java/com/winlator/XServerDisplayActivity.java"
    xserver_source = xserver_activity.read_text(encoding="utf-8")

    controls_block = """        if (shortcut == null && container != null) {
            String controlsProfile = container.getExtra("controlsProfile");
            if (controlsProfile != null && !controlsProfile.isEmpty()) {
                try {
                    ControlsProfile profile = inputControlsManager.getProfile(Integer.parseInt(controlsProfile));
                    if (profile != null) showInputControls(profile);
                } catch (NumberFormatException ignored) { }
            }
        }

"""
    controls_anchor = "        if (MainActivity.DEBUG_MODE) rootView.addView(AppUtils.createDebugMsgTextView(this));"
    if controls_block not in xserver_source:
        if controls_anchor not in xserver_source:
            raise RuntimeError("XServer input-controls attachment point missing")
        xserver_source = xserver_source.replace(controls_anchor, controls_block+controls_anchor, 1)
        xserver_activity.write_text(xserver_source, encoding="utf-8")
    old_prefix = '            cmdArgs = "/dir "+StringUtils.escapeDOSPath(execDir)'
    new_command = r'''            cmdArgs = (!execDir.isEmpty() ? "/dir "+StringUtils.escapeDOSPath(execDir)+" " : "")+"\""+filename+"\""+execArgs;'''
    if new_command not in xserver_source:
        command_lines = xserver_source.splitlines()
        for index, line in enumerate(command_lines):
            if line.startswith(old_prefix):
                command_lines[index] = new_command
                xserver_activity.write_text("\n".join(command_lines) + "\n", encoding="utf-8")
                break
        else:
            raise RuntimeError("Unexpected Wine start-command implementation")

    # Carry the repository-owned SiwaDroid launcher mark into the full upstream
    # runtime APK. Patching only the prototype app resources is not sufficient:
    # this workflow builds vendor/winlator-app as the delivered application.
    project_root = pathlib.Path(__file__).resolve().parents[1]

    origins_activity_source = project_root / "engine-shell/OriginsActivity.java"
    origins_activity_target = app / "src/main/java/com/winlator/OriginsActivity.java"
    if not origins_activity_source.is_file():
        raise RuntimeError(f"Origins-only launcher source is missing: {origins_activity_source}")
    origins_activity_target.parent.mkdir(parents=True, exist_ok=True)
    origins_activity_target.write_bytes(origins_activity_source.read_bytes())

    launcher_assets = {
        "branding/android-res/drawable/ic_launcher_foreground.xml":
            "src/main/res/drawable/ic_launcher_foreground.xml",
        "branding/android-res/mipmap-anydpi-v26/ic_launcher.xml":
            "src/main/res/mipmap-anydpi-v26/ic_launcher.xml",
        "branding/android-res/mipmap-anydpi-v26/ic_launcher_round.xml":
            "src/main/res/mipmap-anydpi-v26/ic_launcher_round.xml",
        "branding/android-res/values/colors.xml":
            "src/main/res/values/siwadroid_icon_colors.xml",
    }
    for source_relative, target_relative in launcher_assets.items():
        source_asset = project_root / source_relative
        target_asset = app / target_relative
        if not source_asset.is_file():
            raise RuntimeError(f"SiwaDroid launcher asset is missing: {source_asset}")
        target_asset.parent.mkdir(parents=True, exist_ok=True)
        target_asset.write_bytes(source_asset.read_bytes())

    # Decode the exact repository-owned logo and install it as a bitmap resource.
    # Android adaptive icons use this full artwork as their background; legacy
    # launchers receive density and round-icon variants from the same source.
    encoded_logo = project_root / "branding/siwadroid-launcher.webp.b64"
    if not encoded_logo.is_file():
        raise RuntimeError(f"Canonical SiwaDroid launcher artwork is missing: {encoded_logo}")
    try:
        logo_bytes = base64.b64decode(encoded_logo.read_text(encoding="ascii").strip(), validate=True)
    except (ValueError, UnicodeError) as error:
        raise RuntimeError("Canonical SiwaDroid launcher artwork is not valid Base64") from error
    if len(logo_bytes) < 16 or logo_bytes[:4] != b"RIFF" or logo_bytes[8:12] != b"WEBP":
        raise RuntimeError("Canonical SiwaDroid launcher artwork is not a valid WebP image")

    bitmap_targets = [
        app / "src/main/res/drawable-nodpi/siwadroid_launcher_art.webp",
        app / "src/main/res/mipmap-xxxhdpi/ic_launcher.webp",
        app / "src/main/res/mipmap-xxxhdpi/ic_launcher_round.webp",
    ]
    for bitmap_target in bitmap_targets:
        bitmap_target.parent.mkdir(parents=True, exist_ok=True)
        bitmap_target.write_bytes(logo_bytes)

    # The pinned upstream engine already includes PNG launcher bitmaps with
    # these same Android resource names. Remove them when installing the WebP
    # versions, otherwise AAPT reports duplicate mipmap resources.
    legacy_icon_dir = app / "src/main/res/mipmap-xxxhdpi"
    for legacy_name in ("ic_launcher.png", "ic_launcher_round.png"):
        legacy_bitmap = legacy_icon_dir / legacy_name
        if legacy_bitmap.exists():
            legacy_bitmap.unlink()

    replace_once(manifest, 'android:icon="@mipmap/ic_launcher"',
                 'android:icon="@mipmap/ic_launcher"\n        android:roundIcon="@mipmap/ic_launcher_round"',
                 "round launcher icon resource")

    # Update native cache/Vortek path constants to the rebadged app ID.
    # X11 socket creation is performed by Java's UnixSocketConfig; the legacy
    # gladio.h X11_SERVER_PATH macro is unused in this pinned upstream source.
    native_path_patches = {
        "src/main/cpp/winlator/include/winlator.h": [
            ('/data/data/com.winlator/cache', '/data/data/com.siwadroid/cache'),
        ],
        "src/main/cpp/vortekrenderer/include/vortek.h": [
            ('/data/data/com.winlator/files/rootfs/tmp/.vortek/V0',
             '/data/data/com.siwadroid/files/rootfs/tmp/.vortek/V0'),
        ],
    }
    for relative_path, replacements in native_path_patches.items():
        native_file = app / relative_path
        native_source = native_file.read_text(encoding="utf-8")
        for old_path, new_path in replacements:
            if new_path not in native_source:
                if old_path not in native_source:
                    raise RuntimeError(f"Native app-private path patch anchor missing: {relative_path}")
                native_source = native_source.replace(old_path, new_path)
        native_file.write_text(native_source, encoding="utf-8")

    # A lower render target is the default for the Mali G615 performance tier.
    container = app / "src/main/java/com/winlator/container/Container.java"
    replace_once(container, 'public static final String DEFAULT_SCREEN_SIZE = "1280x720";',
                 'public static final String DEFAULT_SCREEN_SIZE = "960x540";',
                 "default game resolution")

    # The first container becomes a ready-to-configure Origins profile. It uses
    # the upstream non-Adreno Vortek selection, DXVK and Box64 PERFORMANCE preset.
    fragment = app / "src/main/java/com/winlator/ContainersFragment.java"
    source = fragment.read_text(encoding="utf-8")

    required_imports = [
        "import android.os.Handler;",
        "import android.os.Looper;",
        "import android.widget.Toast;",
        "import androidx.preference.PreferenceManager;",
        "import com.winlator.box64.Box64Preset;",
        "import com.winlator.container.DXWrappers;",
        "import com.winlator.container.GraphicsDrivers;",
        "import org.json.JSONException;",
        "org.json.JSONObject;",
        "org.json.JSONArray;",
        "import com.winlator.core.StringUtils;",
        "import com.winlator.core.FileUtils;",
        "import java.io.File;",
    ]
    for item in required_imports:
        import_line = item if item.startswith("import ") else "import " + item
        if import_line not in source:
            # Add imports after the existing package/import section.
            package_end = source.find("\n\n")
            if package_end < 0:
                raise RuntimeError("Could not locate package declaration in ContainersFragment")
            source = source[:package_end+2] + import_line + "\n" + source[package_end+2:]

    field_anchor = "    private PreloaderDialog preloaderDialog;"
    fields = """    private PreloaderDialog preloaderDialog;
    private final Handler originsBootstrapHandler = new Handler(Looper.getMainLooper());
    private boolean originsBootstrapInProgress;
    private int originsBootstrapAttempts;
    private final Runnable originsBootstrap = new Runnable() {
        @Override public void run() {
            if (!isAdded() || manager == null) return;
            if (!RootFS.find(getContext()).isValid()) {
                if (++originsBootstrapAttempts < 600) {
                    originsBootstrapHandler.postDelayed(this, 1500L);
                }
                return;
            }
            for (com.winlator.container.Container existing : manager.getContainers()) {
                if ("SiwaDroid - Assassin's Creed Origins".equals(existing.getName())) {
                    prepareOriginsContainer(existing);
                    return;
                }
            }
            if (originsBootstrapInProgress) return;

            originsBootstrapInProgress = true;
            try {
                JSONObject data = new JSONObject();
                data.put("name", "SiwaDroid - Assassin's Creed Origins");
                data.put("screenSize", "960x540");
                data.put("graphicsDriver", GraphicsDrivers.getDefaultDriver(getContext()));
                data.put("dxwrapper", DXWrappers.DXVK);
                data.put("box64Preset", Box64Preset.PERFORMANCE);
                data.put("extraData", new JSONObject());
                manager.createContainerAsync(data, container -> {
                    originsBootstrapInProgress = false;
                    if (!isAdded()) return;
                    if (container != null) {
                        prepareOriginsContainer(container);
                        loadContainersList();
                    } else {
                        emptyTextView.setText("Could not create the Origins profile. Use + to retry.");
                    }
                });
            } catch (JSONException error) {
                originsBootstrapInProgress = false;
                emptyTextView.setText("Could not configure the Origins profile.");
            }
        }
    };
"""
    if "private final Runnable originsBootstrap" not in source:
        if field_anchor not in source:
            raise RuntimeError("ContainersFragment bootstrap field anchor missing")
        source = source.replace(field_anchor, fields, 1)

    method_anchor = "    private void loadContainersList() {"
    origins_methods = """    private int ensureOriginsControlsProfile() {
        com.winlator.inputcontrols.InputControlsManager controlsManager =
                new com.winlator.inputcontrols.InputControlsManager(getContext());
        for (com.winlator.inputcontrols.ControlsProfile profile : controlsManager.getProfiles(true)) {
            if ("Assassin's Creed Origins".equals(profile.getName())) return profile.id;
        }

        com.winlator.inputcontrols.ControlsProfile profile =
                controlsManager.createProfile("Assassin's Creed Origins");
        try {
            JSONObject data = new JSONObject();
            data.put("id", profile.id);
            data.put("name", "Assassin's Creed Origins");
            data.put("cursorSpeed", 1.15);
            JSONArray elements = new JSONArray();

            addOriginsControl(elements, "STICK", "CIRCLE",
                    new String[]{"KEY_W", "KEY_D", "KEY_S", "KEY_A"},
                    1.18f, 0.12f, 0.74f, "MOVE");
            addOriginsControl(elements, "TRACKPAD", "CIRCLE",
                    new String[]{"MOUSE_MOVE_UP", "MOUSE_MOVE_RIGHT", "MOUSE_MOVE_DOWN", "MOUSE_MOVE_LEFT"},
                    1.20f, 0.72f, 0.72f, "CAMERA");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"MOUSE_LEFT_BUTTON", "NONE", "NONE", "NONE"},
                    0.90f, 0.91f, 0.77f, "ATTACK");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"MOUSE_RIGHT_BUTTON", "NONE", "NONE", "NONE"},
                    0.82f, 0.77f, 0.57f, "AIM");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"KEY_SPACE", "NONE", "NONE", "NONE"},
                    0.85f, 0.91f, 0.59f, "PARKOUR");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"KEY_E", "NONE", "NONE", "NONE"},
                    0.80f, 0.78f, 0.88f, "INTERACT");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"KEY_F", "NONE", "NONE", "NONE"},
                    0.78f, 0.63f, 0.86f, "ASSASSINATE");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"KEY_SHIFT_L", "NONE", "NONE", "NONE"},
                    0.78f, 0.12f, 0.48f, "SPRINT");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"KEY_Q", "NONE", "NONE", "NONE"},
                    0.72f, 0.50f, 0.88f, "TOOL");
            addOriginsControl(elements, "BUTTON", "ROUND_RECT",
                    new String[]{"KEY_TAB", "NONE", "NONE", "NONE"},
                    0.68f, 0.50f, 0.11f, "MAP");
            addOriginsControl(elements, "BUTTON", "ROUND_RECT",
                    new String[]{"KEY_ESC", "NONE", "NONE", "NONE"},
                    0.68f, 0.13f, 0.11f, "MENU");

            data.put("elements", elements);
            FileUtils.writeString(
                    com.winlator.inputcontrols.ControlsProfile.getProfileFile(getContext(), profile.id),
                    data.toString());
        } catch (JSONException error) {
            android.util.Log.e("SiwaDroid", "Could not create Origins touch controls", error);
        }
        return profile.id;
    }

    private void addOriginsControl(JSONArray elements, String type, String shape,
                                   String[] bindings, float scale, float x, float y,
                                   String text) throws JSONException {
        JSONObject element = new JSONObject();
        element.put("type", type);
        element.put("shape", shape);
        JSONArray bindingArray = new JSONArray();
        for (String binding : bindings) bindingArray.put(binding);
        element.put("bindings", bindingArray);
        element.put("scale", scale);
        element.put("opacity", 0.68);
        element.put("x", x);
        element.put("y", y);
        element.put("toggleSwitch", false);
        element.put("text", text);
        element.put("iconId", 0);
        elements.put(element);
    }

"""
    method = """    private void prepareOriginsContainer(com.winlator.container.Container container) {
        int controlsProfileId = ensureOriginsControlsProfile();
        container.putExtra("controlsProfile", String.valueOf(controlsProfileId));
        container.setHUDMode((byte)com.winlator.widget.FrameRating.Mode.FULL.ordinal());
        if (container.getGraphicsDriver() == null || container.getGraphicsDriver().isEmpty())
            container.setGraphicsDriver(GraphicsDrivers.getDefaultDriver(getContext()));
        if (container.getDXWrapper() == null || container.getDXWrapper().isEmpty())
            container.setDXWrapper(DXWrappers.DXVK);
        if (container.getBox64Preset() == null || container.getBox64Preset().isEmpty())
            container.setBox64Preset(Box64Preset.PERFORMANCE);
        container.saveData();

        File desktop = new File(container.getUserDir(), "Desktop");
        FileUtils.delete(new File(desktop, "Assassin's Creed Origins.desktop"));
        FileUtils.delete(new File(desktop, "Install Ubisoft Connect.desktop"));
    }

"""
    if "private int ensureOriginsControlsProfile" not in source:
        if method_anchor not in source:
            raise RuntimeError("ContainersFragment profile insertion anchor missing")
        source = source.replace(method_anchor, origins_methods+method+method_anchor, 1)

    old_load = """        recyclerView.setAdapter(new ContainersAdapter(containers));
        if (containers.isEmpty()) emptyTextView.setVisibility(View.VISIBLE);"""
    new_load = """        recyclerView.setAdapter(new ContainersAdapter(containers));
        emptyTextView.setVisibility(containers.isEmpty() ? View.VISIBLE : View.GONE);"""
    if new_load not in source:
        if old_load not in source:
            raise RuntimeError("ContainersFragment list-refresh anchor missing")
        source = source.replace(old_load, new_load, 1)

    on_create_anchor = "    @Override\n    public void onCreateOptionsMenu(Menu menu, MenuInflater menuInflater) {"
    lifecycle = """    @Override
    public void onResume() {
        super.onResume();
        originsBootstrapHandler.removeCallbacks(originsBootstrap);
        originsBootstrapAttempts = 0;
        originsBootstrapHandler.post(originsBootstrap);
    }

    @Override
    public void onPause() {
        originsBootstrapHandler.removeCallbacks(originsBootstrap);
        super.onPause();
    }

"""
    if "public void onResume()" not in source:
        if on_create_anchor not in source:
            raise RuntimeError("ContainersFragment lifecycle insertion anchor missing")
        source = source.replace(on_create_anchor, lifecycle+on_create_anchor, 1)

    fragment.write_text(source, encoding="utf-8")

    print("Prepared SiwaDroid engine from pinned Winlator source.")
    print("Package: com.siwadroid | Version: 1.0.0-alpha.5 | Origins-only launcher, runtime bootstrap and touch profile")


if __name__ == "__main__":
    main()

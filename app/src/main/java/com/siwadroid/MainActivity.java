package com.siwadroid;

import android.app.Activity;
import android.content.SharedPreferences;
import android.content.Intent;
import android.net.Uri;
import android.view.KeyEvent;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.graphics.Color;
import android.graphics.Typeface;
import android.os.Build;
import android.os.Bundle;
import android.view.Gravity;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowInsets;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.TextView;
import android.widget.Toast;

import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicInteger;

public final class MainActivity extends Activity {
    static {
        try { System.loadLibrary("siwadroid_vulkan"); }
        catch (UnsatisfiedLinkError ignored) { }
    }

    private static native String nativeVulkanReport();
    private static native String nativeRenderFrame(Surface surface);

    private static final String PREFS = "siwadroid_beta";
    private static final String[] PROFILES = {"EXPLORATION", "COMBAT", "HORSE", "SAILING"};
    private static final int REQUEST_GAME_FOLDER = 7001;
    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private final AtomicInteger surfaceGeneration = new AtomicInteger(0);
    private final AtomicBoolean renderInFlight = new AtomicBoolean(false);
    private final AtomicBoolean probeInFlight = new AtomicBoolean(false);
    private final AtomicBoolean runtimeInstallInFlight = new AtomicBoolean(false);
    private final GameInputBridge gameInputBridge = new GameInputBridge();
    private final AndroidController androidController = new AndroidController(gameInputBridge);
    private volatile boolean activityDestroyed;
    private SharedPreferences prefs;
    private LinearLayout root;
    private TextView rendererStatus;
    private TextView diagnosticsStatus;
    private Button renderButton;
    private Button refreshButton;
    private Button runtimeInstallButton;
    private SurfaceView renderSurface;
    private TextView inputStatus;
    private TextView libraryStatus;
    private String selectedGameFolder;
    private String selectedProfile = PROFILES[0];
    private boolean editControls;
    private boolean leftHanded;
    private int controlScale = 100;
    private int controlOpacity = 72;
    private String graphicsPreset = "BALANCED";
    private int frameCap = 30;
    private String resolution = "960 × 540";

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        prefs = getSharedPreferences(PREFS, MODE_PRIVATE);
        loadPreferences();
        root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(18), dp(16), dp(18), dp(24));
        root.setBackgroundColor(0xFF101114);
        ScrollView pageScroll = new ScrollView(this);
        pageScroll.setFillViewport(true);
        pageScroll.setClipToPadding(false);
        pageScroll.addView(root);
        // Android 15+ enforces edge-to-edge for targetSdk 35. Apply system-bar
        // and display-cutout insets to the scroll container so the title and
        // final controls never sit underneath status/navigation bars.
        pageScroll.setOnApplyWindowInsetsListener((view, insets) -> {
            int top;
            int bottom;
            int left;
            int right;
            if (Build.VERSION.SDK_INT >= 30) {
                android.graphics.Insets bars = insets.getInsets(
                        WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                top = bars.top;
                bottom = bars.bottom;
                left = bars.left;
                right = bars.right;
            } else {
                top = insets.getSystemWindowInsetTop();
                bottom = insets.getSystemWindowInsetBottom();
                left = insets.getSystemWindowInsetLeft();
                right = insets.getSystemWindowInsetRight();
            }
            view.setPadding(left, top, right, bottom);
            return insets;
        });
        setContentView(pageScroll);
        pageScroll.requestApplyInsets();
        showHome();
    }

    private void loadPreferences() {
        selectedProfile = prefs.getString("profile", PROFILES[0]);
        if (!isProfile(selectedProfile)) selectedProfile = PROFILES[0];
        leftHanded = prefs.getBoolean("left_handed", false);
        controlScale = clamp(prefs.getInt("control_scale", 100), 70, 140);
        controlOpacity = clamp(prefs.getInt("control_opacity", 72), 25, 100);
        graphicsPreset = prefs.getString("graphics", "BALANCED");
        if (!graphicsPreset.equals("PERFORMANCE") && !graphicsPreset.equals("BALANCED")
                && !graphicsPreset.equals("QUALITY")) graphicsPreset = "BALANCED";
        frameCap = prefs.getInt("fps", 30);
        if (frameCap != 30 && frameCap != 45 && frameCap != 60) frameCap = 30;
        resolution = prefs.getString("resolution", "960 × 540");
        selectedGameFolder = prefs.getString("game_folder_uri", null);
        if (!resolution.equals("854 × 480") && !resolution.equals("960 × 540")
                && !resolution.equals("1280 × 720")) resolution = "960 × 540";
    }

    private void savePreferences() {
        prefs.edit().putString("profile", selectedProfile).putBoolean("left_handed", leftHanded)
                .putInt("control_scale", controlScale).putInt("control_opacity", controlOpacity)
                .putString("graphics", graphicsPreset).putInt("fps", frameCap)
                .putString("resolution", resolution).apply();
    }

    private void resetRoot(String page) {
        root.removeAllViews();
        TextView title = text("SIWADROID", 27, 0xFFF5F6F8, true);
        root.addView(title);
        TextView sub = text("ANDROID COMPATIBILITY LAB  /  BETA 0.8", 10, 0xFF79B8FF, true);
        sub.setLetterSpacing(0.08f);
        root.addView(sub);
        LinearLayout nav = new LinearLayout(this);
        nav.setOrientation(LinearLayout.HORIZONTAL);
        nav.setGravity(Gravity.CENTER);
        nav.setPadding(0, dp(14), 0, dp(12));
        root.addView(nav);
        addNav(nav, "HOME", page.equals("HOME"), this::showHome);
        addNav(nav, "LIBRARY", page.equals("LIBRARY"), this::showLibrary);
        addNav(nav, "CONTROLS", page.equals("CONTROLS"), this::showControls);
        addNav(nav, "SETTINGS", page.equals("SETTINGS"), this::showSettings);
        addNav(nav, "DEVICE", page.equals("DEVICE"), this::showDevice);
        inputStatus = null;
        libraryStatus = null;
    }

    private void showHome() {
        resetRoot("HOME");
        addSection(root, "ORIGINS COMPATIBILITY PROFILE",
                "ASSASSIN'S CREED ORIGINS  /  EXPERIMENTAL TARGET\nGame runtime: NOT AVAILABLE YET\nThis build is the Android beta shell, not a playable game port.");
        addSection(root, "VULKAN 3D TEST", "Native GPU renderer validation on this Android device.");
        renderSurface = new SurfaceView(this);
        renderSurface.setBackgroundColor(0xFF070D1A);
        root.addView(renderSurface, new LinearLayout.LayoutParams(-1, dp(205)));
        rendererStatus = body("Waiting for Android surface...");
        root.addView(rendererStatus);
        renderButton = actionButton("RUN GPU TEST");
        root.addView(renderButton, matchWrap());
        renderSurface.getHolder().addCallback(new SurfaceHolder.Callback() {
            @Override public void surfaceCreated(SurfaceHolder holder) {
                surfaceGeneration.incrementAndGet();
                rendererStatus.setText("Surface ready.");
                renderButton.setEnabled(true);
            }
            @Override public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
                if (width > 0 && height > 0) scheduleRender(holder.getSurface());
            }
            @Override public void surfaceDestroyed(SurfaceHolder holder) {
                surfaceGeneration.incrementAndGet();
                if (rendererStatus != null) rendererStatus.setText("Surface paused.");
                if (renderButton != null) renderButton.setEnabled(false);
            }
        });
        renderButton.setOnClickListener(v -> {
            Surface surface = renderSurface.getHolder().getSurface();
            if (surface != null && surface.isValid()) scheduleRender(surface);
        });
        addSection(root, "CURRENT DEVICE", Build.MANUFACTURER + " " + Build.MODEL
                + "\nAndroid " + Build.VERSION.RELEASE + " / API " + Build.VERSION.SDK_INT
                + "\nABI: " + (Build.SUPPORTED_ABIS.length > 0 ? Build.SUPPORTED_ABIS[0] : "unknown"));
        addSection(root, "RUNTIME COMPONENT READINESS", RuntimeStatus.report(this));
        addSection(root, "GAME STATUS", "Origins launch: unavailable until the Linux runtime, Box64, Wine and graphics backend are installed and validated.");
        Button library = actionButton("OPEN GAME LIBRARY");
        root.addView(library, matchWrap());
        library.setOnClickListener(v -> showLibrary());
        Button diagnostics = actionButton("OPEN DEVICE DIAGNOSTICS");
        root.addView(diagnostics, matchWrap());
        diagnostics.setOnClickListener(v -> showDevice());
    }

    private void scheduleRender(Surface surface) {
        if (activityDestroyed || surface == null || !surface.isValid()
                || !renderInFlight.compareAndSet(false, true)) return;
        final int generation = surfaceGeneration.get();
        if (renderButton != null) renderButton.setEnabled(false);
        if (rendererStatus != null) rendererStatus.setText("Running native Vulkan 3D pipeline...");
        try {
            worker.execute(() -> {
                String result;
                try { result = nativeRenderFrame(surface); }
                catch (UnsatisfiedLinkError e) { result = "Renderer unavailable: native library not loaded."; }
                catch (RuntimeException e) { result = "Renderer error: " + e.getClass().getSimpleName(); }
                finally { renderInFlight.set(false); }
                final String output = result;
                runOnUiThread(() -> {
                    if (!activityDestroyed && generation == surfaceGeneration.get()
                            && !isFinishing() && !isDestroyed() && rendererStatus != null) {
                        rendererStatus.setText(output);
                        if (renderButton != null && renderSurface != null)
                            renderButton.setEnabled(renderSurface.getHolder().getSurface().isValid());
                    }
                });
            });
        } catch (java.util.concurrent.RejectedExecutionException ignored) { renderInFlight.set(false); }
    }

    private void showControls() {
        resetRoot("CONTROLS");
        addSection(root, "TOUCH CONTROL PROFILES",
                "Select a context preset. Turn on edit mode, then drag controls to reposition them. These are saved layout previews; they do not send input to Origins until a game runtime is integrated.");
        LinearLayout profileRow = new LinearLayout(this);
        profileRow.setOrientation(LinearLayout.HORIZONTAL);
        root.addView(profileRow);
        for (String profile : PROFILES) {
            Button b = actionButton(profile);
            b.setTextSize(9);
            profileRow.addView(b, new LinearLayout.LayoutParams(0, dp(44), 1));
            b.setOnClickListener(v -> { selectedProfile = profile; savePreferences(); showControls(); });
        }
        TextView active = body("ACTIVE PROFILE: " + selectedProfile);
        active.setTextColor(0xFF79B8FF);
        root.addView(active);
        addSection(root, "LAYOUT PREVIEW", leftHanded ? "LEFT-HANDED LAYOUT" : "RIGHT-HANDED LAYOUT");
        FrameLayout preview = new FrameLayout(this);
        preview.setBackgroundColor(0xFF080D17);
        root.addView(preview, new LinearLayout.LayoutParams(-1, dp(300)));
        int alpha = (int) (255 * controlOpacity / 100f);
        int tint = Color.argb(alpha, 225, 232, 245);
        VirtualJoystickView movement = new VirtualJoystickView(this);
        movement.setAlpha(controlOpacity / 100f);
        movement.setContentDescription("Movement joystick");
        VirtualJoystickView camera = new VirtualJoystickView(this);
        camera.setAlpha(controlOpacity / 100f);
        camera.setContentDescription("Camera joystick");
        TextView attack = controlPill(selectedProfile.equals("SAILING") ? "FIRE" : "ATTACK", tint);
        TextView interact = controlPill(selectedProfile.equals("HORSE") ? "DISMOUNT" :
                selectedProfile.equals("SAILING") ? "BOARD" : "INTERACT", tint);
        TextView dodge = controlPill(selectedProfile.equals("COMBAT") ? "DODGE" : "JUMP", tint);
        FrameLayout.LayoutParams left = new FrameLayout.LayoutParams(dp(112 * controlScale / 100),
                dp(112 * controlScale / 100), Gravity.BOTTOM | (leftHanded ? Gravity.RIGHT : Gravity.LEFT));
        left.setMargins(dp(18), 0, dp(18), dp(18));
        preview.addView(movement, left);
        makeDraggableElement(preview, movement, "move_stick");
        movement.setListener((x, y, pressed) -> gameInputBridge.axis("move", x, y));
        FrameLayout.LayoutParams cam = new FrameLayout.LayoutParams(dp(104 * controlScale / 100),
                dp(104 * controlScale / 100), Gravity.TOP | (leftHanded ? Gravity.LEFT : Gravity.RIGHT));
        cam.setMargins(dp(18), dp(18), dp(18), 0);
        preview.addView(camera, cam);
        makeDraggableElement(preview, camera, "camera_stick");
        camera.setListener((x, y, pressed) -> gameInputBridge.axis("camera", x, y));
        FrameLayout.LayoutParams act = new FrameLayout.LayoutParams(dp(64 * controlScale / 100),
                dp(64 * controlScale / 100), Gravity.BOTTOM | (leftHanded ? Gravity.LEFT : Gravity.RIGHT));
        act.setMargins(dp(18), 0, dp(18), dp(22));
        preview.addView(attack, act);
        makeDraggable(preview, attack, "attack");
        FrameLayout.LayoutParams jump = new FrameLayout.LayoutParams(dp(52 * controlScale / 100),
                dp(52 * controlScale / 100), Gravity.BOTTOM | (leftHanded ? Gravity.LEFT : Gravity.RIGHT));
        jump.setMargins(dp(18), 0, dp(94), dp(92));
        preview.addView(dodge, jump);
        makeDraggable(preview, dodge, "dodge");
        FrameLayout.LayoutParams use = new FrameLayout.LayoutParams(dp(58 * controlScale / 100),
                dp(58 * controlScale / 100), Gravity.BOTTOM | (leftHanded ? Gravity.LEFT : Gravity.RIGHT));
        use.setMargins(dp(92), 0, dp(18), dp(100));
        preview.addView(interact, use);
        makeDraggable(preview, interact, "interact");
        inputStatus = body("INPUT TEST: touch controls and connected gamepads report here. Guest runtime is not connected.");
        root.addView(inputStatus);
        gameInputBridge.setListener(new GameInputBridge.Listener() {
            @Override public void onAction(String action, boolean pressed) {
                TextView target = inputStatus;
                if (target != null) target.setText("INPUT TEST / " + action.toUpperCase(java.util.Locale.US)
                        + (pressed ? " DOWN" : " UP") + "\\nGuest input: not connected");
            }
            @Override public void onAxis(String axis, float x, float y) {
                TextView target = inputStatus;
                if (target != null) target.setText(String.format(java.util.Locale.US,
                        "INPUT TEST / %s X %.2f Y %.2f\\nGuest input: not connected",
                        axis.toUpperCase(java.util.Locale.US), x, y));
            }
        });
        Button hand = actionButton(leftHanded ? "SWITCH TO RIGHT-HANDED" : "SWITCH TO LEFT-HANDED");
        root.addView(hand, matchWrap());
        hand.setOnClickListener(v -> { leftHanded = !leftHanded; savePreferences(); showControls(); });
        Button edit = actionButton(editControls ? "DONE EDITING" : "CUSTOMIZE CONTROL SIZE & OPACITY");
        root.addView(edit, matchWrap());
        edit.setOnClickListener(v -> { editControls = !editControls; showControls(); });
        if (editControls) {
            addSlider("BUTTON SIZE", 70, 140, controlScale, value -> {
                controlScale = value; savePreferences();
            });
            addSlider("BUTTON OPACITY", 25, 100, controlOpacity, value -> {
                controlOpacity = value; savePreferences();
            });
            Button reset = actionButton("RESET CONTROL LAYOUT");
            root.addView(reset, matchWrap());
            reset.setOnClickListener(v -> {
                controlScale = 100; controlOpacity = 72; leftHanded = false;
                String prefix = "control_" + selectedProfile + "_";
                SharedPreferences.Editor editor = prefs.edit();
                for (String key : new String[]{"move_stick", "camera_stick", "attack", "dodge", "interact"}) {
                    editor.remove(prefix + key + "_x").remove(prefix + key + "_y");
                }
                editor.apply();
                savePreferences(); showControls();
            });
        }
        addSection(root, "PROFILE BEHAVIOUR",
                selectedProfile.equals("EXPLORATION") ? "Move / camera / jump / interact" :
                selectedProfile.equals("COMBAT") ? "Move / camera / attack / dodge / interact" :
                selectedProfile.equals("HORSE") ? "Steer / camera / accelerate / brake / dismount" :
                "Steer / camera / accelerate / fire / board");
    }

    private void makeDraggableElement(FrameLayout parent, View control, String key) {
        final String prefix = "control_" + selectedProfile + "_" + key;
        int savedX = prefs.getInt(prefix + "_x", -1);
        int savedY = prefs.getInt(prefix + "_y", -1);
        if (savedX >= 0 && savedY >= 0) {
            FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams) control.getLayoutParams();
            lp.gravity = Gravity.TOP | Gravity.LEFT;
            lp.leftMargin = savedX;
            lp.topMargin = savedY;
            control.setLayoutParams(lp);
        }
        control.setOnTouchListener((view, event) -> {
            if (!editControls) {
                if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
                    gameInputBridge.action(key, true);
                    return true;
                }
                if (event.getActionMasked() == MotionEvent.ACTION_UP
                        || event.getActionMasked() == MotionEvent.ACTION_CANCEL) {
                    gameInputBridge.action(key, false);
                    return true;
                }
                return true;
            }
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    view.setTag(new float[]{event.getRawX(), event.getRawY(), view.getX(), view.getY()});
                    return true;
                case MotionEvent.ACTION_MOVE:
                    Object tag = view.getTag();
                    if (!(tag instanceof float[])) return false;
                    float[] start = (float[]) tag;
                    int x = clamp((int)(start[2] + event.getRawX() - start[0]), 0,
                            Math.max(0, parent.getWidth() - view.getWidth()));
                    int y = clamp((int)(start[3] + event.getRawY() - start[1]), 0,
                            Math.max(0, parent.getHeight() - view.getHeight()));
                    FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams) view.getLayoutParams();
                    lp.gravity = Gravity.TOP | Gravity.LEFT;
                    lp.leftMargin = x;
                    lp.topMargin = y;
                    view.setLayoutParams(lp);
                    return true;
                case MotionEvent.ACTION_UP:
                    FrameLayout.LayoutParams finalLp = (FrameLayout.LayoutParams)view.getLayoutParams();
                    prefs.edit().putInt(prefix + "_x", finalLp.leftMargin)
                            .putInt(prefix + "_y", finalLp.topMargin).apply();
                    view.setTag(null);
                    return true;
                case MotionEvent.ACTION_CANCEL:
                    view.setTag(null);
                    return true;
                default: return true;
            }
        });
    }

    private void makeDraggable(FrameLayout parent, TextView control, String key) {
        control.setClickable(true);
        final String prefix = "control_" + selectedProfile + "_" + key;
        final String xKey = prefix + "_x";
        final String yKey = prefix + "_y";
        int savedX = prefs.getInt(xKey, -1);
        int savedY = prefs.getInt(yKey, -1);
        if (savedX >= 0 && savedY >= 0) {
            FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams) control.getLayoutParams();
            lp.gravity = Gravity.TOP | Gravity.LEFT;
            lp.leftMargin = Math.min(savedX, Math.max(0, dp(360)));
            lp.topMargin = Math.min(savedY, dp(220));
            control.setLayoutParams(lp);
        }
        control.setOnTouchListener((view, event) -> {
            if (!editControls) return false;
            switch (event.getActionMasked()) {
                case android.view.MotionEvent.ACTION_DOWN:
                    view.setTag(new float[]{event.getRawX(), event.getRawY(), view.getX(), view.getY()});
                    return true;
                case android.view.MotionEvent.ACTION_MOVE:
                    Object tag = view.getTag();
                    if (!(tag instanceof float[])) return false;
                    float[] start = (float[]) tag;
                    int x = clamp((int) (start[2] + (event.getRawX() - start[0])), 0,
                            Math.max(0, parent.getWidth() - view.getWidth()));
                    int y = clamp((int) (start[3] + (event.getRawY() - start[1])), 0,
                            Math.max(0, parent.getHeight() - view.getHeight()));
                    FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams) view.getLayoutParams();
                    lp.gravity = Gravity.TOP | Gravity.LEFT;
                    lp.leftMargin = x;
                    lp.topMargin = y;
                    view.setLayoutParams(lp);
                    return true;
                case android.view.MotionEvent.ACTION_UP:
                    FrameLayout.LayoutParams finalLp = (FrameLayout.LayoutParams) view.getLayoutParams();
                    prefs.edit().putInt(xKey, finalLp.leftMargin).putInt(yKey, finalLp.topMargin).apply();
                    view.setTag(null);
                    return true;
                case android.view.MotionEvent.ACTION_CANCEL:
                    view.setTag(null);
                    return true;
                default: return true;
            }
        });
    }

    private interface IntChange { void changed(int value); }
    private void addSlider(String label, int min, int max, int value, IntChange callback) {
        addSection(root, label, value + (label.equals("BUTTON SIZE") ? "%" : "%"));
        SeekBar seek = new SeekBar(this);
        seek.setMax(max - min);
        seek.setProgress(value - min);
        root.addView(seek);
        seek.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(SeekBar bar, int progress, boolean user) {
                if (user) callback.changed(progress + min);
            }
            @Override public void onStartTrackingTouch(SeekBar bar) { }
            @Override public void onStopTrackingTouch(SeekBar bar) {
                if (label.equals("BUTTON SIZE") || label.equals("BUTTON OPACITY")) showControls();
            }
        });
    }

    private void showLibrary() {
        resetRoot("LIBRARY");
        addSection(root, "GAME LIBRARY", "Select your legally obtained Origins installation folder. SiwaDroid scans for the executable only; it does not download or bypass game licensing.");
        Button choose = actionButton("SELECT GAME FOLDER");
        root.addView(choose, matchWrap());
        choose.setOnClickListener(v -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
            intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
            startActivityForResult(intent, REQUEST_GAME_FOLDER);
        });
        addSection(root, "SELECTED FOLDER", selectedGameFolder == null ? "No folder selected." : selectedGameFolder);
        libraryStatus = body("Select a folder to scan for ACOrigins.exe.");
        root.addView(libraryStatus);

        addSection(root, "BASE RUNTIME", "Install the pinned ARM64 Linux/glibc rootfs and Box64 bundle into app-private storage. Approx. 67 MiB download plus extraction space. This does not install or launch the game.");
        runtimeInstallButton = actionButton("INSTALL / REPAIR ARM64 BASE RUNTIME");
        root.addView(runtimeInstallButton, matchWrap());
        boolean arm64Host = false;
        for (String abi : Build.SUPPORTED_ABIS) arm64Host |= "arm64-v8a".equals(abi);
        runtimeInstallButton.setEnabled(arm64Host && !runtimeInstallInFlight.get());
        if (!arm64Host) runtimeInstallButton.setText("ARM64 RUNTIME NOT AVAILABLE FOR THIS DEVICE");
        runtimeInstallButton.setOnClickListener(v -> startBaseRuntimeInstall());
        Button scan = actionButton("SCAN FOR ACORIGINS.EXE");
        root.addView(scan, matchWrap());
        scan.setOnClickListener(v -> scanSelectedGameFolder());
        Button clear = actionButton("REMOVE FOLDER ACCESS");
        root.addView(clear, matchWrap());
        clear.setOnClickListener(v -> {
            if (selectedGameFolder != null) {
                Uri old = Uri.parse(selectedGameFolder);
                try { getContentResolver().releasePersistableUriPermission(old, Intent.FLAG_GRANT_READ_URI_PERMISSION); }
                catch (SecurityException ignored) { }
                try { getContentResolver().releasePersistableUriPermission(old, Intent.FLAG_GRANT_WRITE_URI_PERMISSION); }
                catch (SecurityException ignored) { }
            }
            selectedGameFolder = null;
            prefs.edit().remove("game_folder_uri").remove("game_executable_uri").apply();
            showLibrary();
        });
        addSection(root, "RUNTIME COMPONENT READINESS", RuntimeStatus.report(this));
        addSection(root, "LAUNCH STATUS", "Executable discovery is not game execution. A complete runtime and working graphics translation path are still required.");
        if (selectedGameFolder != null) scanSelectedGameFolder();
    }

    private void startBaseRuntimeInstall() {
        if (libraryStatus == null || !runtimeInstallInFlight.compareAndSet(false, true)) return;
        final TextView target = libraryStatus;
        final Button button = runtimeInstallButton;
        if (button != null) button.setEnabled(false);
        target.setText("Preparing verified ARM64 runtime downloads...");
        try {
            worker.execute(() -> {
                RuntimeBundleInstaller.InstallResult result =
                        RuntimeBundleInstaller.installBaseRuntime(this, (stage, completed, total) -> {
                            runOnUiThread(() -> {
                                if (activityDestroyed || libraryStatus != target) return;
                                String progress;
                                if (total > 0) {
                                    int percent = (int) Math.min(100, (completed * 100L) / total);
                                    progress = percent + "%  /  " + (completed / (1024L * 1024L))
                                            + " of " + (total / (1024L * 1024L)) + " MiB";
                                } else {
                                    progress = (completed / (1024L * 1024L)) + " MiB extracted";
                                }
                                target.setText(stage + "\\n" + progress);
                            });
                        });
                runtimeInstallInFlight.set(false);
                runOnUiThread(() -> {
                    if (activityDestroyed || libraryStatus != target) return;
                    target.setText((result.success ? "BASE RUNTIME INSTALLED\\n" : "BASE RUNTIME INSTALL FAILED\\n")
                            + result.message + "\\n\\n" + RuntimeStatus.report(this));
                    if (runtimeInstallButton != null) runtimeInstallButton.setEnabled(true);
                });
            });
        } catch (java.util.concurrent.RejectedExecutionException ignored) {
            runtimeInstallInFlight.set(false);
            if (button != null) button.setEnabled(true);
            target.setText("Runtime installer could not start because the app is shutting down.");
        }
    }

    private void scanSelectedGameFolder() {
        if (selectedGameFolder == null || libraryStatus == null) return;
        final Uri tree = Uri.parse(selectedGameFolder);
        final TextView target = libraryStatus;
        target.setText("Scanning selected folder...");
        try {
            worker.execute(() -> {
                GameLibraryStore.ScanResult result = GameLibraryStore.scan(this, tree);
                runOnUiThread(() -> {
                    if (activityDestroyed || libraryStatus != target) return;
                    target.setText(result.message + "\nFiles inspected: " + result.filesVisited
                            + (result.relativePath == null ? "" : "\nExecutable: " + result.relativePath));
                    if (result.found) prefs.edit().putString("game_executable_uri", result.executableUri).apply();
                    else prefs.edit().remove("game_executable_uri").apply();
                });
            });
        } catch (java.util.concurrent.RejectedExecutionException ignored) {
            target.setText("Scanner unavailable while app is shutting down.");
        }
    }

    @Override protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != REQUEST_GAME_FOLDER || resultCode != RESULT_OK || data == null) return;
        Uri tree = data.getData();
        if (tree == null) return;
        int flags = data.getFlags() & (Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
        try {
            getContentResolver().takePersistableUriPermission(tree, flags);
            selectedGameFolder = tree.toString();
            prefs.edit().putString("game_folder_uri", selectedGameFolder).remove("game_executable_uri").apply();
            showLibrary();
        } catch (SecurityException e) {
            Toast.makeText(this, "Android did not grant persistent folder access.", Toast.LENGTH_LONG).show();
        }
    }

    private void showSettings() {
        resetRoot("SETTINGS");
        addSection(root, "GRAPHICS PRESET", "These are saved target settings. They do not alter game rendering until a compatible runtime exists.");
        addChoice("PERFORMANCE", graphicsPreset.equals("PERFORMANCE"), () -> setGraphics("PERFORMANCE"));
        addChoice("BALANCED", graphicsPreset.equals("BALANCED"), () -> setGraphics("BALANCED"));
        addChoice("QUALITY", graphicsPreset.equals("QUALITY"), () -> setGraphics("QUALITY"));
        addSection(root, "TARGET RESOLUTION", resolution);
        addChoice("854 × 480", resolution.equals("854 × 480"), () -> { resolution = "854 × 480"; savePreferences(); showSettings(); });
        addChoice("960 × 540", resolution.equals("960 × 540"), () -> { resolution = "960 × 540"; savePreferences(); showSettings(); });
        addChoice("1280 × 720", resolution.equals("1280 × 720"), () -> { resolution = "1280 × 720"; savePreferences(); showSettings(); });
        addSection(root, "FRAME-RATE CAP", frameCap + " FPS");
        for (int fps : new int[]{30,45,60})
            addChoice(fps + " FPS", frameCap == fps, () -> { frameCap = fps; savePreferences(); showSettings(); });
        addSection(root, "DEVICE POLICY", "Use conservative memory limits. Reduce resolution and frame cap on thermal throttling. Settings are stored locally on this device.");
        Button reset = actionButton("RESET ALL BETA SETTINGS");
        root.addView(reset, matchWrap());
        reset.setOnClickListener(v -> {
            prefs.edit().clear().apply();
            loadPreferences();
            Toast.makeText(this, "Settings reset", Toast.LENGTH_SHORT).show();
            showSettings();
        });
    }

    private void setGraphics(String value) {
        graphicsPreset = value;
        if (value.equals("PERFORMANCE")) { resolution = "854 × 480"; frameCap = 30; }
        if (value.equals("BALANCED")) { resolution = "960 × 540"; frameCap = 30; }
        if (value.equals("QUALITY")) { resolution = "1280 × 720"; frameCap = 30; }
        savePreferences();
        showSettings();
    }

    private void addChoice(String label, boolean selected, Runnable action) {
        Button b = actionButton((selected ? "✓  " : "    ") + label);
        root.addView(b, matchWrap());
        b.setOnClickListener(v -> action.run());
    }

    private void showDevice() {
        resetRoot("DEVICE");
        addSection(root, "DEVICE PROFILE", Build.MANUFACTURER + " " + Build.MODEL
                + "\nAndroid " + Build.VERSION.RELEASE + " (API " + Build.VERSION.SDK_INT
                + ")\nABIs: " + join(Build.SUPPORTED_ABIS));
        addSection(root, "PHYSICAL CONTROLLERS", connectedGamepadsReport());
        diagnosticsStatus = body("Scanning Vulkan device, extensions, features and memory limits...");
        root.addView(diagnosticsStatus);
        refreshButton = actionButton("REFRESH VULKAN DIAGNOSTICS");
        root.addView(refreshButton, matchWrap());
        refreshButton.setOnClickListener(v -> scheduleDiagnostics());
        addSection(root, "COMPATIBILITY STATUS", "Vulkan surface + 3D draw: validated on Redmi Note 14 Pro 5G\n"
                + "CPU translation: not integrated\nWine / Windows APIs: not integrated\n"
                + "Direct3D translation: not integrated\nGame execution: unavailable");
        scheduleDiagnostics();
    }

    private void scheduleDiagnostics() {
        if (activityDestroyed || diagnosticsStatus == null
                || !probeInFlight.compareAndSet(false, true)) return;
        if (refreshButton != null) refreshButton.setEnabled(false);
        diagnosticsStatus.setText("Scanning Vulkan device...");
        try {
            worker.execute(() -> {
                String report;
                try { report = nativeVulkanReport(); }
                catch (UnsatisfiedLinkError e) { report = "Native Vulkan probe unavailable."; }
                catch (RuntimeException e) { report = "Probe error: " + e.getClass().getSimpleName(); }
                finally { probeInFlight.set(false); }
                final String output = report;
                runOnUiThread(() -> {
                    if (!activityDestroyed && !isFinishing() && !isDestroyed() && diagnosticsStatus != null) {
                        diagnosticsStatus.setText(output);
                        if (refreshButton != null) refreshButton.setEnabled(true);
                    }
                });
            });
        } catch (java.util.concurrent.RejectedExecutionException ignored) { probeInFlight.set(false); }
    }

    private void addNav(LinearLayout nav, String label, boolean active, Runnable action) {
        Button b = actionButton(label);
        b.setTextSize(9);
        b.setTextColor(active ? 0xFF79B8FF : 0xFFD2D5DC);
        nav.addView(b, new LinearLayout.LayoutParams(0, dp(42), 1));
        b.setOnClickListener(v -> action.run());
    }

    private void addSection(LinearLayout parent, String heading, String value) {
        TextView h = text(heading, 12, 0xFF79B8FF, true);
        LinearLayout.LayoutParams hp = new LinearLayout.LayoutParams(-1, -2);
        hp.topMargin = dp(20);
        parent.addView(h, hp);
        if (value != null && !value.isEmpty()) {
            TextView v = body(value);
            LinearLayout.LayoutParams vp = new LinearLayout.LayoutParams(-1, -2);
            vp.topMargin = dp(7);
            parent.addView(v, vp);
        }
    }

    private TextView controlPill(String label, int color) {
        TextView v = text(label, 10, color, true);
        v.setGravity(Gravity.CENTER);
        v.setBackgroundColor(0x553B465A);
        return v;
    }

    private TextView text(String value, int size, int color, boolean bold) {
        TextView v = new TextView(this);
        v.setText(value); v.setTextSize(size); v.setTextColor(color);
        if (bold) v.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        return v;
    }

    private TextView body(String value) {
        TextView v = text(value, 14, 0xFFD2D5DC, false);
        v.setLineSpacing(dp(4), 1.0f);
        return v;
    }

    private Button actionButton(String value) {
        Button b = new Button(this);
        b.setText(value); b.setTextSize(11); b.setAllCaps(false);
        return b;
    }

    private LinearLayout.LayoutParams matchWrap() {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(-1, -2);
        p.topMargin = dp(8);
        return p;
    }

    private int dp(int value) {
        return (int) (value * getResources().getDisplayMetrics().density + 0.5f);
    }

    private static int clamp(int v, int min, int max) { return Math.max(min, Math.min(max, v)); }
    private static boolean isProfile(String p) {
        for (String profile : PROFILES) if (profile.equals(p)) return true;
        return false;
    }
    private static String join(String[] values) {
        if (values == null || values.length == 0) return "Unavailable";
        StringBuilder b = new StringBuilder();
        for (String value : values) { if (b.length() > 0) b.append(", "); b.append(value); }
        return b.toString();
    }

    private String connectedGamepadsReport() {
        StringBuilder report = new StringBuilder();
        int count = 0;
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            if (!AndroidController.isGamepad(device)) continue;
            if (count++ > 0) report.append("\\n");
            report.append(device.getName())
                    .append("  /  vendor 0x").append(Integer.toHexString(device.getVendorId()))
                    .append("  /  product 0x").append(Integer.toHexString(device.getProductId()));
        }
        if (count == 0) return "No gamepad detected. Bluetooth and USB controllers are supported by the Android input mapper.";
        return count + " controller(s) detected\\n" + report
                + "\\nInput is currently reported by SiwaDroid but is not yet forwarded to a Windows game.";
    }

    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        if (androidController.dispatchKey(event)) return true;
        return super.dispatchKeyEvent(event);
    }

    @Override public boolean dispatchGenericMotionEvent(MotionEvent event) {
        if (androidController.dispatchMotion(event)) return true;
        return super.dispatchGenericMotionEvent(event);
    }

    @Override protected void onDestroy() {
        activityDestroyed = true;
        surfaceGeneration.incrementAndGet();
        worker.shutdownNow();
        super.onDestroy();
    }
}

package com.winlator;

import android.app.AlertDialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ActivityInfo;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.provider.DocumentsContract;
import android.provider.Settings;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;


import com.winlator.container.Container;
import com.winlator.container.ContainerManager;
import com.winlator.box64.Box64Preset;
import com.winlator.core.AppUtils;
import com.winlator.core.FileUtils;
import com.winlator.inputcontrols.ControlsProfile;
import com.winlator.inputcontrols.InputControlsManager;
import com.winlator.xenvironment.RootFSInstaller;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import com.winlator.xenvironment.RootFS;
import com.winlator.widget.FrameRating;

import java.io.File;

public final class OriginsActivity extends MainActivity {
    private static final int REQUEST_GAME_FOLDER = 7401;
    private static final int REQUEST_ALL_FILES = 7402;
    private static final int REQUEST_CONTROLS = 7403;
    private static final String PREFS = "siwadroid_origins";
    private static final String PROFILE_NAME = "SiwaDroid - Assassin's Creed Origins";

    private final Handler handler = new Handler();
    private TextView runtimeStatus;
    private TextView gameStatus;
    private TextView folderPath;
    private Button storageButton;
    private Button selectFolderButton;
    private Button playButton;
    private Button performanceButton;
    private Button controlsButton;
    private String gameDirectory;
    private Container originsContainer;
    private boolean activityActive;
    private boolean launching;
    private boolean creatingOriginsContainer;
    private int controlsProfileId = -1;

    private final Runnable refreshTask = new Runnable() {
        @Override public void run() {
            if (!activityActive) return;
            refreshState();
            handler.postDelayed(this, 1500L);
        }
    };

    @Override
    protected void onCreate(Bundle state) {
        getIntent().putExtra("siwadroid_origins_launcher", true);
        super.onCreate(state);
        setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE);
        applyImmersiveMode();

        SharedPreferences preferences = getSharedPreferences(PREFS, MODE_PRIVATE);
        gameDirectory = preferences.getString("game_directory", null);
        if ((gameDirectory == null || gameDirectory.isEmpty()) && hasAllFilesAccess()) {
            File defaultFolder = new File(Environment.getExternalStorageDirectory(),
                    "Download/ACOrigins/Assassins Creed Origins");
            if (defaultFolder.isDirectory()) gameDirectory = defaultFolder.getAbsolutePath();
        }

        buildInterface();
        activityActive = true;
        refreshState();
        handler.postDelayed(refreshTask, 1500L);
    }

    @Override
    protected void onResume() {
        super.onResume();
        launching = false;
        applyImmersiveMode();
        activityActive = true;
        handler.removeCallbacks(refreshTask);
        refreshState();
        handler.postDelayed(refreshTask, 500L);
    }

    @Override
    protected void onPause() {
        activityActive = false;
        handler.removeCallbacks(refreshTask);
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        activityActive = false;
        handler.removeCallbacksAndMessages(null);
        super.onDestroy();
    }

    @Override
    public void onBackPressed() {
        if (launching) return;
        finish();
    }

    private void applyImmersiveMode() {
        Window window = getWindow();
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        View decor = window.getDecorView();
        decor.setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                        | View.SYSTEM_UI_FLAG_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
    }

    private void buildInterface() {
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setBackgroundColor(Color.rgb(8, 9, 12));

        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setGravity(Gravity.CENTER_HORIZONTAL);
        page.setPadding(dp(22), dp(20), dp(22), dp(24));
        scroll.addView(page);
        setContentView(scroll);

        TextView eyebrow = new TextView(this);
        eyebrow.setText("SIWADROID  /  ANDROID GAME RUNTIME");
        eyebrow.setTextColor(Color.rgb(221, 68, 75));
        eyebrow.setTextSize(11);
        eyebrow.setLetterSpacing(0.16f);
        eyebrow.setTypeface(Typeface.create("sans-serif-medium", Typeface.BOLD));
        page.addView(eyebrow, fullWidth());

        TextView title = new TextView(this);
        title.setText("ASSASSIN'S CREED\nORIGINS");
        title.setTextColor(Color.WHITE);
        title.setTextSize(27);
        title.setLineSpacing(0, 0.92f);
        title.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        title.setGravity(Gravity.CENTER);
        LinearLayout.LayoutParams titleParams = fullWidth();
        titleParams.topMargin = dp(12);
        page.addView(title, titleParams);

        TextView subtitle = new TextView(this);
        subtitle.setText("A GAME-SPECIFIC ANDROID LAUNCHER");
        subtitle.setTextColor(Color.rgb(145, 150, 160));
        subtitle.setTextSize(10);
        subtitle.setLetterSpacing(0.12f);
        subtitle.setGravity(Gravity.CENTER);
        LinearLayout.LayoutParams subtitleParams = fullWidth();
        subtitleParams.topMargin = dp(5);
        page.addView(subtitle, subtitleParams);

        LinearLayout runtimeCard = card();
        LinearLayout.LayoutParams cardParams = fullWidth();
        cardParams.topMargin = dp(18);
        page.addView(runtimeCard, cardParams);

        TextView runtimeLabel = smallLabel("RUNTIME");
        runtimeCard.addView(runtimeLabel, fullWidth());
        runtimeStatus = bodyText("Checking runtime installation...");
        LinearLayout.LayoutParams runtimeTextParams = fullWidth();
        runtimeTextParams.topMargin = dp(7);
        runtimeCard.addView(runtimeStatus, runtimeTextParams);

        LinearLayout gameCard = card();
        LinearLayout.LayoutParams gameCardParams = fullWidth();
        gameCardParams.topMargin = dp(10);
        page.addView(gameCard, gameCardParams);
        gameCard.addView(smallLabel("GAME INSTALLATION"), fullWidth());
        folderPath = bodyText("No game folder selected");
        LinearLayout.LayoutParams pathParams = fullWidth();
        pathParams.topMargin = dp(7);
        gameCard.addView(folderPath, pathParams);
        gameStatus = bodyText("Select the folder containing ACOrigins.exe.");
        LinearLayout.LayoutParams gameStatusParams = fullWidth();
        gameStatusParams.topMargin = dp(6);
        gameCard.addView(gameStatus, gameStatusParams);

        storageButton = actionButton("GRANT GAME FOLDER ACCESS", false);
        LinearLayout.LayoutParams storageParams = fullWidth();
        storageParams.topMargin = dp(12);
        page.addView(storageButton, storageParams);
        storageButton.setOnClickListener(v -> requestAllFilesAccess());

        selectFolderButton = actionButton("SELECT GAME FOLDER", false);
        LinearLayout.LayoutParams selectParams = fullWidth();
        selectParams.topMargin = dp(8);
        page.addView(selectFolderButton, selectParams);
        selectFolderButton.setOnClickListener(v -> selectGameFolder());

        playButton = actionButton("PLAY ORIGINS", true);
        LinearLayout.LayoutParams playParams = fullWidth();
        playParams.topMargin = dp(14);
        page.addView(playButton, playParams);
        playButton.setOnClickListener(v -> launchOrigins());

        LinearLayout settingsRow = new LinearLayout(this);
        settingsRow.setOrientation(LinearLayout.HORIZONTAL);
        settingsRow.setGravity(Gravity.CENTER);
        LinearLayout.LayoutParams settingsParams = fullWidth();
        settingsParams.topMargin = dp(8);
        page.addView(settingsRow, settingsParams);

        performanceButton = actionButton("PERFORMANCE", false);
        LinearLayout.LayoutParams half = new LinearLayout.LayoutParams(0, dp(46), 1);
        half.rightMargin = dp(5);
        settingsRow.addView(performanceButton, half);
        performanceButton.setOnClickListener(v -> showPerformanceSettings());

        controlsButton = actionButton("TOUCH CONTROLS", false);
        LinearLayout.LayoutParams half2 = new LinearLayout.LayoutParams(0, dp(46), 1);
        half2.leftMargin = dp(5);
        settingsRow.addView(controlsButton, half2);
        controlsButton.setOnClickListener(v -> editTouchControls());

        TextView note = new TextView(this);
        note.setText("Windows compatibility runtime runs behind SiwaDroid. Game files are selected from your device and are not included in this APK.");
        note.setTextColor(Color.rgb(112, 117, 127));
        note.setTextSize(10);
        note.setGravity(Gravity.CENTER);
        note.setLineSpacing(dp(2), 1.0f);
        LinearLayout.LayoutParams noteParams = fullWidth();
        noteParams.topMargin = dp(16);
        page.addView(note, noteParams);
    }

    private void refreshState() {
        if (runtimeStatus == null) return;

        boolean storageReady = hasAllFilesAccess();
        storageButton.setVisibility(Build.VERSION.SDK_INT >= 30 && !storageReady ? View.VISIBLE : View.GONE);
        selectFolderButton.setEnabled(storageReady);
        selectFolderButton.setAlpha(storageReady ? 1.0f : 0.42f);

        if (storageReady && (gameDirectory == null || gameDirectory.isEmpty())) {
            File defaultFolder = new File(Environment.getExternalStorageDirectory(),
                    "Download/ACOrigins/Assassins Creed Origins");
            if (defaultFolder.isDirectory()) gameDirectory = defaultFolder.getAbsolutePath();
        }

        File executable = gameDirectory != null ? new File(gameDirectory, "ACOrigins.exe") : null;
        boolean hasGameArchives = hasValidGameArchives(gameDirectory);
        boolean executableFound = executable != null && executable.isFile();
        boolean gameReady = storageReady && executableFound && hasGameArchives;
        if (folderPath != null) {
            folderPath.setText(gameDirectory == null || gameDirectory.isEmpty()
                    ? "No game folder selected" : gameDirectory);
        }

        if (!storageReady) {
            gameStatus.setText("Android requires All files access so the Windows runtime can read the game folder.");
        } else if (gameReady) {
            gameStatus.setText("ACOrigins.exe and non-empty DataPC game archives were found.");
            getSharedPreferences(PREFS, MODE_PRIVATE).edit()
                    .putString("game_directory", gameDirectory).apply();
        } else if (executableFound) {
            gameStatus.setText("ACOrigins.exe found, but DataPC*.forge game archives are missing or empty.");
        } else {
            gameStatus.setText("ACOrigins.exe not found. Select the game's installation folder.");
        }

        RootFS rootFS = RootFS.find(this);
        boolean rootFSReady = rootFS.isValid() && rootFS.getVersion() >= RootFSInstaller.LATEST_VERSION;
        originsContainer = rootFSReady ? findOriginsContainer() : null;
        if (originsContainer != null) {
            ensureRuntimeDefaults(originsContainer);
            runtimeStatus.setText("Origins profile ready  •  " + originsContainer.getScreenSize()
                    + "  •  Box64 " + originsContainer.getBox64Preset());
        } else if (rootFSReady) {
            runtimeStatus.setText(creatingOriginsContainer
                    ? "Creating the Origins runtime profile..."
                    : "Preparing the Origins runtime profile...");
            if (!creatingOriginsContainer) createOriginsContainer();
        } else if (rootFS.isValid()) {
            runtimeStatus.setText("Updating the Linux runtime. Keep SiwaDroid open during setup.");
        } else {
            runtimeStatus.setText("Installing the Linux runtime. Keep SiwaDroid open during first setup.");
        }

        boolean runtimeReady = originsContainer != null;
        playButton.setEnabled(gameReady && runtimeReady && !launching);
        playButton.setAlpha(playButton.isEnabled() ? 1.0f : 0.42f);
    }

    private Container findOriginsContainer() {
        try {
            if (!RootFS.find(this).isValid()) return null;
            ContainerManager manager = new ContainerManager(this);
            for (Container container : manager.getContainers()) {
                if (PROFILE_NAME.equals(container.getName())) return container;
            }
        } catch (RuntimeException error) {
            android.util.Log.e("SiwaDroid", "Could not inspect Origins runtime profile", error);
        }
        return null;
    }

    private void ensureRuntimeDefaults(Container container) {
        boolean changed = false;
        if (container.getHUDMode() != FrameRating.Mode.FULL.ordinal()) {
            container.setHUDMode((byte)FrameRating.Mode.FULL.ordinal());
            changed = true;
        }
        if (container.getGraphicsDriver() == null || container.getGraphicsDriver().isEmpty()) {
            container.setGraphicsDriver(com.winlator.container.GraphicsDrivers.getDefaultDriver(this));
            changed = true;
        }
        if (container.getDXWrapper() == null || container.getDXWrapper().isEmpty()) {
            container.setDXWrapper(com.winlator.container.DXWrappers.DXVK);
            changed = true;
        }
        if (container.getBox64Preset() == null || container.getBox64Preset().isEmpty()) {
            container.setBox64Preset(Box64Preset.PERFORMANCE);
            changed = true;
        }
        int profileId = ensureOriginsControlsProfile();
        if (!String.valueOf(profileId).equals(container.getExtra("controlsProfile"))) {
            container.putExtra("controlsProfile", String.valueOf(profileId));
            changed = true;
        }
        if (changed) container.saveData();
    }

    private void createOriginsContainer() {
        if (creatingOriginsContainer) return;
        creatingOriginsContainer = true;
        try {
            JSONObject data = new JSONObject();
            data.put("name", PROFILE_NAME);
            data.put("screenSize", "960x540");
            data.put("graphicsDriver", com.winlator.container.GraphicsDrivers.getDefaultDriver(this));
            data.put("dxwrapper", com.winlator.container.DXWrappers.DXVK);
            data.put("box64Preset", Box64Preset.PERFORMANCE);
            data.put("extraData", new JSONObject());
            ContainerManager manager = new ContainerManager(this);
            manager.createContainerAsync(data, container -> {
                creatingOriginsContainer = false;
                if (isFinishing() || isDestroyed()) return;
                if (container == null) {
                    runtimeStatus.setText("Could not create the Origins profile. Check free storage and restart SiwaDroid to retry.");
                } else {
                    ensureRuntimeDefaults(container);
                    originsContainer = container;
                    refreshState();
                }
            });
        } catch (JSONException | RuntimeException error) {
            creatingOriginsContainer = false;
            android.util.Log.e("SiwaDroid", "Origins profile creation failed", error);
            runtimeStatus.setText("Origins profile setup failed: " + error.getClass().getSimpleName());
        }
    }

    private int ensureOriginsControlsProfile() {
        if (controlsProfileId > 0) return controlsProfileId;
        InputControlsManager controlsManager = new InputControlsManager(this);
        ControlsProfile profile = null;
        for (ControlsProfile candidate : controlsManager.getProfiles(true)) {
            if ("Assassin's Creed Origins".equals(candidate.getName())) {
                profile = candidate;
                break;
            }
        }

        if (profile != null) {
            File profileFile = ControlsProfile.getProfileFile(this, profile.id);
            try {
                JSONObject saved = new JSONObject(FileUtils.readString(profileFile));
                JSONArray savedElements = saved.optJSONArray("elements");
                if (savedElements != null && savedElements.length() > 0) {
                    controlsProfileId = profile.id;
                    return controlsProfileId;
                }
            } catch (JSONException ignored) { }
        } else {
            profile = controlsManager.createProfile("Assassin's Creed Origins");
        }

        try {
            JSONObject data = new JSONObject();
            data.put("id", profile.id);
            data.put("name", "Assassin's Creed Origins");
            data.put("cursorSpeed", 1.15);
            JSONArray elements = new JSONArray();
            addOriginsControl(elements, "STICK", "CIRCLE",
                    new String[]{"KEY_W", "KEY_D", "KEY_S", "KEY_A"}, 1.18, 0.12, 0.74, "MOVE");
            addOriginsControl(elements, "TRACKPAD", "CIRCLE",
                    new String[]{"MOUSE_MOVE_UP", "MOUSE_MOVE_RIGHT", "MOUSE_MOVE_DOWN", "MOUSE_MOVE_LEFT"},
                    1.20, 0.72, 0.72, "CAMERA");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"MOUSE_LEFT_BUTTON", "NONE", "NONE", "NONE"}, 0.90, 0.91, 0.77, "ATTACK");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"MOUSE_RIGHT_BUTTON", "NONE", "NONE", "NONE"}, 0.82, 0.77, 0.57, "AIM");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"KEY_SPACE", "NONE", "NONE", "NONE"}, 0.85, 0.91, 0.59, "PARKOUR");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"KEY_E", "NONE", "NONE", "NONE"}, 0.80, 0.78, 0.88, "INTERACT");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"KEY_F", "NONE", "NONE", "NONE"}, 0.78, 0.63, 0.86, "ASSASSINATE");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"KEY_SHIFT_L", "NONE", "NONE", "NONE"}, 0.78, 0.12, 0.48, "SPRINT");
            addOriginsControl(elements, "BUTTON", "CIRCLE",
                    new String[]{"KEY_Q", "NONE", "NONE", "NONE"}, 0.72, 0.50, 0.88, "TOOL");
            addOriginsControl(elements, "BUTTON", "ROUND_RECT",
                    new String[]{"KEY_TAB", "NONE", "NONE", "NONE"}, 0.68, 0.50, 0.11, "MAP");
            addOriginsControl(elements, "BUTTON", "ROUND_RECT",
                    new String[]{"KEY_ESC", "NONE", "NONE", "NONE"}, 0.68, 0.13, 0.11, "MENU");
            data.put("elements", elements);
            FileUtils.writeString(ControlsProfile.getProfileFile(this, profile.id), data.toString());
            controlsProfileId = profile.id;
            return controlsProfileId;
        } catch (JSONException | RuntimeException error) {
            android.util.Log.e("SiwaDroid", "Could not write Origins touch controls", error);
            return profile.id;
        }
    }

    private void addOriginsControl(JSONArray elements, String type, String shape,
                                   String[] bindings, double scale, double x, double y,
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

    private boolean hasAllFilesAccess() {
        return Build.VERSION.SDK_INT < 30 || Environment.isExternalStorageManager();
    }

    private void requestAllFilesAccess() {
        if (Build.VERSION.SDK_INT < 30 || hasAllFilesAccess()) {
            selectGameFolder();
            return;
        }
        try {
            Intent intent = new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                    Uri.parse("package:" + getPackageName()));
            startActivityForResult(intent, REQUEST_ALL_FILES);
        } catch (RuntimeException error) {
            try {
                startActivityForResult(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION),
                        REQUEST_ALL_FILES);
            } catch (RuntimeException ignored) {
                gameStatus.setText("Open Android Settings and allow SiwaDroid to manage all files.");
            }
        }
    }

    private void selectGameFolder() {
        if (!hasAllFilesAccess()) {
            requestAllFilesAccess();
            return;
        }
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION
                | Intent.FLAG_GRANT_WRITE_URI_PERMISSION
                | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        startActivityForResult(intent, REQUEST_GAME_FOLDER);
    }

    @Override
    public void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQUEST_ALL_FILES) {
            refreshState();
            return;
        }
        if (requestCode == REQUEST_CONTROLS) {
            refreshState();
            return;
        }
        if (requestCode == REQUEST_GAME_FOLDER && resultCode == RESULT_OK && data != null
                && data.getData() != null) {
            Uri treeUri = data.getData();
            try {
                getContentResolver().takePersistableUriPermission(treeUri,
                        data.getFlags() & (Intent.FLAG_GRANT_READ_URI_PERMISSION
                                | Intent.FLAG_GRANT_WRITE_URI_PERMISSION));
                if (!"com.android.externalstorage.documents".equals(treeUri.getAuthority())) {
                    gameStatus.setText("Choose a folder from device internal storage, not a cloud provider.");
                    return;
                }
                String documentId = DocumentsContract.getTreeDocumentId(treeUri);
                int separator = documentId.indexOf(':');
                if (separator < 0 || !"primary".equalsIgnoreCase(documentId.substring(0, separator))) {
                    gameStatus.setText("Choose a folder on internal shared storage.");
                    return;
                }
                String relativePath = documentId.substring(separator + 1);
                File selected = new File(Environment.getExternalStorageDirectory(), relativePath);
                File gameRoot = findGameRoot(selected, 0);
                if (gameRoot == null) {
                    gameStatus.setText("ACOrigins.exe was not found in that folder. Select the actual game folder.");
                    return;
                }
                gameDirectory = gameRoot.getAbsolutePath();
                getSharedPreferences(PREFS, MODE_PRIVATE).edit()
                        .putString("game_directory", gameDirectory).apply();
                refreshState();
            } catch (Exception error) {
                gameStatus.setText("Could not resolve the selected folder: " + error.getClass().getSimpleName());
            }
        }
    }

    private File findGameRoot(File directory, int depth) {
        if (directory == null || !directory.isDirectory()) return null;
        if (new File(directory, "ACOrigins.exe").isFile()) return directory;
        if (depth >= 2) return null;
        File[] children = directory.listFiles();
        if (children == null) return null;
        int inspected = 0;
        for (File child : children) {
            if (!child.isDirectory() || ++inspected > 256) continue;
            File found = findGameRoot(child, depth + 1);
            if (found != null) return found;
        }
        return null;
    }

    private boolean hasValidGameArchives(String directoryPath) {
        if (directoryPath == null || directoryPath.isEmpty()) return false;
        File[] gameArchives = new File(directoryPath).listFiles((directory, name) ->
                name.regionMatches(true, 0, "DataPC", 0, 6)
                        && name.toLowerCase(java.util.Locale.ROOT).endsWith(".forge"));
        if (gameArchives == null) return false;
        for (File archive : gameArchives) {
            if (archive.isFile() && archive.length() > 0) return true;
        }
        return false;
    }

    private void launchOrigins() {
        if (launching) return;
        if (!hasAllFilesAccess()) {
            requestAllFilesAccess();
            return;
        }
        File executable = gameDirectory != null ? new File(gameDirectory, "ACOrigins.exe") : null;
        if (executable == null || !executable.isFile()) {
            gameStatus.setText("Select a valid game folder before launching.");
            return;
        }
        if (!hasValidGameArchives(gameDirectory)) {
            gameStatus.setText("ACOrigins.exe found, but DataPC*.forge game archives are missing or empty.");
            return;
        }
        Container container = findOriginsContainer();
        if (container == null) {
            runtimeStatus.setText("The Origins runtime profile is not ready yet.");
            refreshState();
            return;
        }

        ensureRuntimeDefaults(container);
        container.setHUDMode((byte)FrameRating.Mode.FULL.ordinal());
        container.saveData();
        Intent launch = new Intent(this, XServerDisplayActivity.class);
        launch.putExtra("container_id", container.id);
        launch.putExtra("exec_path", executable.getAbsolutePath());
        launching = true;
        playButton.setEnabled(false);
        try {
            startActivity(launch);
        } catch (RuntimeException error) {
            launching = false;
            gameStatus.setText("Could not start the Origins session: " + error.getClass().getSimpleName());
            refreshState();
        }
    }

    private void showPerformanceSettings() {
        Container container = findOriginsContainer();
        if (container == null) {
            Toast.makeText(this, "Origins runtime is still preparing.", Toast.LENGTH_SHORT).show();
            return;
        }
        String[] options = {
                "Performance  •  854 × 480",
                "Balanced  •  960 × 540",
                "Higher detail  •  1280 × 720"
        };
        int selected = "854x480".equals(container.getScreenSize()) ? 0
                : "1280x720".equals(container.getScreenSize()) ? 2 : 1;
        new AlertDialog.Builder(this)
                .setTitle("Graphics profile")
                .setSingleChoiceItems(options, selected, (dialog, which) -> {
                    if (which == 0) {
                        container.setScreenSize("854x480");
                        container.setBox64Preset(Box64Preset.PERFORMANCE);
                    } else if (which == 1) {
                        container.setScreenSize("960x540");
                        container.setBox64Preset(Box64Preset.INTERMEDIATE);
                    } else {
                        container.setScreenSize("1280x720");
                        container.setBox64Preset(Box64Preset.CONSERVATIVE);
                    }
                    container.setHUDMode((byte)FrameRating.Mode.FULL.ordinal());
                    container.saveData();
                    refreshState();
                    dialog.dismiss();
                })
                .setNegativeButton("Close", null)
                .show();
    }

    private void editTouchControls() {
        Container container = findOriginsContainer();
        if (container == null) {
            Toast.makeText(this, "Origins runtime is still preparing.", Toast.LENGTH_SHORT).show();
            return;
        }
        String rawId = container.getExtra("controlsProfile");
        int profileId = 0;
        if (rawId != null && !rawId.isEmpty()) {
            try { profileId = Integer.parseInt(rawId); } catch (NumberFormatException ignored) { }
        }
        if (profileId <= 0) profileId = ensureOriginsControlsProfile();
        Intent editor = new Intent(this, MainActivity.class);
        editor.putExtra("edit_input_controls", true);
        editor.putExtra("selected_profile_id", profileId);
        startActivityForResult(editor, REQUEST_CONTROLS);
    }

    private LinearLayout card() {
        LinearLayout view = new LinearLayout(this);
        view.setOrientation(LinearLayout.VERTICAL);
        view.setPadding(dp(14), dp(12), dp(14), dp(12));
        GradientDrawable background = new GradientDrawable();
        background.setColor(Color.rgb(19, 21, 26));
        background.setCornerRadius(dp(9));
        background.setStroke(dp(1), Color.rgb(43, 46, 54));
        view.setBackground(background);
        return view;
    }

    private TextView smallLabel(String value) {
        TextView label = new TextView(this);
        label.setText(value);
        label.setTextColor(Color.rgb(221, 68, 75));
        label.setTextSize(10);
        label.setLetterSpacing(0.11f);
        label.setTypeface(Typeface.create("sans-serif-medium", Typeface.BOLD));
        return label;
    }

    private TextView bodyText(String value) {
        TextView text = new TextView(this);
        text.setText(value);
        text.setTextColor(Color.rgb(205, 208, 214));
        text.setTextSize(12);
        text.setLineSpacing(dp(2), 1.0f);
        return text;
    }

    private Button actionButton(String value, boolean primary) {
        Button button = new Button(this);
        button.setText(value);
        button.setTextSize(primary ? 14 : 11);
        button.setTextColor(Color.WHITE);
        button.setAllCaps(false);
        button.setTypeface(Typeface.create("sans-serif-medium", Typeface.BOLD));
        GradientDrawable background = new GradientDrawable();
        background.setColor(primary ? Color.rgb(174, 43, 50) : Color.rgb(33, 36, 43));
        background.setCornerRadius(dp(8));
        background.setStroke(dp(1), primary ? Color.rgb(220, 72, 78) : Color.rgb(62, 66, 76));
        button.setBackground(background);
        button.setPadding(dp(12), dp(8), dp(12), dp(8));
        return button;
    }

    private LinearLayout.LayoutParams fullWidth() {
        return new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
    }

    private int dp(float value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }
}

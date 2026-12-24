package com.siwadroid.nativeapp;

import android.content.ContentValues;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.Environment;
import android.os.ParcelFileDescriptor;
import android.provider.MediaStore;
import android.provider.OpenableColumns;
import android.util.Log;

import com.google.androidgamesdk.GameActivity;

import java.io.BufferedWriter;
import java.io.File;
import java.io.FileOutputStream;
import java.io.OutputStream;
import java.io.OutputStreamWriter;
import java.io.PrintWriter;
import java.io.StringWriter;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * Native game Activity. GameActivity owns the Android surface, lifecycle,
 * and input bridge; the engine loop runs in android_main.
 *
 * A session log is created in Download/SiwaDroid/logs using MediaStore,
 * so Android 10+ scoped storage does not require broad storage permission.
 */
public final class MainActivity extends GameActivity {
    private static final String TAG = "SiwaDroidNative";
    private static final int REQUEST_OPEN_FORGE = 0x5344;
    private final ExecutorService assetImportExecutor = Executors.newSingleThreadExecutor();
    private BufferedWriter logWriter;
    private File fallbackLogFile;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        openSessionLog();
        installCrashHandler();
        writeLog("INFO", "Activity created");
        writeLog("INFO", "Device: " + android.os.Build.MANUFACTURER + " "
                + android.os.Build.MODEL + "; Android API " + android.os.Build.VERSION.SDK_INT);
        writeLog("INFO", "ABI: " + android.os.Build.SUPPORTED_ABIS[0]);
        writeLog("INFO", "Log destination: Download/SiwaDroid/logs");
        writeLog("INFO", "Native gameplay input path is active; Forge inspection is no longer forced at launch");
    }

    private void showForgeImportPrompt() {
        if (isFinishing() || isDestroyed()) return;
        new android.app.AlertDialog.Builder(this)
                .setTitle("Select Origins game data")
                .setMessage("Select DataPC_ACE_Egypt.forge from your legally obtained Assassin's Creed Origins installation. This development build checks the local Forge v28 index only; it does not yet launch gameplay.")
                .setPositiveButton("Choose Forge file", (dialog, which) -> openForgeDocument())
                .setNegativeButton("Later", (dialog, which) -> writeLog("INFO", "Forge import deferred"))
                .show();
    }

    @SuppressWarnings("deprecation")
    private void openForgeDocument() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        try {
            startActivityForResult(intent, REQUEST_OPEN_FORGE);
        } catch (Exception error) {
            writeLog("ERROR", "Could not open Android file picker: " + error);
            showImportResult("Could not open file picker: " + error.getMessage());
        }
    }

    @Override
    @SuppressWarnings("deprecation")
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != REQUEST_OPEN_FORGE || resultCode != RESULT_OK ||
                data == null || data.getData() == null) return;
        inspectSelectedForge(data.getData());
    }

    private void inspectSelectedForge(Uri uri) {
        ParcelFileDescriptor descriptor = null;
        try {
            descriptor = getContentResolver().openFileDescriptor(uri, "r");
            if (descriptor == null) {
                throw new IllegalStateException("Android did not provide a readable file descriptor");
            }
            long fileSize = descriptor.getStatSize();
            if (fileSize <= 0) {
                fileSize = queryDocumentSize(uri);
            }
            if (fileSize <= 0) {
                throw new IllegalStateException("The selected provider did not report a seekable file size");
            }

            final ParcelFileDescriptor selectedDescriptor = descriptor;
            final int fd = selectedDescriptor.getFd();
            final long selectedSize = fileSize;
            final String displayName = queryDisplayName(uri);
            writeLog("INFO", "Selected local Forge document: " + displayName +
                    " (" + selectedSize + " bytes)");
            showImportResult("Reading the Forge v28 index from " + displayName + "...");

            assetImportExecutor.execute(() -> {
                String report;
                try {
                    report = nativeInspectForge(fd, selectedSize);
                } catch (Throwable error) {
                    report = "ERROR: native Forge inspection failed: " + error;
                    writeLog("ERROR", report);
                } finally {
                    try {
                        selectedDescriptor.close();
                    } catch (Exception closeError) {
                        writeLog("WARN", "Closing selected Forge descriptor failed: " + closeError);
                    }
                }
                final String result = report;
                writeLog(result.startsWith("ERROR:") ? "ERROR" : "INFO", result);
                runOnUiThread(() -> showImportResult(result));
            });
            descriptor = null; // The worker owns the descriptor from this point.
        } catch (Exception error) {
            writeLog("ERROR", "Forge file selection failed: " + error);
            showImportResult("Could not inspect the selected file: " + error.getMessage());
        } finally {
            if (descriptor != null) {
                try {
                    descriptor.close();
                } catch (Exception closeError) {
                    writeLog("WARN", "Closing selected Forge descriptor failed: " + closeError);
                }
            }
        }
    }

    private long queryDocumentSize(Uri uri) {
        try (Cursor cursor = getContentResolver().query(
                uri, new String[]{OpenableColumns.SIZE}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                int column = cursor.getColumnIndex(OpenableColumns.SIZE);
                if (column >= 0 && !cursor.isNull(column)) return cursor.getLong(column);
            }
        } catch (Exception error) {
            writeLog("WARN", "Could not query selected Forge file size: " + error);
        }
        return -1L;
    }

    private String queryDisplayName(Uri uri) {
        try (Cursor cursor = getContentResolver().query(
                uri, new String[]{OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                int column = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                if (column >= 0) return cursor.getString(column);
            }
        } catch (Exception error) {
            writeLog("WARN", "Could not query selected Forge file name: " + error);
        }
        return uri.getLastPathSegment() == null ? "selected Forge file" : uri.getLastPathSegment();
    }

    private void showImportResult(String message) {
        if (isFinishing() || isDestroyed()) return;
        new android.app.AlertDialog.Builder(this)
                .setTitle(message.startsWith("ERROR:") ? "Forge import failed" : "SiwaDroid asset inspection")
                .setMessage(message)
                .setPositiveButton("OK", null)
                .setNeutralButton("Choose another file", (dialog, which) -> openForgeDocument())
                .show();
    }

    private native String nativeInspectForge(int fileDescriptor, long fileSize);

    private void openSessionLog() {
        String stamp = new SimpleDateFormat("yyyyMMdd-HHmmss-SSS", Locale.US)
                .format(new Date());
        String fileName = "siwadroid-session-" + stamp + ".log";
        try {
            ContentValues values = new ContentValues();
            values.put(MediaStore.MediaColumns.DISPLAY_NAME, fileName);
            values.put(MediaStore.MediaColumns.MIME_TYPE, "text/plain");
            values.put(MediaStore.MediaColumns.RELATIVE_PATH,
                    Environment.DIRECTORY_DOWNLOADS + "/SiwaDroid/logs");
            values.put(MediaStore.MediaColumns.IS_PENDING, 1);

            android.net.Uri uri = getContentResolver().insert(
                    MediaStore.Downloads.EXTERNAL_CONTENT_URI, values);
            if (uri == null) {
                throw new IllegalStateException("MediaStore returned a null log URI");
            }
            OutputStream stream = getContentResolver().openOutputStream(uri, "wa");
            if (stream == null) {
                throw new IllegalStateException("Could not open the Downloads log stream");
            }
            logWriter = new BufferedWriter(new OutputStreamWriter(
                    stream, StandardCharsets.UTF_8));

            ContentValues ready = new ContentValues();
            ready.put(MediaStore.MediaColumns.IS_PENDING, 0);
            getContentResolver().update(uri, ready, null, null);
            writeLog("INFO", "Session log created: " + fileName);
        } catch (Exception error) {
            Log.e(TAG, "Could not create Downloads session log", error);
            try {
                fallbackLogFile = new File(getFilesDir(), fileName);
                logWriter = new BufferedWriter(new OutputStreamWriter(
                        new FileOutputStream(fallbackLogFile, true), StandardCharsets.UTF_8));
                writeLog("WARN", "Downloads log creation failed: " + error);
                writeLog("INFO", "Fallback internal log: " + fallbackLogFile.getAbsolutePath());
            } catch (Exception fallbackError) {
                Log.e(TAG, "Could not create fallback session log", fallbackError);
            }
        }
    }

    private synchronized void writeLog(String level, String message) {
        String line = new SimpleDateFormat("yyyy-MM-dd HH:mm:ss.SSS", Locale.US)
                .format(new Date()) + " [" + level + "] " + message;
        Log.i(TAG, line);
        if (logWriter == null) return;
        try {
            logWriter.write(line);
            logWriter.newLine();
            logWriter.flush();
        } catch (Exception error) {
            Log.e(TAG, "Writing session log failed", error);
        }
    }

    /** Called from the attached native engine thread through JNI. */
    public void appendNativeLog(String message) {
        writeLog("NATIVE", message == null ? "(null native log message)" : message);
    }

    private void installCrashHandler() {
        final Thread.UncaughtExceptionHandler previous =
                Thread.getDefaultUncaughtExceptionHandler();
        Thread.setDefaultUncaughtExceptionHandler((thread, error) -> {
            writeLog("FATAL", "Uncaught exception on " + thread.getName());
            StringWriter trace = new StringWriter();
            error.printStackTrace(new PrintWriter(trace));
            writeLog("FATAL", trace.toString());
            if (previous != null) {
                previous.uncaughtException(thread, error);
            } else {
                android.os.Process.killProcess(android.os.Process.myPid());
                System.exit(10);
            }
        });
    }

    @Override
    protected void onStart() {
        super.onStart();
        writeLog("LIFECYCLE", "onStart");
    }

    @Override
    protected void onResume() {
        super.onResume();
        writeLog("LIFECYCLE", "onResume");
    }

    @Override
    protected void onPause() {
        writeLog("LIFECYCLE", "onPause");
        super.onPause();
    }

    @Override
    protected void onStop() {
        writeLog("LIFECYCLE", "onStop");
        super.onStop();
    }

    @Override
    protected void onDestroy() {
        writeLog("LIFECYCLE", "onDestroy");
        assetImportExecutor.shutdown();
        super.onDestroy();
        synchronized (this) {
            if (logWriter != null) {
                try {
                    logWriter.flush();
                    logWriter.close();
                } catch (Exception error) {
                    Log.e(TAG, "Closing session log failed", error);
                }
                logWriter = null;
            }
        }
    }
}

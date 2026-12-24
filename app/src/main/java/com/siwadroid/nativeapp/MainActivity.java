package com.siwadroid.nativeapp;

import android.content.ContentValues;
import android.os.Bundle;
import android.os.Environment;
import android.provider.MediaStore;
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

/**
 * Native game Activity. GameActivity owns the Android surface, lifecycle,
 * and input bridge; the engine loop runs in android_main.
 *
 * A session log is created in Download/SiwaDroid/logs using MediaStore,
 * so Android 10+ scoped storage does not require broad storage permission.
 */
public final class MainActivity extends GameActivity {
    private static final String TAG = "SiwaDroidNative";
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
    }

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

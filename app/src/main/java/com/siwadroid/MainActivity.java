package com.siwadroid;

import android.app.Activity;
import android.app.ActivityManager;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Bundle;
import android.graphics.Typeface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicBoolean;

public final class MainActivity extends Activity {
    static {
        try { System.loadLibrary("siwadroid_vulkan"); }
        catch (UnsatisfiedLinkError ignored) { }
    }

    private static native String nativeVulkanReport();
    private static native String nativeRenderFrame(android.view.Surface surface);
    private final ExecutorService renderExecutor = Executors.newSingleThreadExecutor();
    private final AtomicInteger surfaceGeneration = new AtomicInteger(0);
    private final AtomicBoolean renderInFlight = new AtomicBoolean(false);
    private volatile boolean activityDestroyed = false;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        int pad = (int) (22 * getResources().getDisplayMetrics().density);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(pad, pad, pad, pad);
        root.setBackgroundColor(0xFF101114);

        TextView title = new TextView(this);
        title.setText("SIWADROID");
        title.setTextColor(0xFFFFFFFF);
        title.setTextSize(27);
        title.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        root.addView(title);

        TextView rendererStatus = new TextView(this);
        rendererStatus.setText("VULKAN RENDER TEST\nWaiting for Android surface...");
        rendererStatus.setTextColor(0xFFD2D5DC);
        rendererStatus.setTextSize(14);
        rendererStatus.setPadding(0, pad / 2, 0, pad / 2);
        SurfaceView renderSurface = new SurfaceView(this);
        LinearLayout.LayoutParams surfaceParams = new LinearLayout.LayoutParams(-1,
            (int) (220 * getResources().getDisplayMetrics().density));
        surfaceParams.topMargin = pad;
        root.addView(renderSurface, surfaceParams);
        root.addView(rendererStatus);
        renderSurface.getHolder().addCallback(new SurfaceHolder.Callback() {
            @Override public void surfaceCreated(SurfaceHolder holder) {
                surfaceGeneration.incrementAndGet();
                rendererStatus.setText("VULKAN RENDER TEST\nSurface created. Preparing GPU...");
            }
            @Override public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
                if (activityDestroyed || renderExecutor.isShutdown()) return;
                final int generation = surfaceGeneration.get();
                final android.view.Surface surface = holder.getSurface();
                if (surface == null || !surface.isValid()) {
                    rendererStatus.setText("Renderer: Android surface is unavailable.");
                    return;
                }
                if (!renderInFlight.compareAndSet(false, true)) return;
                rendererStatus.setText("VULKAN RENDER TEST\nRunning native GPU test off the UI thread...");
                try {
                    renderExecutor.execute(() -> {
                        final String result;
                        try {
                            result = nativeRenderFrame(surface);
                        } catch (UnsatisfiedLinkError e) {
                            publishRendererResult(rendererStatus, "Renderer native library unavailable.", generation);
                            return;
                        } catch (RuntimeException e) {
                            publishRendererResult(rendererStatus, "Renderer error: " + e.getClass().getSimpleName() + ": " + e.getMessage(), generation);
                            return;
                        } finally {
                            renderInFlight.set(false);
                        }
                        publishRendererResult(rendererStatus, result, generation);
                    });
                } catch (java.util.concurrent.RejectedExecutionException ignored) {
                    renderInFlight.set(false);
                }
            }
            @Override public void surfaceDestroyed(SurfaceHolder holder) {
                surfaceGeneration.incrementAndGet();
                rendererStatus.setText("VULKAN RENDER TEST\nSurface destroyed.");
            }
        });

        addSection(root, "DEVICE", "Model: " + Build.MANUFACTURER + " " + Build.MODEL
            + "\nAndroid: " + Build.VERSION.RELEASE + " (API " + Build.VERSION.SDK_INT + ")"
            + "\nSupported ABIs: " + join(Build.SUPPORTED_ABIS));
        addSection(root, "HOST RUNTIME PROFILE", RuntimeProfile.collect(this));
        addSection(root, "RUNTIME READINESS & RESOURCE POLICY", RuntimePlan.inspect(this).toReport());

        PackageManager pm = getPackageManager();
        boolean vkLevel = pm.hasSystemFeature(PackageManager.FEATURE_VULKAN_HARDWARE_LEVEL);
        boolean vkVersion = pm.hasSystemFeature(PackageManager.FEATURE_VULKAN_HARDWARE_VERSION);
        addSection(root, "VULKAN FEATURE FLAGS", "Hardware level feature: " + (vkLevel ? "present" : "not reported")
            + "\nHardware version feature: " + (vkVersion ? "present" : "not reported"));

        String report;
        try { report = nativeVulkanReport(); }
        catch (UnsatisfiedLinkError e) { report = "Native Vulkan probe is unavailable in this build."; }
        catch (RuntimeException e) { report = "Probe error: " + e.getClass().getSimpleName() + ": " + e.getMessage(); }
        addSection(root, "VULKAN CAPABILITIES / PHYSICAL DEVICE", report);
        addSection(root, "COMPATIBILITY STATUS", "Android host diagnostics: integrated\n"
            + "Vulkan surface presentation: validated on tested device\n"
            + "CPU translation runtime: not integrated\n"
            + "Windows API compatibility: not integrated\n"
            + "Direct3D translation: not integrated\n"
            + "Game execution: not available yet");

        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(root);
        setContentView(scroll);
    }

    private void publishRendererResult(TextView status, String result, int generation) {
        runOnUiThread(() -> {
            if (!activityDestroyed && generation == surfaceGeneration.get()
                    && !isFinishing() && !isDestroyed()) {
                status.setText(result);
            }
        });
    }

    @Override protected void onDestroy() {
        activityDestroyed = true;
        surfaceGeneration.incrementAndGet();
        renderExecutor.shutdownNow();
        super.onDestroy();
    }

    private void addSection(LinearLayout root, String heading, String body) {
        int top = (int) (20 * getResources().getDisplayMetrics().density);
        TextView h = new TextView(this);
        h.setText(heading);
        h.setTextColor(0xFF79B8FF);
        h.setTextSize(12);
        h.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        h.setLetterSpacing(0.08f);
        LinearLayout.LayoutParams hp = new LinearLayout.LayoutParams(-1, -2);
        hp.topMargin = top;
        root.addView(h, hp);

        TextView value = new TextView(this);
        value.setText(body);
        value.setTextColor(0xFFD2D5DC);
        value.setTextSize(14);
        value.setLineSpacing(5, 1.0f);
        LinearLayout.LayoutParams vp = new LinearLayout.LayoutParams(-1, -2);
        vp.topMargin = (int) (7 * getResources().getDisplayMetrics().density);
        root.addView(value, vp);
    }

    private static String join(String[] values) {
        if (values == null || values.length == 0) return "Unavailable";
        StringBuilder out = new StringBuilder();
        for (String value : values) {
            if (out.length() > 0) out.append(", ");
            out.append(value);
        }
        return out.toString();
    }
}

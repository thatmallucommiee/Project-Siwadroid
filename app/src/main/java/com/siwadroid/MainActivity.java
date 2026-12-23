package com.siwadroid;

import android.app.Activity;
import android.os.Build;
import android.os.Bundle;
import android.graphics.Typeface;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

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

    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private final AtomicInteger surfaceGeneration = new AtomicInteger(0);
    private final AtomicBoolean renderInFlight = new AtomicBoolean(false);
    private final AtomicBoolean probeInFlight = new AtomicBoolean(false);
    private volatile boolean activityDestroyed;
    private SurfaceView renderSurface;
    private TextView rendererStatus;
    private TextView diagnosticsStatus;
    private Button renderButton;
    private Button refreshButton;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        final int pad = dp(20);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(pad, pad, pad, pad);
        root.setBackgroundColor(0xFF101114);

        TextView title = new TextView(this);
        title.setText("SIWADROID");
        title.setTextColor(0xFFF5F6F8);
        title.setTextSize(27);
        title.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        root.addView(title);

        TextView subtitle = new TextView(this);
        subtitle.setText("ANDROID COMPATIBILITY LAB  /  BETA 01");
        subtitle.setTextColor(0xFF79B8FF);
        subtitle.setTextSize(11);
        subtitle.setLetterSpacing(0.09f);
        LinearLayout.LayoutParams subtitleParams = new LinearLayout.LayoutParams(-1, -2);
        subtitleParams.topMargin = dp(4);
        root.addView(subtitle, subtitleParams);

        addSection(root, "DEVICE PROFILE", "Model: " + Build.MANUFACTURER + " " + Build.MODEL
                + "\\nAndroid " + Build.VERSION.RELEASE + " (API " + Build.VERSION.SDK_INT
                + ")\\nABIs: " + join(Build.SUPPORTED_ABIS));

        TextView renderHeading = heading("VULKAN 3D RENDER TEST");
        LinearLayout.LayoutParams headingParams = new LinearLayout.LayoutParams(-1, -2);
        headingParams.topMargin = dp(22);
        root.addView(renderHeading, headingParams);

        renderSurface = new SurfaceView(this);
        renderSurface.setBackgroundColor(0xFF070D1A);
        LinearLayout.LayoutParams surfaceParams = new LinearLayout.LayoutParams(-1, dp(220));
        surfaceParams.topMargin = dp(10);
        root.addView(renderSurface, surfaceParams);

        rendererStatus = body("Waiting for the Android surface...");
        LinearLayout.LayoutParams statusParams = new LinearLayout.LayoutParams(-1, -2);
        statusParams.topMargin = dp(9);
        root.addView(rendererStatus, statusParams);

        renderButton = actionButton("RUN 3D GPU TEST");
        refreshButton = actionButton("REFRESH DEVICE DIAGNOSTICS");
        LinearLayout.LayoutParams buttonParams = new LinearLayout.LayoutParams(-1, dp(48));
        buttonParams.topMargin = dp(12);
        root.addView(renderButton, buttonParams);
        LinearLayout.LayoutParams refreshParams = new LinearLayout.LayoutParams(-1, dp(48));
        refreshParams.topMargin = dp(8);
        root.addView(refreshButton, refreshParams);

        addSection(root, "HOST RUNTIME PROFILE", RuntimeProfile.collect(this));
        addSection(root, "RUNTIME READINESS & RESOURCE POLICY", RuntimePlan.inspect(this).toReport());

        diagnosticsStatus = body("Collecting Vulkan device capabilities...");
        addSection(root, "VULKAN CAPABILITIES / PHYSICAL DEVICE", "");
        root.addView(diagnosticsStatus);

        addSection(root, "BETA SCOPE", "Working: Android host profiling, native Vulkan capability scan, and a real Vulkan 3D draw test.\\n"
                + "Not integrated: x86-64 CPU translation, Windows API compatibility, Direct3D translation, and Windows game execution.\\n"
                + "This beta validates the Android graphics host; it does not yet launch Windows applications.");

        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(root);
        setContentView(scroll);

        renderSurface.getHolder().addCallback(new SurfaceHolder.Callback() {
            @Override public void surfaceCreated(SurfaceHolder holder) {
                surfaceGeneration.incrementAndGet();
                rendererStatus.setText("Surface ready. Run the GPU test when ready.");
                renderButton.setEnabled(true);
            }

            @Override public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
                if (width > 0 && height > 0) scheduleRender(holder.getSurface());
            }

            @Override public void surfaceDestroyed(SurfaceHolder holder) {
                surfaceGeneration.incrementAndGet();
                rendererStatus.setText("Surface paused. Re-run the test after returning.");
                renderButton.setEnabled(false);
            }
        });

        renderButton.setOnClickListener(v -> {
            Surface surface = renderSurface.getHolder().getSurface();
            if (surface != null && surface.isValid()) scheduleRender(surface);
        });
        refreshButton.setOnClickListener(v -> scheduleDiagnostics());
        renderButton.setEnabled(false);
        scheduleDiagnostics();
    }

    private void scheduleRender(Surface surface) {
        if (activityDestroyed || surface == null || !surface.isValid()
                || !renderInFlight.compareAndSet(false, true)) return;
        final int generation = surfaceGeneration.get();
        renderButton.setEnabled(false);
        rendererStatus.setText("Running native Vulkan pipeline...");
        try {
            worker.execute(() -> {
                String result;
                try {
                    result = nativeRenderFrame(surface);
                } catch (UnsatisfiedLinkError e) {
                    result = "Renderer unavailable: native library not loaded.";
                } catch (RuntimeException e) {
                    result = "Renderer error: " + e.getClass().getSimpleName();
                } finally {
                    renderInFlight.set(false);
                }
                final String finalResult = result;
                runOnUiThread(() -> {
                    if (!activityDestroyed && generation == surfaceGeneration.get()
                            && !isFinishing() && !isDestroyed()) {
                        rendererStatus.setText(finalResult);
                        renderButton.setEnabled(renderSurface.getHolder().getSurface().isValid());
                    }
                });
            });
        } catch (java.util.concurrent.RejectedExecutionException ignored) {
            renderInFlight.set(false);
            renderButton.setEnabled(true);
        }
    }

    private void scheduleDiagnostics() {
        if (activityDestroyed || !probeInFlight.compareAndSet(false, true)) return;
        refreshButton.setEnabled(false);
        diagnosticsStatus.setText("Scanning Vulkan device, extensions, features and memory limits...");
        try {
            worker.execute(() -> {
                String report;
                try {
                    report = nativeVulkanReport();
                } catch (UnsatisfiedLinkError e) {
                    report = "Native Vulkan probe is unavailable in this build.";
                } catch (RuntimeException e) {
                    report = "Probe error: " + e.getClass().getSimpleName();
                } finally {
                    probeInFlight.set(false);
                }
                final String finalReport = report;
                runOnUiThread(() -> {
                    if (!activityDestroyed && !isFinishing() && !isDestroyed()) {
                        diagnosticsStatus.setText(finalReport);
                        refreshButton.setEnabled(true);
                    }
                });
            });
        } catch (java.util.concurrent.RejectedExecutionException ignored) {
            probeInFlight.set(false);
            refreshButton.setEnabled(true);
        }
    }

    @Override protected void onDestroy() {
        activityDestroyed = true;
        surfaceGeneration.incrementAndGet();
        worker.shutdownNow();
        super.onDestroy();
    }

    private void addSection(LinearLayout root, String name, String value) {
        TextView h = heading(name);
        LinearLayout.LayoutParams hp = new LinearLayout.LayoutParams(-1, -2);
        hp.topMargin = dp(22);
        root.addView(h, hp);
        if (value != null && !value.isEmpty()) {
            TextView v = body(value);
            LinearLayout.LayoutParams vp = new LinearLayout.LayoutParams(-1, -2);
            vp.topMargin = dp(8);
            root.addView(v, vp);
        }
    }

    private TextView heading(String text) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setTextColor(0xFF79B8FF);
        view.setTextSize(12);
        view.setLetterSpacing(0.07f);
        view.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        return view;
    }

    private TextView body(String text) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setTextColor(0xFFD2D5DC);
        view.setTextSize(14);
        view.setLineSpacing(dp(4), 1.0f);
        return view;
    }

    private Button actionButton(String text) {
        Button button = new Button(this);
        button.setText(text);
        button.setTextSize(12);
        button.setAllCaps(false);
        return button;
    }

    private int dp(int value) {
        return (int) (value * getResources().getDisplayMetrics().density + 0.5f);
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

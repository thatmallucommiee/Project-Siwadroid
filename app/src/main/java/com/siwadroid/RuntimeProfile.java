package com.siwadroid;

import android.app.ActivityManager;
import android.content.Context;
import android.os.Build;
import java.io.File;
import java.util.Locale;

/** Lightweight host profile. This is descriptive detection, not a compatibility guarantee. */
public final class RuntimeProfile {
    private RuntimeProfile() {}

    public static String collect(Context context) {
        String[] abis = Build.SUPPORTED_ABIS;
        boolean arm64 = contains(abis, "arm64-v8a");
        boolean x64 = contains(abis, "x86_64");
        boolean arm32 = contains(abis, "armeabi-v7a");
        int cores = Math.max(1, Runtime.getRuntime().availableProcessors());
        ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
        ActivityManager manager = (ActivityManager) context.getSystemService(Context.ACTIVITY_SERVICE);
        if (manager != null) manager.getMemoryInfo(memory);
        long total = memory.totalMem;
        long available = memory.availMem;
        long lowThreshold = memory.threshold;
        String abiClass = arm64 ? "ARM64 host" : (x64 ? "x86-64 host" : (arm32 ? "ARM32 host" : "Unknown ABI"));
        String memoryClass = manager == null ? "unknown" : manager.getMemoryClass() + " MB";
        return String.format(Locale.US,
            "Host architecture: %s\nCPU cores available: %d\nSystem RAM: %.2f GiB\nAvailable RAM: %.2f GiB\nLow-memory threshold: %.0f MiB\nApp memory class: %s\n64-bit process: %s\nAndroid ABI list: %s",
            abiClass, cores, total / 1073741824.0, available / 1073741824.0,
            lowThreshold / 1048576.0, memoryClass, Build.SUPPORTED_64_BIT_ABIS.length > 0 ? "yes" : "no",
            abis == null ? "unavailable" : join(abis));
    }

    private static boolean contains(String[] values, String expected) {
        if (values == null) return false;
        for (String value : values) if (expected.equals(value)) return true;
        return false;
    }

    private static String join(String[] values) {
        StringBuilder out = new StringBuilder();
        for (String value : values) {
            if (out.length() > 0) out.append(", ");
            out.append(value);
        }
        return out.toString();
    }
}

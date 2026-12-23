package com.siwadroid;

import android.app.ActivityManager;
import android.content.Context;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.PowerManager;

import java.util.Arrays;
import java.util.Locale;

/** Host capability and conservative resource policy. This class does not claim a runtime is installed. */
final class RuntimePlan {
    enum HostAbi { ARM64, ARM32, X86_64, UNSUPPORTED }

    private final String primaryAbi;
    private final HostAbi hostAbi;
    private final long totalRamBytes;
    private final long availableRamBytes;
    private final int workingSetBudgetMb;
    private final String thermalState;
    private final boolean vulkanFeatureReported;

    private RuntimePlan(String primaryAbi, HostAbi hostAbi, long totalRamBytes,
                        long availableRamBytes, int workingSetBudgetMb,
                        String thermalState, boolean vulkanFeatureReported) {
        this.primaryAbi = primaryAbi;
        this.hostAbi = hostAbi;
        this.totalRamBytes = totalRamBytes;
        this.availableRamBytes = availableRamBytes;
        this.workingSetBudgetMb = workingSetBudgetMb;
        this.thermalState = thermalState;
        this.vulkanFeatureReported = vulkanFeatureReported;
    }

    static RuntimePlan inspect(Context context) {
        String[] abis = Build.SUPPORTED_ABIS == null ? new String[0] : Build.SUPPORTED_ABIS;
        String primary = abis.length == 0 ? "Unavailable" : abis[0];
        ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
        ActivityManager manager = (ActivityManager) context.getSystemService(Context.ACTIVITY_SERVICE);
        if (manager != null) manager.getMemoryInfo(memory);
        long total = memory.totalMem;
        long available = memory.availMem;

        String thermal = "not exposed by Android";
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            PowerManager power = (PowerManager) context.getSystemService(Context.POWER_SERVICE);
            if (power != null) thermal = thermalLabel(power.getCurrentThermalStatus());
        }

        PackageManager pm = context.getPackageManager();
        boolean vulkan = pm.hasSystemFeature(PackageManager.FEATURE_VULKAN_HARDWARE_LEVEL)
                || pm.hasSystemFeature(PackageManager.FEATURE_VULKAN_HARDWARE_VERSION);

        return new RuntimePlan(primary, classifyAbi(abis), total, available,
                computeWorkingSetBudgetMb(total, available), thermal, vulkan);
    }

    static HostAbi classifyAbi(String[] abis) {
        if (abis == null) return HostAbi.UNSUPPORTED;
        for (String abi : abis) {
            if ("arm64-v8a".equals(abi)) return HostAbi.ARM64;
            if ("armeabi-v7a".equals(abi)) return HostAbi.ARM32;
            if ("x86_64".equals(abi)) return HostAbi.X86_64;
        }
        return HostAbi.UNSUPPORTED;
    }

    /**
     * Reserve a conservative working-set ceiling: at most half of currently available
     * RAM and at most 35% of total RAM. This is a planning limit, not an allocation.
     */
    static int computeWorkingSetBudgetMb(long totalBytes, long availableBytes) {
        if (totalBytes <= 0 || availableBytes <= 0) return 0;
        long budget = Math.min(availableBytes / 2L, (totalBytes * 35L) / 100L);
        return (int) Math.min(4096L, budget / (1024L * 1024L));
    }

    static String thermalLabel(int status) {
        switch (status) {
            case PowerManager.THERMAL_STATUS_NONE: return "none";
            case PowerManager.THERMAL_STATUS_LIGHT: return "light";
            case PowerManager.THERMAL_STATUS_MODERATE: return "moderate";
            case PowerManager.THERMAL_STATUS_SEVERE: return "severe";
            case PowerManager.THERMAL_STATUS_CRITICAL: return "critical";
            case PowerManager.THERMAL_STATUS_EMERGENCY: return "emergency";
            case PowerManager.THERMAL_STATUS_SHUTDOWN: return "shutdown";
            default: return "unknown (" + status + ")";
        }
    }

    String toReport() {
        return String.format(Locale.US,
                "Primary ABI: %s (%s)\nTotal RAM: %.2f GB\nAvailable RAM: %.2f GB\n"
                        + "Conservative runtime working-set ceiling: %d MB\nThermal state: %s\n"
                        + "Vulkan feature advertised by Android: %s\n\n"
                        + "x86-64 CPU translation: NOT INTEGRATED\n"
                        + "Windows API compatibility: NOT INTEGRATED\n"
                        + "Direct3D translation: NOT INTEGRATED",
                primaryAbi, hostAbi.name(), totalRamBytes / 1073741824.0,
                availableRamBytes / 1073741824.0, workingSetBudgetMb, thermalState,
                vulkanFeatureReported ? "yes" : "no");
    }
}

package com.siwadroid;

import android.content.Context;

import java.io.File;
import java.util.Locale;

/** Inspects the app-private runtime layout without assuming components are installed. */
public final class RuntimeStatus {
    public static final class Component {
        public final String name;
        public final boolean present;
        public final String detail;
        Component(String name, boolean present, String detail) {
            this.name = name;
            this.present = present;
            this.detail = detail;
        }
    }

    private RuntimeStatus() {}

    public static Component[] inspect(Context context) {
        File base = new File(context.getFilesDir(), "siwadroid/runtime");
        File rootfs = new File(base, "rootfs");
        File box64 = firstExisting(
                new File(rootfs, "usr/bin/box64"),
                new File(rootfs, "usr/local/bin/box64"));
        File wine = findWineExecutable(rootfs);
        File proot = firstExisting(
                new File(base, "bin/proot"),
                new File(rootfs, "usr/bin/proot"));
        File dxvk = firstExisting(
                new File(rootfs, "usr/lib/wine/x86_64-windows/d3d11.dll"),
                new File(rootfs, "usr/lib/wine/x86_64-windows/dxgi.dll"));
        File rootShell = firstExisting(
                new File(rootfs, "bin/sh"),
                new File(rootfs, "usr/bin/sh"));

        return new Component[] {
                new Component("App-private runtime directory", base.isDirectory(), base.getAbsolutePath()),
                new Component("Linux/glibc rootfs", rootfs.isDirectory() && rootShell != null,
                        rootfs.isDirectory() ? rootfs.getAbsolutePath() : "Not installed"),
                new Component("PRoot launcher", proot != null && proot.canExecute(),
                        proot == null ? "Not installed" : proot.getAbsolutePath()),
                new Component("Box64 x86-64 translator", box64 != null && box64.canExecute(),
                        box64 == null ? "Not installed" : box64.getAbsolutePath()),
                new Component("Wine Windows API layer", wine != null && wine.canExecute(),
                        wine == null ? "Not installed" : wine.getAbsolutePath()),
                new Component("DXVK D3D11 backend", dxvk != null && dxvk.isFile(),
                        dxvk == null ? "Not installed" : dxvk.getAbsolutePath())
        };
    }

    public static String report(Context context) {
        Component[] components = inspect(context);
        int present = 0;
        StringBuilder out = new StringBuilder();
        for (Component component : components) {
            if (component.present) present++;
            out.append(component.present ? "[PRESENT] " : "[MISSING] ")
                    .append(component.name).append("\n  ")
                    .append(component.detail).append("\n");
        }
        out.append(String.format(Locale.US, "\nRuntime components detected: %d/%d", present, components.length));
        out.append("\nA detected file is not proof that the component runs; each stage requires an execution test.");
        return out.toString();
    }

    private static File findWineExecutable(File rootfs) {
        File direct = firstExisting(
                new File(rootfs, "opt/wine/bin/wine64"),
                new File(rootfs, "opt/wine/bin/wine"),
                new File(rootfs, "usr/bin/wine64"),
                new File(rootfs, "usr/bin/wine"));
        if (direct != null) return direct;

        // Winlator keeps versioned Wine installations under opt/installed-wine.
        File installed = new File(rootfs, "opt/installed-wine");
        File[] versions = installed.listFiles();
        if (versions == null) return null;
        for (File version : versions) {
            if (!version.isDirectory()) continue;
            File candidate = firstExisting(
                    new File(version, "bin/wine64"),
                    new File(version, "bin/wine"));
            if (candidate != null && candidate.isFile()) return candidate;
        }
        return null;
    }

    private static File firstExisting(File... candidates) {
        for (File candidate : candidates) {
            if (candidate.exists()) return candidate;
        }
        return null;
    }
}

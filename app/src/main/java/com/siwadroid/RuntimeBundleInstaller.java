package com.siwadroid;

import android.content.Context;
import android.os.StatFs;
import android.os.Build;
import android.system.Os;
import android.system.ErrnoException;

import org.apache.commons.compress.archivers.tar.TarArchiveEntry;
import org.apache.commons.compress.archivers.tar.TarArchiveInputStream;
import org.apache.commons.compress.compressors.zstandard.ZstdCompressorInputStream;

import java.io.BufferedInputStream;
import java.io.BufferedOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.DirectoryStream;
import java.nio.file.LinkOption;
import java.nio.file.StandardCopyOption;
import java.nio.file.Paths;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * Installs a pinned Winlator-compatible base rootfs into SiwaDroid's private
 * runtime directory. Downloads are verified using the upstream Git blob SHA-1
 * before any archive is extracted. This installs a base userspace only; it does
 * not create a working Android graphics bridge or launch Windows applications.
 */
public final class RuntimeBundleInstaller {
    public interface ProgressListener {
        void onProgress(String stage, long completed, long total);
    }

    public static final class InstallResult {
        public final boolean success;
        public final String message;
        public final File rootfsDirectory;

        private InstallResult(boolean success, String message, File rootfsDirectory) {
            this.success = success;
            this.message = message;
            this.rootfsDirectory = rootfsDirectory;
        }
    }

    private static final String UPSTREAM_COMMIT = "94a5a4ee02a775705d421fa45f05110baf4bcf0d";
    private static final String UPSTREAM_BASE =
            "https://raw.githubusercontent.com/brunodev85/winlator-app/" + UPSTREAM_COMMIT
                    + "/app/src/main/assets/";

    private static final Asset ROOTFS = new Asset(
            "rootfs.tzst",
            UPSTREAM_BASE + "rootfs.tzst",
            65_254_618L,
            "3276da2f280707ccfded5dd76181e7bf7a53ec6e"
    );
    private static final Asset BOX64 = new Asset(
            "box64-0.4.4.tzst",
            UPSTREAM_BASE + "box64/box64-0.4.4.tzst",
            4_540_371L,
            "c505bc89a765f1e259491730f3064772bfb5e00f"
    );
    private static final Asset BOX64_CONFIG = new Asset(
            "default.box64rc",
            UPSTREAM_BASE + "box64/default.box64rc",
            3_417L,
            "bd2921537d127b868a2f4ba9c078ede02f7c3182"
    );

    private static final long MIN_FREE_BYTES = 1_500_000_000L;
    private static final long MAX_EXPANDED_BYTES = 3_000_000_000L;
    private static final int MAX_ARCHIVE_ENTRIES = 500_000;
    private static final int BUFFER_SIZE = 128 * 1024;

    private RuntimeBundleInstaller() {}

    public static InstallResult installBaseRuntime(Context context, ProgressListener listener) {
        File runtimeDir = new File(context.getFilesDir(), "siwadroid/runtime");
        File downloadsDir = new File(runtimeDir, "downloads");
        File rootfsDir = new File(runtimeDir, "rootfs");
        File stagingDir = new File(runtimeDir, "rootfs.staging");
        File backupDir = new File(runtimeDir, "rootfs.backup");

        try {
            if (!hasArm64Abi()) {
                throw new IOException("This pinned Box64 base runtime requires an ARM64 Android host (arm64-v8a).");
            }
            checkSpace(context.getFilesDir());
            if (!runtimeDir.isDirectory() && !runtimeDir.mkdirs()) {
                throw new IOException("Could not create the private runtime directory.");
            }
            if (!downloadsDir.isDirectory() && !downloadsDir.mkdirs()) {
                throw new IOException("Could not create the runtime download directory.");
            }

            File rootfsArchive = downloadVerified(ROOTFS, downloadsDir, listener, "Downloading Linux rootfs");
            File box64Archive = downloadVerified(BOX64, downloadsDir, listener, "Downloading Box64");
            File box64Config = downloadVerified(BOX64_CONFIG, downloadsDir, listener, "Downloading Box64 configuration");

            deleteRecursively(stagingDir);
            if (!stagingDir.mkdirs()) throw new IOException("Could not create a clean staging directory.");

            extractTarZstd(rootfsArchive, stagingDir, listener, "Extracting Linux rootfs");
            extractTarZstd(box64Archive, stagingDir, listener, "Installing Box64 0.4.4");
            preserveExistingRuntimeData(rootfsDir, stagingDir);

            File configTarget = new File(stagingDir, "etc/config.box64rc");
            File configParent = configTarget.getParentFile();
            if (configParent == null || (!configParent.isDirectory() && !configParent.mkdirs())) {
                throw new IOException("Could not create the Box64 configuration directory.");
            }
            copyFile(box64Config, configTarget);
            chmod(configTarget, 0644);

            validateStagedRootfs(stagingDir);
            File versionFile = new File(stagingDir, ".siwadroid-runtime-version");
            writeText(versionFile, "winlator-app@" + UPSTREAM_COMMIT
                    + "\nrootfs: rootfs.tzst\nbox64: 0.4.4\n");
            chmod(versionFile, 0644);

            // Keep the previous installation until the staged runtime has passed
            // validation. Rename operations are on the same app-private filesystem.
            deleteRecursively(backupDir);
            if (rootfsDir.exists() && !rootfsDir.renameTo(backupDir)) {
                throw new IOException("Could not preserve the previous runtime before activation.");
            }
            if (!stagingDir.renameTo(rootfsDir)) {
                boolean restored = !backupDir.exists() || backupDir.renameTo(rootfsDir);
                if (!restored) {
                    throw new IOException("Could not activate the staged runtime or restore the previous runtime. "
                            + "The previous runtime remains at " + backupDir.getAbsolutePath());
                }
                throw new IOException("Could not activate the staged runtime. The previous runtime was restored.");
            }
            deleteRecursively(backupDir);
            deleteRecursively(downloadsDir);

            return new InstallResult(true,
                    "Base Linux userspace and Box64 0.4.4 installed and validated. "
                            + "Wine presence, PRoot/process supervision, Android graphics bridging "
                            + "and guest input still require separate checks.",
                    rootfsDir);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            deleteRecursively(stagingDir);
            return new InstallResult(false, "Runtime installation was interrupted. The previous runtime was preserved.",
                    rootfsDir.exists() ? rootfsDir : null);
        } catch (Exception e) {
            deleteRecursively(stagingDir);
            String recovery;
            if (rootfsDir.isDirectory()) {
                recovery = " The active runtime directory is still present.";
            } else if (backupDir.isDirectory()) {
                recovery = " The previous runtime remains recoverable at " + backupDir.getAbsolutePath() + ".";
            } else {
                recovery = " No previous runtime directory is available.";
            }
            return new InstallResult(false,
                    "Base runtime installation failed: " + safeMessage(e) + recovery,
                    rootfsDir.isDirectory() ? rootfsDir : (backupDir.isDirectory() ? backupDir : null));
        }
    }

    /**
     * Preserve existing user data and a previously installed Wine runtime when
     * the immutable base rootfs is repaired or upgraded.
     */
    static void preserveExistingRuntimeData(File existingRootfs, File stagedRootfs) throws IOException {
        if (existingRootfs == null || !existingRootfs.isDirectory()) return;
        Path sourceRoot = existingRootfs.toPath().toAbsolutePath().normalize();
        Path destinationRoot = stagedRootfs.toPath().toAbsolutePath().normalize();
        copyPreservedPath(sourceRoot, sourceRoot.resolve("home"), destinationRoot);
        copyPreservedPath(sourceRoot, sourceRoot.resolve("opt/installed-wine"), destinationRoot);
    }

    static void copyPreservedPath(Path sourceRoot, Path sourcePath, Path destinationRoot) throws IOException {
        Path root = sourceRoot.toAbsolutePath().normalize();
        Path source = sourcePath.toAbsolutePath().normalize();
        Path destination = destinationRoot.toAbsolutePath().normalize();
        if (!source.startsWith(root) || source.equals(root)) {
            throw new IOException("Refusing to preserve a path outside the previous runtime root.");
        }
        if (!destination.isAbsolute()) throw new IOException("Invalid staged runtime root.");
        if (!Files.exists(source, LinkOption.NOFOLLOW_LINKS)) return;
        copyPreservedEntry(root, source, destination);
    }

    private static void copyPreservedEntry(Path sourceRoot, Path source, Path destinationRoot) throws IOException {
        Path relative = sourceRoot.relativize(source);
        Path target = destinationRoot.resolve(relative).normalize();
        if (!target.startsWith(destinationRoot)) {
            throw new IOException("Preserved runtime data escaped the staged root.");
        }
        Path parent = target.getParent();
        if (parent == null || !parent.startsWith(destinationRoot)) {
            throw new IOException("Preserved runtime data has an invalid parent.");
        }
        Files.createDirectories(parent);

        if (Files.isSymbolicLink(source)) {
            String linkName = Files.readSymbolicLink(source).toString();
            Path oldTarget = symlinkTarget(sourceRoot, source, linkName);
            Path stagedTarget = destinationRoot.resolve(sourceRoot.relativize(oldTarget)).normalize();
            if (!stagedTarget.startsWith(destinationRoot)) {
                throw new IOException("Preserved symbolic link escaped the staged root.");
            }
            deleteRecursively(target.toFile());
            Files.createSymbolicLink(target, target.getParent().relativize(stagedTarget));
            return;
        }

        if (Files.isDirectory(source, LinkOption.NOFOLLOW_LINKS)) {
            if (Files.exists(target, LinkOption.NOFOLLOW_LINKS)
                    && !Files.isDirectory(target, LinkOption.NOFOLLOW_LINKS)) {
                deleteRecursively(target.toFile());
            }
            Files.createDirectories(target);
            try (DirectoryStream<Path> children = Files.newDirectoryStream(source)) {
                for (Path child : children) copyPreservedEntry(sourceRoot, child, destinationRoot);
            }
            copyUnixModeIfAvailable(source, target);
            return;
        }

        if (Files.isRegularFile(source, LinkOption.NOFOLLOW_LINKS)) {
            if (Files.exists(target, LinkOption.NOFOLLOW_LINKS)
                    && Files.isDirectory(target, LinkOption.NOFOLLOW_LINKS)) {
                deleteRecursively(target.toFile());
            }
            Files.copy(source, target, StandardCopyOption.REPLACE_EXISTING);
            copyUnixModeIfAvailable(source, target);
            return;
        }

        throw new IOException("Cannot safely preserve a special filesystem entry: " + source);
    }

    private static void copyUnixModeIfAvailable(Path source, Path destination) {
        try {
            Object value = Files.getAttribute(source, "unix:mode", LinkOption.NOFOLLOW_LINKS);
            if (!(value instanceof Number)) return;
            int mode = safeTarMode(((Number) value).intValue());
            File copy = destination.toFile();
            // Use the Java File permission API here: this helper is also exercised
            // by local JVM tests where android.system.Os is only a stub.
            copy.setReadable((mode & 0444) != 0, false);
            copy.setWritable((mode & 0222) != 0, false);
            copy.setExecutable((mode & 0111) != 0, false);
        } catch (IOException | UnsupportedOperationException | IllegalArgumentException | SecurityException ignored) {
            // Preserve contents and retain the safe permissions of the app filesystem.
        }
    }

    private static boolean hasArm64Abi() {
        for (String abi : Build.SUPPORTED_ABIS) {
            if ("arm64-v8a".equals(abi)) return true;
        }
        return false;
    }

    /** Keep ordinary Unix permissions but strip setuid, setgid and sticky bits. */
    static int safeTarMode(int archiveMode) {
        return archiveMode & 0777;
    }

    private static void checkSpace(File filesDir) throws IOException {
        StatFs stats = new StatFs(filesDir.getAbsolutePath());
        long free = stats.getAvailableBytes();
        if (free < MIN_FREE_BYTES) {
            throw new IOException("At least 1.5 GB of free internal app storage is required; "
                    + (free / (1024L * 1024L)) + " MB is available");
        }
    }

    private static File downloadVerified(Asset asset, File destinationDir,
                                         ProgressListener listener, String stage)
            throws IOException, InterruptedException {
        File destination = new File(destinationDir, asset.name);
        if (destination.isFile() && destination.length() == asset.size
                && gitBlobSha1(destination).equals(asset.gitBlobSha1)) {
            notifyProgress(listener, stage + " (cached and verified)", asset.size, asset.size);
            return destination;
        }
        if (destination.exists() && !destination.delete()) {
            throw new IOException("Could not remove an incomplete cached file: " + asset.name);
        }

        File partial = new File(destinationDir, asset.name + ".part");
        if (partial.exists() && !partial.delete()) {
            throw new IOException("Could not remove an incomplete download: " + asset.name);
        }

        HttpURLConnection connection = null;
        try {
            connection = (HttpURLConnection) new URL(asset.url).openConnection();
            connection.setRequestMethod("GET");
            connection.setConnectTimeout(20_000);
            connection.setReadTimeout(60_000);
            connection.setInstanceFollowRedirects(true);
            connection.setRequestProperty("User-Agent", "SiwaDroid-Runtime-Installer/0.9");
            connection.setRequestProperty("Accept", "application/octet-stream");

            int status = connection.getResponseCode();
            if (status != HttpURLConnection.HTTP_OK) {
                throw new IOException("Upstream download returned HTTP " + status + " for " + asset.name);
            }
            if (!"https".equalsIgnoreCase(connection.getURL().getProtocol())) {
                throw new IOException("Refusing a non-HTTPS runtime download.");
            }
            long advertisedLength = connection.getContentLengthLong();
            if (advertisedLength >= 0 && advertisedLength != asset.size) {
                throw new IOException("Unexpected download size for " + asset.name);
            }

            long total = 0;
            byte[] buffer = new byte[BUFFER_SIZE];
            try (InputStream in = new BufferedInputStream(connection.getInputStream(), BUFFER_SIZE);
                 FileOutputStream file = new FileOutputStream(partial);
                 BufferedOutputStream out = new BufferedOutputStream(file, BUFFER_SIZE)) {
                int read;
                while ((read = in.read(buffer)) != -1) {
                    if (Thread.currentThread().isInterrupted()) throw new InterruptedException();
                    total += read;
                    if (total > asset.size) throw new IOException("Download exceeded the pinned size for " + asset.name);
                    out.write(buffer, 0, read);
                    notifyProgress(listener, stage, total, asset.size);
                }
                out.flush();
                file.getFD().sync();
            }

            if (total != asset.size) {
                throw new IOException("Incomplete download for " + asset.name + ": " + total + "/" + asset.size);
            }
            if (!gitBlobSha1(partial).equals(asset.gitBlobSha1)) {
                throw new IOException("Git blob SHA-1 verification failed for " + asset.name);
            }
            if (!partial.renameTo(destination)) throw new IOException("Could not finalise download " + asset.name);
            return destination;
        } finally {
            if (connection != null) connection.disconnect();
            if (partial.exists()) partial.delete();
        }
    }

    private static void extractTarZstd(File archive, File destination,
                                       ProgressListener listener, String stage)
            throws IOException, InterruptedException {
        Path root = destination.toPath().toAbsolutePath().normalize();
        if (!Files.isDirectory(root)) Files.createDirectories(root);

        Map<Path, Integer> directoryModes = new HashMap<>();
        List<HardLink> hardLinks = new ArrayList<>();
        long expandedBytes = 0;
        int entries = 0;
        byte[] buffer = new byte[BUFFER_SIZE];

        try (InputStream file = new BufferedInputStream(new FileInputStream(archive), BUFFER_SIZE);
             ZstdCompressorInputStream zstd = new ZstdCompressorInputStream(file);
             TarArchiveInputStream tar = new TarArchiveInputStream(zstd)) {
            TarArchiveEntry entry;
            while ((entry = tar.getNextTarEntry()) != null) {
                if (Thread.currentThread().isInterrupted()) throw new InterruptedException();
                if (++entries > MAX_ARCHIVE_ENTRIES) throw new IOException("Archive contains too many entries.");

                Path output = archiveEntryPath(root, entry.getName());
                if (output.equals(root)) {
                    if (entry.isDirectory()) continue;
                    throw new IOException("Archive attempted to overwrite the runtime root.");
                }

                if (entry.isDirectory()) {
                    Files.createDirectories(output);
                    directoryModes.put(output, safeTarMode(entry.getMode()));
                    continue;
                }

                Path parent = output.getParent();
                if (parent == null || !parent.normalize().startsWith(root)) {
                    throw new IOException("Archive entry has an invalid parent path.");
                }
                Files.createDirectories(parent);

                if (entry.isSymbolicLink()) {
                    Path target = symlinkTarget(root, output, entry.getLinkName());
                    Path relativeTarget = output.getParent().relativize(target);
                    Files.deleteIfExists(output);
                    Files.createSymbolicLink(output, relativeTarget);
                    continue;
                }

                if (entry.isLink()) {
                    Path target = archiveEntryPath(root, entry.getLinkName());
                    hardLinks.add(new HardLink(output, target));
                    continue;
                }

                if (!entry.isFile()) {
                    // Device nodes, sockets, FIFOs and other special entries cannot
                    // safely be created inside an ordinary Android app sandbox.
                    continue;
                }

                long size = entry.getSize();
                if (size < 0 || size > MAX_EXPANDED_BYTES || expandedBytes > MAX_EXPANDED_BYTES - size) {
                    throw new IOException("Rootfs archive exceeds the extraction size limit.");
                }
                Files.deleteIfExists(output);
                try (FileOutputStream fileOut = new FileOutputStream(output.toFile());
                     BufferedOutputStream out = new BufferedOutputStream(fileOut, BUFFER_SIZE)) {
                    long remaining = size;
                    while (remaining > 0) {
                        if (Thread.currentThread().isInterrupted()) throw new InterruptedException();
                        int wanted = (int) Math.min(buffer.length, remaining);
                        int read = tar.read(buffer, 0, wanted);
                        if (read < 0) throw new IOException("Unexpected end of archive data.");
                        if (read == 0) continue;
                        out.write(buffer, 0, read);
                        remaining -= read;
                        expandedBytes += read;
                    }
                    out.flush();
                    fileOut.getFD().sync();
                }
                chmod(output.toFile(), safeTarMode(entry.getMode()));
                notifyProgress(listener, stage, expandedBytes, -1);
            }
        }

        // Hard links can appear before their targets. Resolve in passes.
        List<HardLink> pending = new ArrayList<>(hardLinks);
        boolean linked;
        do {
            linked = false;
            for (int i = pending.size() - 1; i >= 0; i--) {
                HardLink item = pending.get(i);
                if (Files.exists(item.target)) {
                    Files.createDirectories(item.path.getParent());
                    Files.deleteIfExists(item.path);
                    Files.createLink(item.path, item.target);
                    pending.remove(i);
                    linked = true;
                }
            }
        } while (linked && !pending.isEmpty());
        if (!pending.isEmpty()) throw new IOException("Archive contains unresolved hard links.");

        List<Map.Entry<Path, Integer>> modes = new ArrayList<>(directoryModes.entrySet());
        modes.sort(Comparator.comparingInt((Map.Entry<Path, Integer> e) -> e.getKey().getNameCount()).reversed());
        for (Map.Entry<Path, Integer> item : modes) chmod(item.getKey().toFile(), item.getValue());
    }

    static Path archiveEntryPath(Path root, String archiveName) throws IOException {
        if (archiveName == null || archiveName.indexOf('\0') >= 0) {
            throw new IOException("Archive contains an invalid entry name.");
        }
        String name = archiveName.replace('\\', '/');
        while (name.startsWith("./")) name = name.substring(2);
        while (name.startsWith("/")) name = name.substring(1);
        if (name.isEmpty() || name.equals(".")) return root;

        Path relative;
        try {
            relative = Paths.get(name).normalize();
        } catch (RuntimeException e) {
            throw new IOException("Archive contains an invalid path.", e);
        }
        if (relative.isAbsolute() || relative.startsWith("..")) {
            throw new IOException("Archive path traversal was blocked.");
        }
        Path output = root.resolve(relative).normalize();
        if (!output.startsWith(root)) throw new IOException("Archive path escaped the runtime root.");
        return output;
    }

    static Path symlinkTarget(Path root, Path linkPath, String linkName) throws IOException {
        if (linkName == null || linkName.isEmpty() || linkName.indexOf('\0') >= 0) {
            throw new IOException("Archive contains an invalid symbolic link.");
        }
        Path target;
        try {
            if (linkName.startsWith("/")) {
                target = root.resolve(linkName.substring(1)).normalize();
            } else {
                target = linkPath.getParent().resolve(linkName).normalize();
            }
        } catch (RuntimeException e) {
            throw new IOException("Archive contains an invalid symbolic link target.", e);
        }
        if (!target.startsWith(root)) throw new IOException("Symbolic link escaped the runtime root.");
        return target;
    }

    private static void validateStagedRootfs(File root) throws IOException {
        File shell = firstFile(root,
                "bin/sh", "usr/bin/sh", "bin/bash", "usr/bin/bash");
        if (shell == null || !shell.exists()) throw new IOException("Rootfs validation failed: no Linux shell was found.");

        File box64 = firstFile(root, "usr/local/bin/box64", "usr/bin/box64");
        if (box64 == null || !box64.isFile()) throw new IOException("Rootfs validation failed: Box64 executable was not installed.");

        try (InputStream in = new FileInputStream(box64)) {
            byte[] header = new byte[20];
            int read = 0;
            while (read < header.length) {
                int n = in.read(header, read, header.length - read);
                if (n < 0) break;
                read += n;
            }
            if (read < 20 || header[0] != 0x7f || header[1] != 'E'
                    || header[2] != 'L' || header[3] != 'F'
                    || header[4] != 2 || header[5] != 1) {
                throw new IOException("Box64 is not a valid 64-bit little-endian ELF executable.");
            }
            int machine = (header[18] & 0xff) | ((header[19] & 0xff) << 8);
            if (machine != 183) throw new IOException("Box64 binary is not built for an ARM64 Android host.");
        }

        File wine = firstFile(root, "opt/wine/bin/wine64", "opt/wine/bin/wine");
        if (wine != null && !wine.isFile()) throw new IOException("Wine path is not a regular file.");
    }

    private static File firstFile(File root, String... paths) {
        for (String path : paths) {
            File candidate = new File(root, path);
            if (candidate.exists()) return candidate;
        }
        return null;
    }

    static String gitBlobSha1(File file) throws IOException {
        final MessageDigest digest;
        try {
            digest = MessageDigest.getInstance("SHA-1");
        } catch (java.security.NoSuchAlgorithmException e) {
            throw new IOException("SHA-1 is unavailable on this Android runtime.", e);
        }
        long size = file.length();
        digest.update(("blob " + size + "\0").getBytes(StandardCharsets.US_ASCII));
        byte[] buffer = new byte[BUFFER_SIZE];
        try (InputStream in = new BufferedInputStream(new FileInputStream(file), BUFFER_SIZE)) {
            int read;
            while ((read = in.read(buffer)) != -1) digest.update(buffer, 0, read);
        }
        StringBuilder hex = new StringBuilder();
        for (byte value : digest.digest()) hex.append(String.format("%02x", value & 0xff));
        return hex.toString();
    }

    private static void copyFile(File source, File destination) throws IOException {
        File parent = destination.getParentFile();
        if (parent == null || (!parent.isDirectory() && !parent.mkdirs())) {
            throw new IOException("Could not create configuration parent directory.");
        }
        try (InputStream in = new FileInputStream(source);
             FileOutputStream out = new FileOutputStream(destination)) {
            byte[] buffer = new byte[32 * 1024];
            int read;
            while ((read = in.read(buffer)) != -1) out.write(buffer, 0, read);
            out.getFD().sync();
        }
    }

    private static void writeText(File file, String text) throws IOException {
        File parent = file.getParentFile();
        if (parent == null || (!parent.isDirectory() && !parent.mkdirs())) {
            throw new IOException("Could not create runtime metadata directory.");
        }
        try (FileOutputStream out = new FileOutputStream(file)) {
            out.write(text.getBytes(StandardCharsets.UTF_8));
            out.getFD().sync();
        }
    }

    private static void chmod(File file, int mode) {
        try {
            Os.chmod(file.getAbsolutePath(), mode & 07777);
        } catch (ErrnoException | RuntimeException ignored) {
            // Android filesystems can restrict permission changes. The Android
            // Os class is also stubbed in local JVM tests, so keep a File API
            // fallback for those environments.
            try {
                if ((mode & 0100) != 0) file.setExecutable(true, true);
                if ((mode & 0400) != 0) file.setReadable(true, true);
                if ((mode & 0200) != 0) file.setWritable(true, true);
            } catch (SecurityException ignoredAgain) {
                // Leave the safe app-filesystem defaults in place.
            }
        }
    }

    private static void deleteRecursively(File file) {
        if (file == null) return;
        // Check symlinks before exists(): a dangling symlink returns false from
        // File.exists(), but still needs to be removed during rollback/cleanup.
        if (Files.isSymbolicLink(file.toPath())) {
            try { Files.deleteIfExists(file.toPath()); } catch (IOException ignored) { }
            return;
        }
        if (!file.exists()) return;
        if (file.isDirectory()) {
            File[] children = file.listFiles();
            if (children != null) for (File child : children) deleteRecursively(child);
        }
        file.delete();
    }

    private static void notifyProgress(ProgressListener listener, String stage, long completed, long total) {
        if (listener != null) listener.onProgress(stage, completed, total);
    }

    private static String safeMessage(Exception error) {
        String message = error.getMessage();
        return message == null || message.isEmpty() ? error.getClass().getSimpleName() : message;
    }

    private static final class Asset {
        final String name;
        final String url;
        final long size;
        final String gitBlobSha1;
        Asset(String name, String url, long size, String gitBlobSha1) {
            this.name = name;
            this.url = url;
            this.size = size;
            this.gitBlobSha1 = gitBlobSha1;
        }
    }

    private static final class HardLink {
        final Path path;
        final Path target;
        HardLink(Path path, Path target) {
            this.path = path;
            this.target = target;
        }
    }
}

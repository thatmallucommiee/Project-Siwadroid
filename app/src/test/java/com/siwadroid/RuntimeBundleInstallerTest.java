package com.siwadroid;

import org.junit.Test;

import java.io.IOException;
import java.io.File;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.fail;

public class RuntimeBundleInstallerTest {
    private final Path root = Paths.get("/tmp/siwadroid-test-root").toAbsolutePath().normalize();

    @Test public void computesGitBlobSha1WithNulSeparatedObjectHeader() throws Exception {
        File file = File.createTempFile("siwadroid-git-blob", ".txt");
        try {
            Files.write(file.toPath(), "test\n".getBytes(StandardCharsets.UTF_8));
            assertEquals("9daeafb9864cf43055ae93beb0afd6c7d144bfa4",
                    RuntimeBundleInstaller.gitBlobSha1(file));
        } finally {
            file.delete();
        }
    }

    @Test public void stripsSpecialPermissionBitsFromArchiveModes() {
        assertEquals(0755, RuntimeBundleInstaller.safeTarMode(04755));
        assertEquals(0644, RuntimeBundleInstaller.safeTarMode(02644));
        assertEquals(0700, RuntimeBundleInstaller.safeTarMode(01700));
    }


    @Test public void preservesHomeAndInstalledWineWhenRepairingBaseRootfs() throws Exception {
        Path temp = Files.createTempDirectory("siwadroid-preserve");
        Path current = temp.resolve("current");
        Path staged = temp.resolve("staged");
        Files.createDirectories(current.resolve("home/player/saves"));
        Files.createDirectories(current.resolve("opt/installed-wine/wine/bin"));
        Files.write(current.resolve("home/player/saves/slot1.dat"), new byte[] {1, 2, 3});
        Files.write(current.resolve("opt/installed-wine/wine/bin/wine64"), new byte[] {4, 5, 6});
        Files.createDirectories(staged);
        RuntimeBundleInstaller.preserveExistingRuntimeData(current.toFile(), staged.toFile());
        assertEquals(3, Files.size(staged.resolve("home/player/saves/slot1.dat")));
        assertEquals(3, Files.size(staged.resolve("opt/installed-wine/wine/bin/wine64")));
    }

    @Test public void rejectsPreservedSymlinksThatEscapeTheOldRoot() throws Exception {
        Path temp = Files.createTempDirectory("siwadroid-preserve-link");
        Path current = temp.resolve("current");
        Path staged = temp.resolve("staged");
        Files.createDirectories(current.resolve("home/player"));
        Files.createDirectories(staged);
        Files.createSymbolicLink(current.resolve("home/player/escape"), Paths.get("../../../../etc/passwd"));
        try {
            RuntimeBundleInstaller.preserveExistingRuntimeData(current.toFile(), staged.toFile());
            fail("Expected an out-of-root preserved symlink to be rejected");
        } catch (IOException expected) {
            // expected
        }
    }

    @Test public void preservesOnlyRootContainedHomeAndWineData() throws Exception {
        Path temp = Files.createTempDirectory("siwadroid-preserve-path");
        Path current = temp.resolve("current");
        Path staged = temp.resolve("staged");
        Files.createDirectories(current.resolve("home/player"));
        Files.createDirectories(staged);
        try {
            RuntimeBundleInstaller.copyPreservedPath(current, temp.resolve("outside"), staged);
            fail("Expected a path outside the old root to be rejected");
        } catch (IOException expected) {
            // expected
        }
    }

    @Test public void normalArchivePathsStayUnderRoot() throws Exception {
        assertEquals(root.resolve("usr/bin/box64"),
                RuntimeBundleInstaller.archiveEntryPath(root, "./usr/bin/box64"));
        assertEquals(root.resolve("etc/passwd"),
                RuntimeBundleInstaller.archiveEntryPath(root, "/etc/passwd"));
    }

    @Test public void blocksParentTraversal() throws Exception {
        assertRejected("../outside");
        assertRejected("usr/../../outside");
        assertRejected("/../../outside");
    }

    @Test public void absoluteAndRelativeSymlinkTargetsAreRootedInsideRootfs() throws Exception {
        Path link = root.resolve("usr/bin/tool");
        assertEquals(root.resolve("usr/lib/libc.so"),
                RuntimeBundleInstaller.symlinkTarget(root, link, "../lib/libc.so"));
        assertEquals(root.resolve("usr/lib/ld-linux-aarch64.so.1"),
                RuntimeBundleInstaller.symlinkTarget(root, link, "/usr/lib/ld-linux-aarch64.so.1"));
    }

    @Test public void blocksSymlinkEscape() throws Exception {
        Path link = root.resolve("usr/bin/tool");
        try {
            RuntimeBundleInstaller.symlinkTarget(root, link, "../../../../../../etc/passwd");
            fail("Expected symlink traversal to be rejected");
        } catch (IOException expected) {
            // expected
        }
    }

    private void assertRejected(String path) throws Exception {
        try {
            RuntimeBundleInstaller.archiveEntryPath(root, path);
            fail("Expected archive path to be rejected: " + path);
        } catch (IOException expected) {
            // expected
        }
    }
}

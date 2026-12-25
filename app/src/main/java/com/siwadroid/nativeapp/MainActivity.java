package com.siwadroid.nativeapp;

import android.content.ContentResolver;
import android.content.ClipData;
import android.content.Intent;
import android.content.SharedPreferences;
import android.view.ViewGroup;
import android.widget.ScrollView;
import android.widget.TextView;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.widget.Toast;

import androidx.annotation.Nullable;
import androidx.appcompat.app.AlertDialog;

import com.google.androidgamesdk.GameActivity;

import java.io.IOException;
import java.util.ArrayDeque;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public final class MainActivity extends GameActivity {
    private static final int REQUEST_GAME_FOLDER = 0x5349;
    private static final int REQUEST_EXPORT_FOLDER = 0x534A;
    private static final String PREFS = "siwadroid_game_data";
    private static final String KEY_TREE_URI = "origins_game_tree_uri";
    private static final int MAX_DOCUMENTS = 100_000;
    private static final int MAX_DEPTH = 32;

    private final ExecutorService archiveExecutor = Executors.newSingleThreadExecutor();

    private static native void nativeBeginForgeScan();
    private static native boolean nativeAddForgeArchive(int fd, long size, String displayName);
    private static native String nativeGetIndexedArchiveCount();
    private static native int nativeProbeOriginsResource(String exactResourceName);
    private static native int nativeGetDecodedOriginsChunkCount();
    private static native long nativeExportDecodedOrigins(int outputFd);

    @Override
    protected void onCreate(@Nullable Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        final SharedPreferences preferences = getSharedPreferences(PREFS, MODE_PRIVATE);
        final String savedTree = preferences.getString(KEY_TREE_URI, null);
        if (savedTree != null) {
            scanGameFolder(Uri.parse(savedTree));
        } else {
            requestGameFolder();
        }
    }

    private void requestGameFolder() {
        runOnUiThread(() -> new AlertDialog.Builder(this)
            .setTitle("Select Assassin's Creed Origins folder")
            .setMessage("Choose the folder containing DataPC.forge and the other game archives. SiwaDroid reads files in place; it does not copy or modify them.")
            .setCancelable(false)
            .setNegativeButton("Later", (dialog, which) ->
                Toast.makeText(this, "The game folder can be selected after launch.", Toast.LENGTH_LONG).show())
            .setPositiveButton("Choose folder", (dialog, which) -> {
                Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
                intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION
                    | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION
                    | Intent.FLAG_GRANT_PREFIX_URI_PERMISSION);
                startActivityForResult(intent, REQUEST_GAME_FOLDER);
            })
            .show());
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, @Nullable Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != REQUEST_GAME_FOLDER && requestCode != REQUEST_EXPORT_FOLDER) return;
        if (resultCode != RESULT_OK || data == null) return;
        final Uri treeUri = data.getData();
        if (treeUri == null) return;

        final int granted = data.getFlags() & (Intent.FLAG_GRANT_READ_URI_PERMISSION
            | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
        if (requestCode == REQUEST_EXPORT_FOLDER) {
            try {
                getContentResolver().takePersistableUriPermission(
                    treeUri, granted & (Intent.FLAG_GRANT_READ_URI_PERMISSION
                        | Intent.FLAG_GRANT_WRITE_URI_PERMISSION));
            } catch (SecurityException ignored) {
                // The picker grant can still be used for this export session.
            }
            exportDecodedOrigins(treeUri);
            return;
        }

        try {
            getContentResolver().takePersistableUriPermission(
                treeUri, granted & Intent.FLAG_GRANT_READ_URI_PERMISSION);
        } catch (SecurityException ignored) {
            // The read grant from this picker result can still be used this session.
        }
        getSharedPreferences(PREFS, MODE_PRIVATE).edit()
            .putString(KEY_TREE_URI, treeUri.toString()).apply();
        scanGameFolder(treeUri);
    }

    private void scanGameFolder(Uri treeUri) {
        Toast.makeText(this, "Indexing Origins Forge archives…", Toast.LENGTH_SHORT).show();
        archiveExecutor.execute(() -> {
            final ContentResolver resolver = getContentResolver();
            nativeBeginForgeScan();

            int documentsVisited = 0;
            int archivesOpened = 0;
            int archivesIndexed = 0;
            final ArrayDeque<DirectoryNode> pending = new ArrayDeque<>();
            final String rootDocumentId;
            try {
                rootDocumentId = DocumentsContract.getTreeDocumentId(treeUri);
            } catch (RuntimeException error) {
                showScanResult("Cannot open the selected game folder: " + error.getMessage(), nativeGetIndexedArchiveCount());
                return;
            }
            pending.add(new DirectoryNode(rootDocumentId, 0));

            while (!pending.isEmpty() && documentsVisited < MAX_DOCUMENTS) {
                final DirectoryNode directory = pending.removeFirst();
                final Uri childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(
                    treeUri, directory.documentId);
                final String[] columns = {
                    DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                    DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                    DocumentsContract.Document.COLUMN_MIME_TYPE,
                    DocumentsContract.Document.COLUMN_SIZE
                };

                try (Cursor cursor = resolver.query(childrenUri, columns, null, null, null)) {
                    if (cursor == null) continue;
                    final int idColumn = cursor.getColumnIndex(DocumentsContract.Document.COLUMN_DOCUMENT_ID);
                    final int nameColumn = cursor.getColumnIndex(DocumentsContract.Document.COLUMN_DISPLAY_NAME);
                    final int mimeColumn = cursor.getColumnIndex(DocumentsContract.Document.COLUMN_MIME_TYPE);
                    final int sizeColumn = cursor.getColumnIndex(DocumentsContract.Document.COLUMN_SIZE);
                    if (idColumn < 0 || nameColumn < 0 || mimeColumn < 0) continue;

                    while (cursor.moveToNext() && documentsVisited < MAX_DOCUMENTS) {
                        documentsVisited++;
                        final String documentId = cursor.getString(idColumn);
                        final String displayName = cursor.getString(nameColumn);
                        final String mimeType = cursor.getString(mimeColumn);
                        if (documentId == null || displayName == null) continue;

                        if (DocumentsContract.Document.MIME_TYPE_DIR.equals(mimeType)) {
                            if (directory.depth < MAX_DEPTH) {
                                pending.addLast(new DirectoryNode(documentId, directory.depth + 1));
                            }
                            continue;
                        }

                        if (!displayName.toLowerCase(Locale.ROOT).endsWith(".forge")) continue;
                        archivesOpened++;
                        final Uri documentUri = DocumentsContract.buildDocumentUriUsingTree(treeUri, documentId);
                        try (ParcelFileDescriptor descriptor = resolver.openFileDescriptor(documentUri, "r")) {
                            if (descriptor == null) continue;
                            long size = descriptor.getStatSize();
                            if (size <= 0 && sizeColumn >= 0 && !cursor.isNull(sizeColumn)) {
                                size = cursor.getLong(sizeColumn);
                            }
                            if (size <= 0) continue;
                            if (nativeAddForgeArchive(descriptor.getFd(), size, displayName)) {
                                archivesIndexed++;
                            }
                        } catch (IOException | RuntimeException error) {
                            android.util.Log.w("SiwaDroidNative",
                                "Could not index " + displayName + ": " + error.getMessage());
                        }
                    }
                } catch (RuntimeException error) {
                    android.util.Log.w("SiwaDroidNative",
                        "Cannot enumerate game folder: " + error.getMessage());
                }
            }

            final int decodedBaseChunks = nativeProbeOriginsResource("EGY_RUI_Block_Stone_02A");
            int decodedLodChunks = 0;
            for (int lod = 0; lod <= 3; lod++) {
                decodedLodChunks += nativeProbeOriginsResource("EGY_RUI_Block_Stone_02A_LOD" + lod);
            }
            final String nativeReport = nativeGetIndexedArchiveCount();
            final String result = "Origins scan: " + archivesIndexed + " indexed / "
                + archivesOpened + " Forge files; " + documentsVisited
                + " documents visited" + (documentsVisited >= MAX_DOCUMENTS ? " (limit reached)" : "")
                + ". Native archive count: " + archivesIndexed
                + ". Decoded base chunks: " + decodedBaseChunks
                + "; LOD chunks: " + decodedLodChunks + ".";
            showScanResult(result, nativeReport);
        });
    }

    private void showScanResult(String message, String report) {
        final String safeReport = report == null || report.isEmpty()
            ? "No native Origins report was produced.\n" + message
            : report + "\n\n" + message;
        final boolean hasDecodedChunks = nativeGetDecodedOriginsChunkCount() > 0;
        runOnUiThread(() -> {
            Toast.makeText(this, message, Toast.LENGTH_LONG).show();
            final TextView reportView = new TextView(this);
            reportView.setText(safeReport);
            reportView.setTextIsSelectable(true);
            reportView.setTextSize(12);
            final int padding = (int) (16 * getResources().getDisplayMetrics().density);
            reportView.setPadding(padding, padding, padding, padding);
            final ScrollView scroll = new ScrollView(this);
            scroll.addView(reportView, new ScrollView.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
            final AlertDialog.Builder builder = new AlertDialog.Builder(this)
                .setTitle("Origins asset report")
                .setView(scroll)
                .setPositiveButton("Share report", (dialog, which) -> {
                    Intent share = new Intent(Intent.ACTION_SEND);
                    share.setType("text/plain");
                    share.putExtra(Intent.EXTRA_SUBJECT, "SiwaDroid Origins asset report");
                    share.putExtra(Intent.EXTRA_TEXT, safeReport);
                    startActivity(Intent.createChooser(share, "Share Origins report"));
                })
                .setNegativeButton("Close", null);
            if (hasDecodedChunks) {
                builder.setNeutralButton("Export decoded chunks", (dialog, which) -> requestExportFolder());
            }
            builder.show();
        });
        android.util.Log.i("SiwaDroidNative", message);
    }

    private void requestExportFolder() {
        runOnUiThread(() -> new AlertDialog.Builder(this)
            .setTitle("Choose decoded-data export folder")
            .setMessage("SiwaDroid will create a separate .sdod file containing the actual raw/Oodle-decoded resource chunks. The original game archives will not be changed.")
            .setNegativeButton("Cancel", null)
            .setPositiveButton("Choose folder", (dialog, which) -> {
                Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
                intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION
                    | Intent.FLAG_GRANT_WRITE_URI_PERMISSION
                    | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION
                    | Intent.FLAG_GRANT_PREFIX_URI_PERMISSION);
                startActivityForResult(intent, REQUEST_EXPORT_FOLDER);
            })
            .show());
    }

    private void exportDecodedOrigins(Uri treeUri) {
        Toast.makeText(this, "Writing decoded Origins chunks…", Toast.LENGTH_SHORT).show();
        archiveExecutor.execute(() -> {
            Uri outputUri = null;
            try {
                final ContentResolver resolver = getContentResolver();
                final String rootDocumentId = DocumentsContract.getTreeDocumentId(treeUri);
                final Uri rootDocumentUri = DocumentsContract.buildDocumentUriUsingTree(
                    treeUri, rootDocumentId);
                final String fileName = "SiwaDroid_Origins_Decoded_Chunks_"
                    + System.currentTimeMillis() + ".sdod";
                outputUri = DocumentsContract.createDocument(
                    resolver, rootDocumentUri, "application/octet-stream", fileName);
                if (outputUri == null) throw new IOException("The selected provider did not create the output file.");

                final long written;
                try (ParcelFileDescriptor descriptor = resolver.openFileDescriptor(outputUri, "w")) {
                    if (descriptor == null) throw new IOException("Could not open the decoded-data output file.");
                    written = nativeExportDecodedOrigins(descriptor.getFd());
                }
                if (written <= 0L) throw new IOException("Native decoded-data export failed.");

                final Uri savedUri = outputUri;
                runOnUiThread(() -> new AlertDialog.Builder(this)
                    .setTitle("Decoded Origins data exported")
                    .setMessage("Wrote " + written + " bytes to " + fileName
                        + ". Share this .sdod file back into the development conversation so its Havok payloads can be decoded into real geometry.")
                    .setPositiveButton("Share file", (dialog, which) -> shareDecodedBundle(savedUri, fileName))
                    .setNegativeButton("Close", null)
                    .show());
            } catch (IOException | RuntimeException error) {
                final String detail = error.getMessage() == null ? error.getClass().getSimpleName() : error.getMessage();
                runOnUiThread(() -> new AlertDialog.Builder(this)
                    .setTitle("Decoded-data export failed")
                    .setMessage(detail)
                    .setPositiveButton("Close", null)
                    .show());
            }
        });
    }

    private void shareDecodedBundle(Uri outputUri, String fileName) {
        Intent share = new Intent(Intent.ACTION_SEND);
        share.setType("application/octet-stream");
        share.putExtra(Intent.EXTRA_STREAM, outputUri);
        share.setClipData(ClipData.newUri(getContentResolver(), fileName, outputUri));
        share.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        startActivity(Intent.createChooser(share, "Share decoded Origins data"));
    }

    @Override
    protected void onDestroy() {
        archiveExecutor.shutdownNow();
        super.onDestroy();
    }

    private static final class DirectoryNode {
        final String documentId;
        final int depth;
        DirectoryNode(String documentId, int depth) {
            this.documentId = documentId;
            this.depth = depth;
        }
    }
}

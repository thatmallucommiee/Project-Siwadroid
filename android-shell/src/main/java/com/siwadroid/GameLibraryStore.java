package com.siwadroid;

import android.content.ContentResolver;
import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.provider.DocumentsContract;

import java.util.ArrayDeque;
import java.util.Locale;

/** SAF-based game-folder scanner. It only identifies user-selected files; it does not bypass DRM. */
public final class GameLibraryStore {
    public static final class ScanResult {
        public final boolean found;
        public final String executableUri;
        public final String relativePath;
        public final int filesVisited;
        public final boolean truncated;
        public final String message;

        ScanResult(boolean found, String executableUri, String relativePath,
                   int filesVisited, boolean truncated, String message) {
            this.found = found;
            this.executableUri = executableUri;
            this.relativePath = relativePath;
            this.filesVisited = filesVisited;
            this.truncated = truncated;
            this.message = message;
        }
    }

    private static final int MAX_DEPTH = 6;
    private static final int MAX_DOCUMENTS = 12000;
    private static final class Node {
        final String id;
        final String path;
        final int depth;
        Node(String id, String path, int depth) { this.id = id; this.path = path; this.depth = depth; }
    }

    private GameLibraryStore() {}

    public static ScanResult scan(Context context, Uri treeUri) {
        if (treeUri == null) return new ScanResult(false, null, null, 0, false, "No folder selected.");
        ContentResolver resolver = context.getContentResolver();
        String rootId;
        try {
            rootId = DocumentsContract.getTreeDocumentId(treeUri);
        } catch (RuntimeException e) {
            return new ScanResult(false, null, null, 0, false, "Selected folder is not a valid document tree.");
        }

        ArrayDeque<Node> queue = new ArrayDeque<>();
        queue.add(new Node(rootId, "", 0));
        int visited = 0;
        while (!queue.isEmpty() && visited < MAX_DOCUMENTS) {
            Node parent = queue.removeFirst();
            Uri childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, parent.id);
            String[] columns = {
                    DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                    DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                    DocumentsContract.Document.COLUMN_MIME_TYPE
            };
            try (Cursor cursor = resolver.query(childrenUri, columns, null, null, null)) {
                if (cursor == null) continue;
                int idColumn = cursor.getColumnIndex(DocumentsContract.Document.COLUMN_DOCUMENT_ID);
                int nameColumn = cursor.getColumnIndex(DocumentsContract.Document.COLUMN_DISPLAY_NAME);
                int mimeColumn = cursor.getColumnIndex(DocumentsContract.Document.COLUMN_MIME_TYPE);
                if (idColumn < 0 || nameColumn < 0 || mimeColumn < 0) continue;
                while (cursor.moveToNext()) {
                    visited++;
                    String id = cursor.getString(idColumn);
                    String name = cursor.getString(nameColumn);
                    String mime = cursor.getString(mimeColumn);
                    if (id == null || name == null) continue;
                    String path = parent.path.isEmpty() ? name : parent.path + "/" + name;
                    if (name.equalsIgnoreCase("ACOrigins.exe")) {
                        Uri fileUri = DocumentsContract.buildDocumentUriUsingTree(treeUri, id);
                        return new ScanResult(true, fileUri.toString(), path, visited, false,
                                "Assassin's Creed Origins executable found. Runtime integration is still required.");
                    }
                    if (DocumentsContract.Document.MIME_TYPE_DIR.equals(mime) && parent.depth < MAX_DEPTH) {
                        queue.addLast(new Node(id, path, parent.depth + 1));
                    }
                    if (visited >= MAX_DOCUMENTS) break;
                }
            } catch (SecurityException e) {
                return new ScanResult(false, null, null, visited, false,
                        "Folder access was revoked. Select the game folder again.");
            } catch (Exception e) {
                return new ScanResult(false, null, null, visited, false,
                        "Folder scan failed: " + e.getClass().getSimpleName());
            }
        }
        boolean truncated = !queue.isEmpty();
        return new ScanResult(false, null, null, visited, truncated,
                truncated ? "Scan limit reached. Move the game to a shallower folder structure and retry."
                        : "ACOrigins.exe was not found in the selected folder tree.");
    }
}

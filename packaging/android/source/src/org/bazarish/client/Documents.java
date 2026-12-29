// Bazarish project (c) 2026
package org.bazarish.client;

import android.app.DownloadManager;
import android.content.ActivityNotFoundException;
import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.media.MediaMetadataRetriever;
import android.net.Uri;
import android.os.Environment;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.provider.MediaStore;
import android.provider.OpenableColumns;
import android.util.Log;

import androidx.core.content.FileProvider;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.OutputStream;
import java.util.List;

public final class Documents {
    private static final String TAG = "bazarish";
    // content://authority/tree/<id>
    private static final int TREE_SEGMENTS = 2;
    private static final String FILE_PROVIDER = ".qtprovider";
    private static final String PACKAGE_MIME = "application/vnd.android.package-archive";

    private Documents() {}

    // Into the shared Downloads, which renames on a clash itself; false when it refuses the file.
    public static boolean saveToDownloads(Context context, String name, String mime, byte[] bytes) {
        ContentResolver resolver = context.getContentResolver();
        ContentValues values = new ContentValues();
        values.put(MediaStore.MediaColumns.DISPLAY_NAME, name);
        values.put(MediaStore.MediaColumns.MIME_TYPE, mime);
        values.put(MediaStore.MediaColumns.IS_PENDING, 1);
        Uri saved = resolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values);
        if (saved == null) {
            Log.w(TAG, "Downloads did not take a file");
            return false;
        }
        try (OutputStream out = resolver.openOutputStream(saved)) {
            out.write(bytes);
        } catch (Exception e) {
            Log.w(TAG, "a file for Downloads was not written: " + e);
            dropPending(resolver, saved);
            return false;
        }
        values.clear();
        values.put(MediaStore.MediaColumns.IS_PENDING, 0);
        if (resolver.update(saved, values, null, null) != 1) {
            Log.w(TAG, "Downloads did not publish a written file");
            dropPending(resolver, saved);
            return false;
        }
        return true;
    }

    private static void dropPending(ContentResolver resolver, Uri saved) {
        if (resolver.delete(saved, null, null) != 1) {
            Log.w(TAG, "Downloads kept an unfinished entry: " + saved);
        }
    }

    // The first frame, fitting edge x edge, as PNG; null when the file holds no video.
    public static byte[] videoFrame(Context context, String location, int edge) {
        try (MediaMetadataRetriever retriever = new MediaMetadataRetriever()) {
            if (location.startsWith(ContentResolver.SCHEME_CONTENT + ":")) {
                retriever.setDataSource(context, Uri.parse(location));
            } else {
                retriever.setDataSource(location);
            }
            Bitmap frame = retriever.getScaledFrameAtTime(0, MediaMetadataRetriever.OPTION_CLOSEST_SYNC, edge, edge);
            if (frame == null) {
                return null;
            }
            ByteArrayOutputStream png = new ByteArrayOutputStream();
            // PNG ignores the quality.
            if (!frame.compress(Bitmap.CompressFormat.PNG, 0, png)) {
                return null;
            }
            return png.toByteArray();
        } catch (Exception e) {
            Log.w(TAG, "a video gave no frame: " + e);
            return null;
        }
    }

    // A descriptor the caller owns and closes, or -1 when the provider refuses it.
    public static int open(Context context, String uri, String mode) {
        try {
            ParcelFileDescriptor document =
                context.getContentResolver().openFileDescriptor(Uri.parse(uri), mode);
            return document == null ? -1 : document.detachFd();
        } catch (Exception e) {
            Log.w(TAG, "a document did not open (" + mode + "): " + e);
            return -1;
        }
    }

    // The tree itself, not a document picked inside it.
    public static boolean isTree(String uri) {
        List<String> segments = Uri.parse(uri).getPathSegments();
        return segments.size() == TREE_SEGMENTS && "tree".equals(segments.get(0));
    }

    // Its non-empty files, at most limit + 1, as JSON; null when the tree no longer answers.
    public static String tree(Context context, String uri, int limit) {
        Uri tree = Uri.parse(uri);
        JSONArray files = new JSONArray();
        try {
            walk(context.getContentResolver(), tree, DocumentsContract.getTreeDocumentId(tree), "", files, limit);
        } catch (Exception e) {
            Log.w(TAG, "a folder did not list its files: " + e);
            return null;
        }
        return files.toString();
    }

    private static void walk(ContentResolver resolver, Uri tree, String parent, String prefix, JSONArray files,
                             int limit) throws JSONException {
        String[] columns = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME,
            Document.COLUMN_MIME_TYPE, Document.COLUMN_SIZE, Document.COLUMN_LAST_MODIFIED};
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, parent);
        try (Cursor rows = resolver.query(children, columns, null, null, null)) {
            if (rows == null) {
                throw new IllegalStateException("the provider gave no rows for " + children);
            }
            while (rows.moveToNext() && files.length() <= limit) {
                String id = rows.getString(0);
                String path = prefix + rows.getString(1);
                if (Document.MIME_TYPE_DIR.equals(rows.getString(2))) {
                    walk(resolver, tree, id, path + "/", files, limit);
                    continue;
                }
                long size = rows.isNull(3) ? 0 : rows.getLong(3);
                if (size == 0) {
                    continue;
                }
                files.put(new JSONObject()
                    .put("path", path)
                    .put("size", size)
                    .put("modified", rows.isNull(4) ? 0 : rows.getLong(4))
                    .put("uri", DocumentsContract.buildDocumentUriUsingTree(tree, id).toString()));
            }
        }
    }

    // A tree answers for itself as the document at its root.
    private static Uri documentOf(String uri) {
        Uri parsed = Uri.parse(uri);
        return isTree(uri)
            ? DocumentsContract.buildDocumentUriUsingTree(parsed, DocumentsContract.getTreeDocumentId(parsed))
            : parsed;
    }

    // The name the provider shows, or "" when it no longer answers for the document.
    public static String name(Context context, String uri) {
        String[] column = {OpenableColumns.DISPLAY_NAME};
        try (Cursor row =
                 context.getContentResolver().query(documentOf(uri), column, null, null, null)) {
            return row != null && row.moveToFirst() && !row.isNull(0) ? row.getString(0) : "";
        } catch (Exception e) {
            Log.w(TAG, "a document did not answer for its name: " + e);
            return "";
        }
    }

    // Bytes, or -1 when the provider does not say.
    public static long size(Context context, String uri) {
        String[] column = {OpenableColumns.SIZE};
        try (Cursor row =
                 context.getContentResolver().query(Uri.parse(uri), column, null, null, null)) {
            return row != null && row.moveToFirst() && !row.isNull(0) ? row.getLong(0) : -1;
        } catch (Exception e) {
            Log.w(TAG, "a document did not answer for its size: " + e);
            return -1;
        }
    }

    // The type the provider gives, or "" when it does not say.
    public static String mime(Context context, String uri) {
        try {
            String type = context.getContentResolver().getType(Uri.parse(uri));
            return type == null ? "" : type;
        } catch (Exception e) {
            Log.w(TAG, "a document did not answer for its type: " + e);
            return "";
        }
    }

    // Files the app makes in the shared Downloads it reads and writes there by path.
    public static String downloads() {
        return Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS)
            .getAbsolutePath();
    }

    public static boolean showDownloads(Context context) {
        try {
            context.startActivity(new Intent(DownloadManager.ACTION_VIEW_DOWNLOADS)
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            return true;
        } catch (ActivityNotFoundException e) {
            Log.w(TAG, "nothing shows Downloads: " + e);
            return false;
        }
    }

    // A tree opens as its folder in the files app; a document opens in an app for its type.
    public static boolean showDocument(Context context, String uri) {
        String type = isTree(uri) ? Document.MIME_TYPE_DIR : mime(context, uri);
        Intent view = new Intent(Intent.ACTION_VIEW)
            .setDataAndType(documentOf(uri), type)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_GRANT_READ_URI_PERMISSION);
        try {
            context.startActivity(view);
            return true;
        } catch (ActivityNotFoundException e) {
            Log.w(TAG, "nothing shows a document of type " + type + ": " + e);
            return false;
        }
    }

    // The system asks to allow this source and to confirm.
    public static boolean install(Context context, String path) {
        Intent install = new Intent(Intent.ACTION_VIEW)
            .setDataAndType(FileProvider.getUriForFile(context, context.getPackageName() + FILE_PROVIDER, new File(path)),
                PACKAGE_MIME)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_GRANT_READ_URI_PERMISSION);
        try {
            context.startActivity(install);
            return true;
        } catch (ActivityNotFoundException e) {
            Log.w(TAG, "nothing installs a package: " + e);
            return false;
        }
    }

    public static boolean delete(Context context, String uri) {
        try {
            return DocumentsContract.deleteDocument(context.getContentResolver(), Uri.parse(uri));
        } catch (Exception e) {
            Log.w(TAG, "a document was not deleted: " + e);
            return false;
        }
    }
}

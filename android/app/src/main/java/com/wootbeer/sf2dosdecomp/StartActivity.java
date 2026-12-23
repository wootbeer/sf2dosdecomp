package com.wootbeer.sf2dosdecomp;

import android.app.Activity;
import android.content.ContentResolver;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.IOException;
import java.io.InputStream;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/** Starts the game, once its files have been chosen. From the shortcut of its icon it takes the player's own music and pictures */
public class StartActivity extends Activity {
    private static final int FOLDER = 1, ZIP = 2;
    private static final String ADD = "com.wootbeer.sf2dosdecomp.ADD";
    private GameFiles files;
    private TextView said;
    private Button folder, zip, remove;
    private boolean adding;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        files = new GameFiles(getFilesDir());
        adding = files.there() && ADD.equals(getIntent().getAction());
        if (files.there() && !adding) { play(); return; }
        final int gap = (int) (24 * getResources().getDisplayMetrics().density);
        final LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        l.setGravity(Gravity.CENTER);
        l.setPadding(gap * 2, gap, gap * 2, gap);
        said = new TextView(this);
        said.setText(adding ? R.string.own : R.string.need);
        said.setTextSize(18);
        said.setGravity(Gravity.CENTER);
        said.setPadding(0, 0, 0, gap);
        l.addView(said);
        folder = button(l, R.string.folder, new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), FOLDER);
        zip = button(l, R.string.zip, new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), ZIP);
        if (adding) {
            remove = button(l, R.string.remove, null, 0);
            remove.setOnClickListener(v -> { files.removeOwn(); say(getString(R.string.removed)); });
            button(l, R.string.play, null, 0).setOnClickListener(v -> play());
        }
        setContentView(l);
        folder.requestFocus();
    }

    private Button button(LinearLayout l, int text, Intent asks, int code) {
        final Button b = new Button(this);
        b.setText(text);
        b.setOnClickListener(v -> {
            try { startActivityForResult(asks, code); }
            catch (android.content.ActivityNotFoundException e) { say(getString(R.string.failed, e.getMessage())); }
        });
        l.addView(b, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        return b;
    }

    private void play() {
        startActivity(new Intent(this, GameActivity.class));
        finish();
    }

    private void say(String s) { said.setText(s); folder.setEnabled(true); zip.setEnabled(true); if (remove != null) remove.setEnabled(true); }

    @Override protected void onActivityResult(int code, int result, Intent data) {
        super.onActivityResult(code, result, data);
        if (result != RESULT_OK || data == null || data.getData() == null) return;
        final Uri uri = data.getData();
        said.setText(R.string.copying);
        folder.setEnabled(false); zip.setEnabled(false); if (remove != null) remove.setEnabled(false);
        new Thread(() -> {
            String s;
            try {
                files.own = 0;
                if (!adding) files.begin();
                if (code == ZIP) fromZip(uri); else fromFolder(uri, DocumentsContract.getTreeDocumentId(uri), 0);
                final String missing = adding ? null : files.end();
                s = adding ? getString(files.own == 0 ? R.string.none : R.string.added, files.own) : missing == null ? null : missing.isEmpty() ? getString(R.string.other) : getString(R.string.missing, missing);
            } catch (Exception e) { s = getString(R.string.failed, e.getMessage()); }
            final String done = s;
            runOnUiThread(() -> { if (isDestroyed()) return; if (done == null) play(); else say(done); });
        }).start();
    }

    private void fromZip(Uri uri) throws IOException {
        try (InputStream in = getContentResolver().openInputStream(uri); ZipInputStream z = new ZipInputStream(in)) {
            for (ZipEntry e; (e = z.getNextEntry()) != null; ) {
                final String known = e.isDirectory() ? null : GameFiles.known(e.getName());
                final String own = e.isDirectory() ? null : GameFiles.own(e.getName());
                if (known != null && !adding) files.add(known, z); else if (own != null) files.addOwn(own, z);
            }
        }
    }

    /** the folder, and those in it, as the files may be one further down */
    private void fromFolder(Uri tree, String id, int depth) throws IOException {
        final ContentResolver r = getContentResolver();
        final String[] what = { DocumentsContract.Document.COLUMN_DOCUMENT_ID, DocumentsContract.Document.COLUMN_DISPLAY_NAME, DocumentsContract.Document.COLUMN_MIME_TYPE };
        try (Cursor c = r.query(DocumentsContract.buildChildDocumentsUriUsingTree(tree, id), what, null, null, null)) {
            while (c != null && c.moveToNext()) {
                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(c.getString(2))) {
                    if (depth < 2) fromFolder(tree, c.getString(0), depth + 1);
                    continue;
                }
                final String known = GameFiles.known(c.getString(1));
                final String own = GameFiles.own(c.getString(1));
                if ((known == null || adding) && own == null) continue;
                try (InputStream in = r.openInputStream(DocumentsContract.buildDocumentUriUsingTree(tree, c.getString(0)))) { if (own != null) files.addOwn(own, in); else files.add(known, in); }
            }
        }
    }
}

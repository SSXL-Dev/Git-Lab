package com.wolfcore.engine;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.text.TextUtils;
import android.view.Gravity;
import android.view.View;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.util.Arrays;
import java.util.Comparator;

/** Built-in folder browser: pick the game data folder without typing a path. Returns "path" in the result. */
public class FolderPickerActivity extends Activity {
    private Ui.Theme t;
    private File cur;
    private LinearLayout list;
    private TextView pathView;
    private LinearLayout notice;

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        t = Ui.theme(this);
        Ui.applyWindow(this, t);
        File start = new File(Prefs.dataDir(this));
        while (start != null && !start.isDirectory()) start = start.getParentFile();
        cur = start != null ? start : Environment.getExternalStorageDirectory();
        build();
    }

    @Override
    protected void onResume() {
        super.onResume();
        refresh();                  // coming back from the "All files access" screen
    }

    private void build() {
        int pad = Ui.dp(this, Ui.GUTTER);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(t.bg);
        root.setPadding(pad, Ui.dp(this, 28), pad, Ui.dp(this, 16));

        // title bar
        LinearLayout bar = new LinearLayout(this);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        FrameLayout back = Ui.iconButton(this, t, R.drawable.ic_back, 44);
        back.setOnClickListener(v -> finish());
        bar.addView(back, new LinearLayout.LayoutParams(Ui.dp(this, 44), Ui.dp(this, 44)));
        LinearLayout tt = new LinearLayout(this);
        tt.setOrientation(LinearLayout.VERTICAL);
        tt.setPadding(Ui.dp(this, 14), 0, 0, 0);
        tt.addView(Ui.text(this, "Game data folder", 22, t.text, true));
        tt.addView(Ui.text(this, "The folder that contains main", 12, t.sub, false));
        bar.addView(tt);
        root.addView(bar);

        // shortcuts
        HorizontalScrollView hs = new HorizontalScrollView(this);
        hs.setHorizontalScrollBarEnabled(false);
        LinearLayout chips = new LinearLayout(this);
        File sd = Environment.getExternalStorageDirectory();
        addChip(chips, "Internal storage", sd);
        addChip(chips, "Download", new File(sd, "Download"));
        addChip(chips, "Documents", new File(sd, "Documents"));
        addChip(chips, ".RTCW", new File(Prefs.DEFAULT_DATA));
        hs.addView(chips);
        LinearLayout.LayoutParams hp = new LinearLayout.LayoutParams(-1, -2);
        hp.topMargin = Ui.dp(this, 16);
        root.addView(hs, hp);

        // current path
        pathView = Ui.text(this, "", 12, t.sub, false);
        pathView.setTypeface(Typeface.MONOSPACE);
        pathView.setSingleLine(true);
        pathView.setEllipsize(TextUtils.TruncateAt.START);
        pathView.setPadding(Ui.dp(this, 14), Ui.dp(this, 10), Ui.dp(this, 14), Ui.dp(this, 10));
        pathView.setBackground(Ui.round(this, t.field, Ui.R_CHIP));
        LinearLayout.LayoutParams pp = new LinearLayout.LayoutParams(-1, -2);
        pp.topMargin = Ui.dp(this, 12);
        root.addView(pathView, pp);

        // missing permission notice
        notice = new LinearLayout(this);
        notice.setOrientation(LinearLayout.VERTICAL);
        notice.setPadding(Ui.dp(this, 14), Ui.dp(this, 12), Ui.dp(this, 14), Ui.dp(this, 12));
        notice.setBackground(Ui.glass(this, t, Ui.R_FIELD));
        notice.addView(Ui.text(this, "To browse folders the app needs \"All files access\".", 13, t.text, false));
        TextView grant = Ui.text(this, "Grant access", 14, t.on, true);
        grant.setGravity(Gravity.CENTER);
        grant.setBackground(Ui.round(this, t.strong, Ui.R_BTN));
        grant.setOnClickListener(v -> requestAccess());
        LinearLayout.LayoutParams gp = new LinearLayout.LayoutParams(-1, Ui.dp(this, 40));
        gp.topMargin = Ui.dp(this, 10);
        notice.addView(grant, gp);
        LinearLayout.LayoutParams np = new LinearLayout.LayoutParams(-1, -2);
        np.topMargin = Ui.dp(this, 10);
        root.addView(notice, np);

        // folder list
        list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        ScrollView sv = new ScrollView(this);
        sv.setVerticalScrollBarEnabled(false);
        sv.addView(list);
        LinearLayout.LayoutParams sp = new LinearLayout.LayoutParams(-1, 0, 1);
        sp.topMargin = Ui.dp(this, 10);
        root.addView(sv, sp);

        // actions
        LinearLayout actions = new LinearLayout(this);
        actions.setGravity(Gravity.CENTER_VERTICAL);
        TextView nf = Ui.text(this, "New folder", 15, t.acc, true);
        nf.setGravity(Gravity.CENTER);
        nf.setBackground(Ui.glass(this, t, Ui.R_CARD));
        nf.setOnClickListener(v -> newFolder());
        actions.addView(nf, new LinearLayout.LayoutParams(0, Ui.dp(this, 48), 1));
        TextView use = Ui.text(this, "Use this folder", 15, t.on, true);
        use.setGravity(Gravity.CENTER);
        use.setBackground(Ui.round(this, t.strong, Ui.R_BTN));
        use.setOnClickListener(v -> choose());
        LinearLayout.LayoutParams up = new LinearLayout.LayoutParams(0, Ui.dp(this, 48), 1.3f);
        up.leftMargin = Ui.dp(this, 10);
        actions.addView(use, up);
        LinearLayout.LayoutParams ap = new LinearLayout.LayoutParams(-1, -2);
        ap.topMargin = Ui.dp(this, 12);
        root.addView(actions, ap);

        setContentView(root);
        refresh();
    }

    private void addChip(LinearLayout row, String label, final File target) {
        TextView c = Ui.text(this, label, 13, t.text, true);
        c.setPadding(Ui.dp(this, 14), Ui.dp(this, 8), Ui.dp(this, 14), Ui.dp(this, 8));
        c.setBackground(Ui.glass(this, t, Ui.R_CARD));
        c.setOnClickListener(v -> {
            if (!target.isDirectory() && !target.mkdirs()) return;
            cur = target;
            refresh();
        });
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-2, -2);
        lp.rightMargin = Ui.dp(this, 8);
        row.addView(c, lp);
    }

    private void refresh() {
        if (list == null) return;
        pathView.setText(cur.getAbsolutePath());
        boolean access = GameFiles.hasStorageAccess(this);
        notice.setVisibility(access ? View.GONE : View.VISIBLE);
        list.removeAllViews();

        File parent = cur.getParentFile();
        if (parent != null && parent.canRead() && !cur.getAbsolutePath().equals("/storage"))
            list.addView(row("..", "Up", false, parent));

        File[] dirs = cur.listFiles(f -> f.isDirectory());
        if (dirs == null || dirs.length == 0) {
            TextView e = Ui.text(this, access ? "No folders here" : "", 13, t.sub, false);
            e.setPadding(Ui.dp(this, 6), Ui.dp(this, 16), 0, 0);
            list.addView(e);
            return;
        }
        Arrays.sort(dirs, new Comparator<File>() {
            @Override public int compare(File a, File b) { return a.getName().compareToIgnoreCase(b.getName()); }
        });
        for (File d : dirs) list.addView(row(d.getName(), null, hasGame(d), d));
    }

    /** A folder that holds Main/pak0.pk3 (or is that Main itself). */
    private static boolean hasGame(File d) {
        return new File(d, "Main/pak0.pk3").exists() || new File(d, "main/pak0.pk3").exists();
    }

    private View row(String name, String hint, boolean game, final File target) {
        LinearLayout r = new LinearLayout(this);
        r.setGravity(Gravity.CENTER_VERTICAL);
        r.setPadding(Ui.dp(this, 12), Ui.dp(this, 12), Ui.dp(this, 12), Ui.dp(this, 12));
        r.setBackground(Ui.glass(this, t, Ui.R_FIELD));
        r.addView(Ui.icon(this, name.equals("..") ? R.drawable.ic_back : R.drawable.ic_folder, t.acc, 22));
        TextView n = Ui.text(this, name, 15, t.text, false);
        n.setSingleLine(true);
        n.setEllipsize(TextUtils.TruncateAt.MIDDLE);
        n.setPadding(Ui.dp(this, 12), 0, Ui.dp(this, 8), 0);
        r.addView(n, new LinearLayout.LayoutParams(0, -2, 1));
        if (game) {
            TextView g = Ui.text(this, "● Game files", 11, t.ok, true);
            g.setPadding(Ui.dp(this, 8), Ui.dp(this, 2), Ui.dp(this, 8), Ui.dp(this, 2));
            g.setBackground(Ui.round(this, t.field, Ui.R_CHIP));
            r.addView(g);
        } else if (hint != null) {
            r.addView(Ui.text(this, hint, 11, t.sub, false));
        }
        r.setOnClickListener(v -> { cur = target; refresh(); });
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.bottomMargin = Ui.dp(this, 8);
        r.setLayoutParams(lp);
        return r;
    }

    private void choose() {
        File pick = cur;
        // the Main folder itself was opened: the data folder is the one above it
        if (pick.getName().equalsIgnoreCase("main") && new File(pick, "pak0.pk3").exists() && pick.getParentFile() != null)
            pick = pick.getParentFile();
        setResult(RESULT_OK, new Intent().putExtra("path", pick.getAbsolutePath()));
        finish();
    }

    private void newFolder() {
        final EditText e = new EditText(this);
        e.setHint("Folder name");
        new Dlg(this).setTitle("New folder").setView(e)
            .setPositiveButton("Create", (d, w) -> {
                String s = e.getText().toString().trim().replace("/", "");
                if (s.isEmpty()) return;
                File f = new File(cur, s);
                if (f.isDirectory() || f.mkdirs()) { cur = f; refresh(); }
                else android.widget.Toast.makeText(this, "Could not create the folder", android.widget.Toast.LENGTH_SHORT).show();
            })
            .setNegativeButton("Cancel", null).show();
    }

    private void requestAccess() {
        try {
            startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                    Uri.parse("package:" + getPackageName())));
        } catch (Exception e) {
            try { startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION)); }
            catch (Exception ignored) { }
        }
    }

    @Override
    public void onBackPressed() {
        File p = cur.getParentFile();
        if (p != null && p.canRead() && !cur.getAbsolutePath().equals(Environment.getExternalStorageDirectory().getAbsolutePath())) {
            cur = p;
            refresh();
        } else {
            super.onBackPressed();
        }
    }
}

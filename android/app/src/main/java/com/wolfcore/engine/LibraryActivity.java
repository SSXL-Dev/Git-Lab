package com.wolfcore.engine;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.Settings;
import android.view.Gravity;
import android.view.View;
import android.view.ViewOutlineProvider;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/** Home screen: the game card with a Play button. */
public class LibraryActivity extends Activity {

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        LogCapture.dump(this, excerpt -> runOnUiThread(() -> showCrash(excerpt)));
        build();
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
    }

    @Override
    protected void onActivityResult(int req, int res, Intent data) {
        super.onActivityResult(req, res, data);
        if (req == 7 && res == RESULT_OK && data != null && data.getStringExtra("path") != null) {
            Prefs.setDataDir(this, data.getStringExtra("path"));
            build();
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        build();                 // accent color may have changed in Settings
    }

    private void showCrash(final String text) {
        if (isFinishing()) return;
        new Dlg(this)
            .setTitle("The last run crashed")
            .setMessage(text)
            .setPositiveButton("Copy", (d, w) -> {
                android.content.ClipboardManager cm =
                        (android.content.ClipboardManager) getSystemService(CLIPBOARD_SERVICE);
                cm.setPrimaryClip(android.content.ClipData.newPlainText("crash", text));
            })
            .setNegativeButton("Close", null)
            .show();
    }

    private void build() {
        try {
            doBuild();
        } catch (Throwable t) {
            TextView tv = new TextView(this);
            tv.setTextColor(Color.WHITE);
            tv.setBackgroundColor(Color.BLACK);
            tv.setTextIsSelectable(true);
            tv.setPadding(40, 80, 40, 40);
            tv.setText(android.util.Log.getStackTraceString(t));
            setContentView(tv);
        }
    }

    private void doBuild() {
        final Ui.Theme t = Ui.theme(this);
        Ui.applyWindow(this, t);
        int pad = Ui.dp(this, 18);

        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(t.bg);

        root.addView(Ui.glowView(this, t), new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, Ui.dp(this, 460)));

        LinearLayout col = new LinearLayout(this);
        col.setOrientation(LinearLayout.VERTICAL);
        col.setPadding(pad, Ui.dp(this, 34), pad, Ui.dp(this, 112));

        // ---- header: logo, title and the Appearance button
        LinearLayout head = new LinearLayout(this);
        head.setGravity(Gravity.CENTER_VERTICAL);
        ImageView logo = new ImageView(this);
        logo.setImageResource(R.drawable.game_icon);
        logo.setScaleType(ImageView.ScaleType.CENTER_CROP);
        logo.setBackground(Ui.round(this, t.field, 14));
        logo.setClipToOutline(true);
        logo.setOutlineProvider(ViewOutlineProvider.BACKGROUND);
        head.addView(logo, new LinearLayout.LayoutParams(Ui.dp(this, 44), Ui.dp(this, 44)));

        LinearLayout titles = new LinearLayout(this);
        titles.setOrientation(LinearLayout.VERTICAL);
        titles.setPadding(Ui.dp(this, 12), 0, Ui.dp(this, 8), 0);
        TextView title = Ui.text(this, "WolfCore Engine", 22, t.text, false);
        title.setTypeface(Typeface.SERIF);
        title.setSingleLine(true);
        titles.addView(title);
        TextView sub = Ui.text(this, "Return to Castle Wolfenstein", 12, t.sub, false);
        sub.setSingleLine(true);
        titles.addView(sub);
        head.addView(titles, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
        android.widget.FrameLayout look = Ui.iconButton(this, t, R.drawable.ic_palette, 44);
        look.setOnClickListener(v -> startActivity(new Intent(this, AppearanceActivity.class)));
        head.addView(look, new LinearLayout.LayoutParams(Ui.dp(this, 44), Ui.dp(this, 44)));

        col.addView(head);

        // ---- game data folder card
        boolean ok = GameFiles.hasBaseData(this);
        LinearLayout folder = new LinearLayout(this);
        folder.setGravity(Gravity.CENTER_VERTICAL);
        folder.setPadding(Ui.dp(this, 14), Ui.dp(this, 12), Ui.dp(this, 14), Ui.dp(this, 12));
        folder.setBackground(Ui.glass(this, t, 22));
        android.widget.FrameLayout tile = Ui.iconButton(this, t, R.drawable.ic_folder, 44);
        tile.setBackground(Ui.round(this, t.field, 14));
        folder.addView(tile, new LinearLayout.LayoutParams(Ui.dp(this, 44), Ui.dp(this, 44)));
        LinearLayout ft = new LinearLayout(this);
        ft.setOrientation(LinearLayout.VERTICAL);
        ft.setPadding(Ui.dp(this, 12), 0, Ui.dp(this, 8), 0);
        ft.addView(Ui.text(this, "Game data folder", 15, t.text, true));
        TextView path = Ui.text(this, Prefs.dataDir(this), 12, t.sub, false);
        path.setSingleLine(true);
        path.setEllipsize(android.text.TextUtils.TruncateAt.MIDDLE);
        ft.addView(path);
        folder.addView(ft, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
        TextView state = Ui.text(this, ok ? "Ready" : "Missing", 12, ok ? t.ok : 0xFFF87171, true);
        state.setPadding(Ui.dp(this, 10), Ui.dp(this, 4), Ui.dp(this, 10), Ui.dp(this, 4));
        state.setBackground(Ui.round(this, t.field, 12));
        folder.addView(state);
        folder.setOnClickListener(v -> startActivityForResult(new Intent(this, FolderPickerActivity.class), 7));
        LinearLayout.LayoutParams fp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        fp.topMargin = Ui.dp(this, 16);
        col.addView(folder, fp);

        // ---- one card per game: own engine, own settings, own buttons
        TextView games = Ui.text(this, "GAMES", 11, t.sub, true);
        games.setLetterSpacing(0.12f);
        games.setPadding(Ui.dp(this, 4), Ui.dp(this, 18), 0, 0);
        col.addView(games);
        addGame(col, t, "Single Player", "RTCW campaign", R.drawable.game_icon_sp, "sp", 0xFF4ADE80);
        addGame(col, t, "Multiplayer", "RTCW online", R.drawable.game_icon_mp, "mp", 0xFFF87171);
        addGame(col, t, "Co-op", "RTCW Coop \u00B7 coopmain", R.drawable.game_icon_coop, "coopmain", 0xFF60A5FA);

        ScrollView sv = new ScrollView(this);

        sv.setVerticalScrollBarEnabled(false);
        sv.setFillViewport(true);
        sv.addView(col);
        root.addView(sv, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));

        NavBar.attach(this, root, t, NavBar.GAMES);

        setContentView(root);
    }

    private void addGame(LinearLayout col, final Ui.Theme t, String title, String sub, int iconRes, final String game, int tint) {
        LinearLayout card = new LinearLayout(this);
        card.setGravity(Gravity.CENTER_VERTICAL);
        card.setPadding(Ui.dp(this, 12), Ui.dp(this, 12), Ui.dp(this, 12), Ui.dp(this, 12));
        GradientDrawable bg = Ui.glass(this, t, 22);
        bg.setStroke(Ui.dp(this, 1), (tint & 0x00FFFFFF) | 0x55000000);     // a thin outline in the game's color
        card.setBackground(bg);

        ImageView art = new ImageView(this);
        art.setImageResource(iconRes);
        art.setScaleType(ImageView.ScaleType.CENTER_CROP);
        art.setBackground(Ui.round(this, t.field, 16));
        art.setClipToOutline(true);
        art.setOutlineProvider(ViewOutlineProvider.BACKGROUND);
        card.addView(art, new LinearLayout.LayoutParams(Ui.dp(this, 76), Ui.dp(this, 76)));

        LinearLayout info = new LinearLayout(this);
        info.setOrientation(LinearLayout.VERTICAL);
        info.setPadding(Ui.dp(this, 12), 0, 0, 0);

        TextView name = Ui.text(this, title, 17, t.text, true);
        name.setSingleLine(true);
        info.addView(name);

        // subtitle and state on one line
        LinearLayout line = new LinearLayout(this);
        line.setGravity(Gravity.CENTER_VERTICAL);
        TextView st = Ui.text(this, sub, 11, t.sub, false);
        st.setSingleLine(true);
        st.setEllipsize(android.text.TextUtils.TruncateAt.END);
        line.addView(st, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
        String missing = GameFiles.hasBaseData(this) ? GameFiles.missingPaks(this, game) : "game folder";
        boolean ready = missing.isEmpty();
        TextView chip = Ui.text(this, ready ? "\u25CF Ready" : "Needs " + missing, 10, ready ? t.ok : 0xFFF87171, true);
        chip.setSingleLine(true);
        chip.setEllipsize(android.text.TextUtils.TruncateAt.END);
        chip.setMaxWidth(Ui.dp(this, 96));
        chip.setPadding(Ui.dp(this, 8), Ui.dp(this, 2), Ui.dp(this, 8), Ui.dp(this, 2));
        chip.setBackground(Ui.round(this, t.field, 9));
        LinearLayout.LayoutParams cl = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        cl.leftMargin = Ui.dp(this, 6);
        line.addView(chip, cl);
        info.addView(line, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));

        // settings + Play
        LinearLayout row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER_VERTICAL);
        android.widget.FrameLayout set = Ui.iconButton(this, t, R.drawable.ic_sliders, 40);
        set.setOnClickListener(v -> startActivity(new Intent(this, GameSettingsActivity.class).putExtra("game", game)));
        row.addView(set, new LinearLayout.LayoutParams(Ui.dp(this, 40), Ui.dp(this, 40)));
        LinearLayout play = new LinearLayout(this);
        play.setGravity(Gravity.CENTER);
        play.setBackground(Ui.round(this, t.acc, 20));
        play.setClickable(true);
        play.addView(Ui.icon(this, R.drawable.ic_play, t.on, 16));
        TextView pl = Ui.text(this, "Play", 15, t.on, true);
        pl.setPadding(Ui.dp(this, 6), 0, 0, 0);
        play.addView(pl);
        play.setOnClickListener(v -> play(game));
        LinearLayout.LayoutParams plp = new LinearLayout.LayoutParams(0, Ui.dp(this, 40), 1);
        plp.leftMargin = Ui.dp(this, 8);
        row.addView(play, plp);
        LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        rlp.topMargin = Ui.dp(this, 8);
        info.addView(row, rlp);

        card.addView(info, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));

        LinearLayout.LayoutParams clp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        clp.topMargin = Ui.dp(this, 10);
        col.addView(card, clp);
    }

    private void play(String game) {
        if (!GameFiles.hasStorageAccess(this)) {
            requestStorage();
            return;
        }
        if (!GameFiles.hasBaseData(this)) {
            new Dlg(this)
                .setTitle("Game files not found")
                .setMessage("Copy the .pk3 files of your own RTCW (pak0.pk3 and the others) to:\n\n"
                        + Prefs.dataDir(this) + "/Main\n\n"
                        + "You can change the folder in Settings, Game data location.")
                .setPositiveButton("Settings", (d, w) -> startActivity(new Intent(this, SettingsActivity.class)))
                .setNegativeButton("Close", null)
                .show();
            return;
        }
        String missing = GameFiles.missingPaks(this, game);
        if (!missing.isEmpty()) {
            new Dlg(this)
                .setTitle("Missing game files")
                .setMessage((game.equals("sp") ? "Single player needs the RTCW campaign files (sp_pak1.pk3) in:" : "The engine needs the RTCW 1.41 point release files in:")+"\n\n"
                        + Prefs.dataDir(this) + "/Main\n\nMissing: " + missing)
                .setPositiveButton("OK", null)
                .show();
            return;
        }
        if ("coopmain".equals(game) && !GameFiles.installCoopPak(this)) {
            new Dlg(this)
                .setTitle("Could not install the co-op files")
                .setMessage("The app could not write sp_pak_coop1.pk3 to:\n\n"
                        + Prefs.dataDir(this) + "/coopmain\n\nCheck the storage permission.")
                .setPositiveButton("OK", null)
                .show();
            return;
        }
        startActivity(new Intent(this, MainActivity.class).putExtra("game", game));
    }

    private void requestStorage() {
        if (Build.VERSION.SDK_INT >= 30) {
            new Dlg(this)
                .setTitle("Storage access")
                .setMessage("The game files are read from a folder on your phone. Allow \"All files access\" for WolfCore Engine on the next screen.")
                .setPositiveButton("Continue", (d, w) -> {
                    try {
                        startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                                Uri.parse("package:" + getPackageName())));
                    } catch (Exception e) {
                        startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
                    }
                })
                .setNegativeButton("Cancel", null)
                .show();
        } else {
            requestPermissions(new String[]{android.Manifest.permission.WRITE_EXTERNAL_STORAGE,
                    android.Manifest.permission.READ_EXTERNAL_STORAGE}, 1);
        }
    }
}

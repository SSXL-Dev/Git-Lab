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
        int pad = Ui.dp(this, Ui.GUTTER);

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
        logo.setBackground(Ui.round(this, t.field, Ui.R_FIELD));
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
        folder.setBackground(Ui.glass(this, t, Ui.R_CARD));
        android.widget.FrameLayout tile = Ui.iconButton(this, t, R.drawable.ic_folder, 44);
        tile.setBackground(Ui.round(this, t.field, Ui.R_FIELD));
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
        state.setBackground(Ui.round(this, t.field, Ui.R_CHIP));
        folder.addView(state);
        folder.setOnClickListener(v -> startActivityForResult(new Intent(this, FolderPickerActivity.class), 7));
        LinearLayout.LayoutParams fp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        fp.topMargin = Ui.dp(this, 16);
        col.addView(folder, fp);

        // ---- protocol notice
        LinearLayout note = new LinearLayout(this);
        note.setOrientation(LinearLayout.VERTICAL);
        note.setPadding(Ui.dp(this, 14), Ui.dp(this, 12), Ui.dp(this, 14), Ui.dp(this, 12));
        GradientDrawable nbg = Ui.glass(this, t, Ui.R_CARD);
        nbg.setStroke(Ui.dp(this, 1), (t.acc & 0x00FFFFFF) | 0x66000000);
        note.setBackground(nbg);
        note.addView(Ui.text(this, "Network protocol", 14, t.acc, true));
        TextView nt = Ui.text(this, "This version uses a newer protocol than rtcwcoop 1.0.2 and the other official releases, so it cannot play with them. "
                + "To play together across Android, Linux and Windows, everyone needs WolfCore Engine.", 12, t.sub, false);
        nt.setPadding(0, Ui.dp(this, 3), 0, 0);
        note.addView(nt);
        LinearLayout.LayoutParams np0 = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        np0.topMargin = Ui.dp(this, 12);
        col.addView(note, np0);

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

        if (!accessSkipped && !GameFiles.hasStorageAccess(this)) addAccessCard(root, t);

        setContentView(root);
    }

    /** True once the person chose "Not now" (until the app is started again). Play still asks when it is needed. */
    private static boolean accessSkipped;

    /**
     * First screen of the app until the files access is granted: says why it is needed and sends the person to the
     * system screen. It closes by itself when they come back with the access given.
     */
    private void addAccessCard(FrameLayout root, final Ui.Theme t) {
        final FrameLayout veil = new FrameLayout(this);
        veil.setBackgroundColor((t.bg & 0x00FFFFFF) | 0xF2000000);
        veil.setClickable(true);                      // nothing underneath can be touched

        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setGravity(Gravity.CENTER_HORIZONTAL);
        int p = Ui.dp(this, 22);
        card.setPadding(p, Ui.dp(this, 26), p, Ui.dp(this, 20));
        card.setBackground(Ui.glass(this, t, Ui.R_SHEET));

        // the folder icon in a soft accent disc
        FrameLayout disc = new FrameLayout(this);
        disc.setBackground(Ui.round(this, (t.acc & 0x00FFFFFF) | 0x2E000000, 36));
        disc.addView(Ui.icon(this, R.drawable.ic_folder, t.acc, 36),
                new FrameLayout.LayoutParams(Ui.dp(this, 36), Ui.dp(this, 36), Gravity.CENTER));
        card.addView(disc, new LinearLayout.LayoutParams(Ui.dp(this, 72), Ui.dp(this, 72)));

        TextView title = Ui.text(this, "Allow access to files", 22, t.text, true);
        title.setGravity(Gravity.CENTER);
        LinearLayout.LayoutParams tp = new LinearLayout.LayoutParams(-2, -2);
        tp.topMargin = Ui.dp(this, 18);
        card.addView(title, tp);

        TextView why = Ui.text(this, "WolfCore Engine does not contain the game. It reads your own RTCW files from a folder on your phone, and Android needs your permission for that.", 14, t.sub, false);
        why.setGravity(Gravity.CENTER);
        LinearLayout.LayoutParams wp = new LinearLayout.LayoutParams(-1, -2);
        wp.topMargin = Ui.dp(this, 10);
        card.addView(why, wp);

        String[][] points = {
            {"Reads", "pak0.pk3 and the other game files"},
            {"Saves", "your settings, buttons and engine.log in .RTCW"},
            {"Stays", "on your phone, nothing is uploaded"},
        };
        LinearLayout list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        for (String[] pt : points) {
            LinearLayout row = new LinearLayout(this);
            row.setGravity(Gravity.CENTER_VERTICAL);
            row.setPadding(Ui.dp(this, 14), Ui.dp(this, 10), Ui.dp(this, 14), Ui.dp(this, 10));
            row.setBackground(Ui.round(this, t.field, Ui.R_FIELD));
            TextView k = Ui.text(this, pt[0], 13, t.acc, true);
            row.addView(k, new LinearLayout.LayoutParams(Ui.dp(this, 56), -2));
            TextView v = Ui.text(this, pt[1], 13, t.text, false);
            row.addView(v, new LinearLayout.LayoutParams(0, -2, 1));
            LinearLayout.LayoutParams rp = new LinearLayout.LayoutParams(-1, -2);
            rp.topMargin = Ui.dp(this, 8);
            list.addView(row, rp);
        }
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.topMargin = Ui.dp(this, 14);
        card.addView(list, lp);

        TextView grant = Ui.text(this, "Grant access", 16, t.on, true);
        grant.setGravity(Gravity.CENTER);
        grant.setBackground(Ui.round(this, t.acc, Ui.R_BTN));
        grant.setClickable(true);
        grant.setOnClickListener(v -> openAccessSettings());
        LinearLayout.LayoutParams gp = new LinearLayout.LayoutParams(-1, Ui.dp(this, 52));
        gp.topMargin = Ui.dp(this, 20);
        card.addView(grant, gp);

        TextView later = Ui.text(this, "Not now", 14, t.sub, true);
        later.setGravity(Gravity.CENTER);
        later.setClickable(true);
        later.setPadding(0, Ui.dp(this, 14), 0, Ui.dp(this, 6));
        later.setOnClickListener(v -> {
            accessSkipped = true;
            veil.animate().alpha(0f).setDuration(180).withEndAction(() -> ((FrameLayout) veil.getParent()).removeView(veil)).start();
        });
        card.addView(later, new LinearLayout.LayoutParams(-1, -2));

        FrameLayout.LayoutParams cp = new FrameLayout.LayoutParams(-1, -2, Gravity.CENTER);
        int side = Ui.dp(this, 24);
        cp.leftMargin = side; cp.rightMargin = side;
        ScrollView sv = new ScrollView(this);
        sv.setVerticalScrollBarEnabled(false);
        sv.setFillViewport(true);
        FrameLayout holder = new FrameLayout(this);
        holder.addView(card, cp);
        sv.addView(holder, new FrameLayout.LayoutParams(-1, -1));
        veil.addView(sv, new FrameLayout.LayoutParams(-1, -1));
        root.addView(veil, new FrameLayout.LayoutParams(-1, -1));

        // the card rises in
        card.setAlpha(0f);
        card.setTranslationY(Ui.dp(this, 24));
        card.animate().alpha(1f).translationY(0f).setStartDelay(80).setDuration(300)
            .setInterpolator(new android.view.animation.DecelerateInterpolator(1.6f)).start();
    }

    @Override
    public void onRequestPermissionsResult(int req, String[] perms, int[] results) {
        super.onRequestPermissionsResult(req, perms, results);
        build();
    }

    /** One game card, the same design as the Linux launcher: a stripe in the game's color, the art, the name, the state and Play. */
    private void addGame(LinearLayout col, final Ui.Theme t, String title, String sub, int iconRes, final String game, int tint) {
        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.VERTICAL);
        GradientDrawable bg = Ui.glass(this, t, Ui.R_CARD);
        bg.setStroke(Ui.dp(this, 1), t.line);
        card.setBackground(bg);
        card.setClipToOutline(true);                          // the stripe follows the rounded corners
        card.setOutlineProvider(ViewOutlineProvider.BACKGROUND);

        View stripe = new View(this);
        stripe.setBackgroundColor(tint | 0xFF000000);
        card.addView(stripe, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, Ui.dp(this, 4)));

        LinearLayout inner = new LinearLayout(this);
        inner.setOrientation(LinearLayout.VERTICAL);
        inner.setGravity(Gravity.CENTER_HORIZONTAL);
        inner.setPadding(Ui.dp(this, 16), Ui.dp(this, 16), Ui.dp(this, 16), Ui.dp(this, 16));
        card.addView(inner, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));

        ImageView art = new ImageView(this);
        art.setImageResource(iconRes);
        art.setScaleType(ImageView.ScaleType.CENTER_CROP);
        art.setBackground(Ui.round(this, t.field, Ui.R_FIELD));
        art.setClipToOutline(true);
        art.setOutlineProvider(ViewOutlineProvider.BACKGROUND);
        inner.addView(art, new LinearLayout.LayoutParams(Ui.dp(this, 112), Ui.dp(this, 112)));

        TextView name = Ui.text(this, title, 18, t.text, true);
        name.setGravity(Gravity.CENTER);
        name.setSingleLine(true);
        LinearLayout.LayoutParams np = new LinearLayout.LayoutParams(-2, -2);
        np.topMargin = Ui.dp(this, 10);
        inner.addView(name, np);

        TextView st = Ui.text(this, sub, 12, t.sub, false);
        st.setGravity(Gravity.CENTER);
        st.setSingleLine(true);
        inner.addView(st);

        String missing = GameFiles.hasBaseData(this) ? GameFiles.missingPaks(this, game) : "game folder";
        boolean ready = missing.isEmpty();
        TextView chip = Ui.text(this, ready ? "READY" : "NEEDS " + missing.toUpperCase(java.util.Locale.ROOT), 11, ready ? t.acc : 0xFFF87171, true);
        chip.setGravity(Gravity.CENTER);
        chip.setSingleLine(true);
        chip.setEllipsize(android.text.TextUtils.TruncateAt.END);
        LinearLayout.LayoutParams cp = new LinearLayout.LayoutParams(-2, -2);
        cp.topMargin = Ui.dp(this, 8);
        inner.addView(chip, cp);

        // game settings + Play
        LinearLayout row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER_VERTICAL);
        android.widget.FrameLayout set = Ui.iconButton(this, t, R.drawable.ic_sliders, 44);
        set.setOnClickListener(v -> startActivity(new Intent(this, GameSettingsActivity.class).putExtra("game", game)));
        row.addView(set, new LinearLayout.LayoutParams(Ui.dp(this, 44), Ui.dp(this, 44)));
        LinearLayout play = new LinearLayout(this);
        play.setGravity(Gravity.CENTER);
        play.setBackground(Ui.round(this, t.acc, Ui.R_BTN));
        play.setClickable(true);
        play.addView(Ui.icon(this, R.drawable.ic_play, t.on, 16));
        TextView pl = Ui.text(this, "Play", 15, t.on, true);
        pl.setPadding(Ui.dp(this, 6), 0, 0, 0);
        play.addView(pl);
        play.setOnClickListener(v -> play(game));
        LinearLayout.LayoutParams plp = new LinearLayout.LayoutParams(0, Ui.dp(this, 44), 1);
        plp.leftMargin = Ui.dp(this, 10);
        row.addView(play, plp);
        LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        rlp.topMargin = Ui.dp(this, 14);
        inner.addView(row, rlp);

        LinearLayout.LayoutParams clp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        clp.topMargin = Ui.dp(this, 14);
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

    /** Asks for the access: straight to the system screen (the card above already explained why) or the runtime dialog. */
    private void openAccessSettings() {
        if (Build.VERSION.SDK_INT >= 30) {
            try {
                startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                        Uri.parse("package:" + getPackageName())));
            } catch (Exception e) {
                startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
            }
        } else {
            requestPermissions(new String[]{android.Manifest.permission.WRITE_EXTERNAL_STORAGE,
                    android.Manifest.permission.READ_EXTERNAL_STORAGE}, 1);
        }
    }

    /** Used when Play is pressed without the access: says why first, then opens the system screen. */
    private void requestStorage() {
        if (Build.VERSION.SDK_INT >= 30) {
            new Dlg(this)
                .setTitle("Storage access")
                .setMessage("The game files are read from a folder on your phone. Allow \"All files access\" for WolfCore Engine on the next screen.")
                .setPositiveButton("Continue", (d, w) -> openAccessSettings())
                .setNegativeButton("Cancel", null)
                .show();
        } else {
            openAccessSettings();
        }
    }
}

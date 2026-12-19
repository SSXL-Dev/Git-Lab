package com.wolfcore.engine;

import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.io.RandomAccessFile;

/** Settings: Appearance, Game Data, Launch, Support. */
public class SettingsActivity extends Activity {

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        build();
    }

    private void build() {
        final Ui.Theme th = Ui.theme(this);
        Ui.applyWindow(this, th);
        final int accent = th.acc;
        int pad = Ui.dp(this, Ui.GUTTER);

        LinearLayout list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        list.setPadding(pad, Ui.dp(this, 28), pad, Ui.dp(this, 112));

        LinearLayout bar = new LinearLayout(this);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        TextView ttl = Ui.text(this, "Settings", 24, th.text, true);
        ttl.setPadding(Ui.dp(this, 4), 0, 0, 0);
        bar.addView(ttl);
        list.addView(bar);
        TextView subt = Ui.text(this, "Controls, game data and the look of the app", 13, th.sub, false);
        subt.setPadding(Ui.dp(this, 4), Ui.dp(this, 2), 0, 0);
        list.addView(subt);

        // ---- Touch controls
        section(list, "TOUCH CONTROLS");
        list.addView(Ui.card(this, "Button opacity", Prefs.touchOpacity(this) + " %", v ->
            Ui.slider(this, "Button opacity", 15, 100, Prefs.touchOpacity(this), " %", n -> Prefs.setTouchOpacity(this, n))));
        list.addView(Ui.toggleCard(this, "Vibration", "A short tick when you press a button", Prefs.haptics(this),
            (cb, on) -> Prefs.setHaptics(this, on)));
        list.addView(Ui.card(this, "Move control", Prefs.MOVE_NAMES[Prefs.moveType(this)], v ->
            new Dlg(this).setTitle("Move control")
                .setItems(Prefs.MOVE_NAMES, (d, i) -> { Prefs.setMoveType(this, i); recreate(); }).show()));
        list.addView(Ui.card(this, "Look control", Prefs.LOOK_NAMES[Prefs.lookType(this)], v ->
            new Dlg(this).setTitle("Look control")
                .setItems(Prefs.LOOK_NAMES, (d, i) -> { Prefs.setLookType(this, i); recreate(); }).show()));
        list.addView(Ui.toggleCard(this, "Invert look (Y axis)", null,
            Prefs.invertY(this), (cb, on) -> Prefs.setInvertY(this, on)));

        // ---- Game Data
        section(list, "GAME DATA");
        String state = GameFiles.hasBaseData(this) ? "Game files found" : "Game files not found";
        list.addView(Ui.card(this, "Game data location",
            Prefs.dataDir(this) + "\n" + state + " (put the .pk3 files in the Main folder)", v ->
                startActivityForResult(new Intent(this, FolderPickerActivity.class), 7)));
        list.addView(Ui.card(this, "Use the default folder", Prefs.DEFAULT_DATA, v -> {
            Prefs.setDataDir(this, Prefs.DEFAULT_DATA);
            recreate();
        }));

        // ---- Appearance (the same choices as the Linux launcher: mode and accent colour)
        section(list, "APPEARANCE");
        appearance(list, th);
        list.addView(Ui.card(this, "Background and more", "Glow behind the home screen and every look option", v ->
            startActivity(new Intent(this, AppearanceActivity.class))));

        // ---- Support
        section(list, "SUPPORT");
        list.addView(Ui.card(this, "Crash logs", "One engine.log, saved next to Main (the .RTCW folder)", v -> showLog()));
        list.addView(Ui.card(this, "Reset game config",
            "Use this if the game shows a black screen. Deletes the saved engine settings, keeps your saves and app settings.", v ->
            new Dlg(this).setTitle("Reset game config?")
                .setMessage("The engine's saved settings are deleted and recreated on the next start. Saves are kept.")
                .setPositiveButton("Reset", (d, w) -> {
                    int n = GameFiles.resetEngineConfig(this);
                    Toast.makeText(this, n + " files removed", Toast.LENGTH_SHORT).show();
                })
                .setNegativeButton("Cancel", null).show()));
        list.addView(Ui.card(this, "Project Page", "Source code, releases and bug reports on GitHub", v ->
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse("https://github.com/SSXL-Dev/WolfCore-Engine")))));
        list.addView(Ui.card(this, "WolfCore Engine " + BuildConfig.VERSION_NAME, "Developed by SSXL-Dev", v ->
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse("https://github.com/SSXL-Dev")))));

        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(th.bg);
        root.addView(Ui.glowView(this, th), new FrameLayout.LayoutParams(-1, Ui.dp(this, 460)));
        ScrollView sv = new ScrollView(this);
        sv.setVerticalScrollBarEnabled(false);
        sv.addView(list);
        root.addView(sv, new FrameLayout.LayoutParams(-1, -1));
        NavBar.attach(this, root, th, NavBar.SETTINGS);
        setContentView(root);
    }

    @Override
    protected void onActivityResult(int req, int res, Intent data) {
        super.onActivityResult(req, res, data);
        if (req == 7 && res == RESULT_OK && data != null && data.getStringExtra("path") != null) {
            Prefs.setDataDir(this, data.getStringExtra("path"));
            recreate();
        }
    }

    /** Small grey capitals, as on the home screen and in the Linux launcher. */
    private void section(LinearLayout l, String name) {
        TextView t = Ui.text(this, name, 11, Ui.theme(this).sub, true);
        t.setLetterSpacing(0.12f);
        t.setPadding(Ui.dp(this, 4), Ui.dp(this, 22), 0, Ui.dp(this, 10));
        l.addView(t);
    }

    private GradientDrawable outline(int fill, int stroke, int radiusDp, int strokeDp) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(fill);
        g.setCornerRadius(Ui.dp(this, radiusDp));
        g.setStroke(Ui.dp(this, strokeDp), stroke);
        return g;
    }

    /** One card with the mode chips and the accent swatches. */
    private void appearance(LinearLayout list, final Ui.Theme th) {
        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setPadding(Ui.dp(this, 16), Ui.dp(this, 14), Ui.dp(this, 16), Ui.dp(this, 16));
        card.setBackground(Ui.glass(this, th, Ui.R_CARD));

        card.addView(Ui.text(this, "Mode", 15, th.text, true));
        LinearLayout modes = new LinearLayout(this);
        modes.setPadding(0, Ui.dp(this, 10), 0, Ui.dp(this, 16));
        for (int i = 0; i < Prefs.THEME_NAMES.length; i++) {
            final int idx = i;
            boolean on = i == Prefs.theme(this);
            TextView chip = Ui.text(this, Prefs.THEME_NAMES[i], 13, on ? th.acc : th.sub, on);
            chip.setGravity(Gravity.CENTER);
            chip.setSingleLine(true);
            chip.setPadding(Ui.dp(this, 6), Ui.dp(this, 9), Ui.dp(this, 6), Ui.dp(this, 9));
            chip.setBackground(outline(th.field, on ? th.acc : th.line, 16, 1));
            chip.setOnClickListener(v -> { Prefs.setTheme(this, idx); recreate(); });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, -2, 1);
            if (i > 0) lp.leftMargin = Ui.dp(this, 8);
            modes.addView(chip, lp);
        }
        card.addView(modes);

        card.addView(Ui.text(this, "Accent colour", 15, th.text, true));
        LinearLayout dots = new LinearLayout(this);
        dots.setPadding(0, Ui.dp(this, 10), 0, 0);
        for (int i = 0; i < Prefs.ACCENTS.length; i++) {
            final int idx = i;
            boolean on = i == Prefs.accentIndex(this);
            View dot = new View(this);
            GradientDrawable g = new GradientDrawable();
            g.setShape(GradientDrawable.OVAL);
            g.setColor(Prefs.ACCENTS[i]);
            g.setStroke(Ui.dp(this, 3), on ? th.text : th.card);
            dot.setBackground(g);
            dot.setContentDescription(Prefs.ACCENT_NAMES[i]);
            dot.setOnClickListener(v -> { Prefs.setAccentIndex(this, idx); recreate(); });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, Ui.dp(this, 40), 1);
            if (i > 0) lp.leftMargin = Ui.dp(this, 6);
            dots.addView(dot, lp);
        }
        card.addView(dots);

        LinearLayout.LayoutParams cl = new LinearLayout.LayoutParams(-1, -2);
        cl.bottomMargin = Ui.dp(this, Ui.GAP);
        list.addView(card, cl);
    }

    private void showLog() {
        final File f = GameFiles.engineLog(this);
        String text;
        try (RandomAccessFile r = new RandomAccessFile(f, "r")) {
            int n = (int) Math.min(r.length(), 60000);
            byte[] buf = new byte[n];
            r.seek(r.length() - n);
            r.readFully(buf);
            text = new String(buf, "UTF-8");
        } catch (Exception e) {
            text = "No log yet.\n\nExpected file:\n" + f.getAbsolutePath();
        }
        final String shown = text;
        TextView t = new TextView(this);
        t.setText(shown);
        t.setTextSize(10);
        t.setTypeface(Typeface.MONOSPACE);
        t.setTextIsSelectable(true);
        t.setPadding(Ui.dp(this, 16), Ui.dp(this, 8), Ui.dp(this, 16), Ui.dp(this, 8));
        ScrollView sv = new ScrollView(this);
        sv.setVerticalScrollBarEnabled(false);
        sv.addView(t);
        new Dlg(this).setTitle("engine.log").setView(sv)
            .setPositiveButton("Copy", (d, w) -> {
                ((ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE))
                    .setPrimaryClip(ClipData.newPlainText("engine.log", shown));
                Toast.makeText(this, "Copied", Toast.LENGTH_SHORT).show();
            })
            .setNegativeButton("Close", null)
            .show();
    }
}

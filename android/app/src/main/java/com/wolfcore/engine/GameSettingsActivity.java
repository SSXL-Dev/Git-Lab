package com.wolfcore.engine;

import android.app.Activity;
import android.graphics.Color;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/** Settings of one game ("main" or "coopmain"): they only affect that game. */
public class GameSettingsActivity extends Activity implements Ui.Refreshable {
    private ScrollView scroll;

    /** Redraws in place and keeps the scroll position: no restart, no jump to the top. */
    @Override
    public void refresh() {
        final int y = scroll == null ? 0 : scroll.getScrollY();
        build();
        scroll.post(() -> scroll.scrollTo(0, y));
    }


    private String game;

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        String g = getIntent().getStringExtra("game");
        game = "sp".equals(g) || "mp".equals(g) ? g : "coopmain";
        build();
    }

    private void build() {
        final Ui.Theme t = Ui.theme(this);
        Ui.applyWindow(this, t);
        int pad = Ui.dp(this, Ui.GUTTER);
        final String title = "sp".equals(game) ? "RTCW Single Player" : "mp".equals(game) ? "RTCW Multiplayer" : "RTCW Coop";

        LinearLayout list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        list.setPadding(pad, Ui.dp(this, 28), pad, pad);

        LinearLayout bar = new LinearLayout(this);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        android.widget.FrameLayout back = Ui.iconButton(this, t, R.drawable.ic_back, 44);
        back.setOnClickListener(v -> finish());
        bar.addView(back, new LinearLayout.LayoutParams(Ui.dp(this, 44), Ui.dp(this, 44)));
        LinearLayout tt = new LinearLayout(this);
        tt.setOrientation(LinearLayout.VERTICAL);
        tt.setPadding(Ui.dp(this, 14), 0, 0, 0);
        tt.addView(Ui.text(this, title, 22, t.text, true));
        tt.addView(Ui.text(this, "Settings for this game only (" + game + ")", 12, t.sub, false));
        bar.addView(tt);
        list.addView(bar);

        section(list, t, "Video");
        list.addView(Ui.card(this, "Smart setup", "Picks resolution, field of view, FPS and texture detail for this phone", v -> {
            final AutoTune.Result r = AutoTune.compute(this, game);
            new Dlg(this).setTitle("Smart setup")
                .setMessage(r.summary())
                .setPositiveButton("Apply", (d, w) -> { AutoTune.apply(this, game, r); refresh(); })
                .setNegativeButton("Cancel", null)
                .show();
        }));
        list.addView(Ui.toggleCard(this, "Show FPS counter", null, Prefs.showFps(this, game),
            (cb, on) -> Prefs.setShowFps(this, game, on)));
        list.addView(Ui.card(this, "FPS limit", Prefs.fpsText(this, game), v -> fpsDialog()));
        list.addView(Ui.card(this, "Aspect ratio", Prefs.ASPECT_NAMES[Prefs.aspect(this, game)], v ->
            new Dlg(this).setTitle("Aspect ratio")
                .setItems(Prefs.ASPECT_NAMES, (d, i) -> { Prefs.setAspect(this, game, i); refresh(); })
                .show()));
        list.addView(Ui.card(this, "Field of view", Prefs.fov(this, game) + "\u00B0", v ->
            Ui.slider(this, "Field of view", 70, 120, Prefs.fov(this, game), "\u00B0", n -> Prefs.setFov(this, game, n))));

        list.addView(Ui.card(this, "Texture detail", Prefs.DETAIL_NAMES[Prefs.texDetail(this, game)], v ->
            new Dlg(this).setTitle("Texture detail")
                .setItems(Prefs.DETAIL_NAMES, (d, i) -> { Prefs.setTexDetail(this, game, i); refresh(); })
                .show()));

        section(list, t, "Sound");
        list.addView(Ui.card(this, "Sound volume", Prefs.volume(this, game) + " %", v ->
            Ui.slider(this, "Sound volume", 0, 100, Prefs.volume(this, game), " %", n -> Prefs.setVolume(this, game, n))));
        list.addView(Ui.card(this, "Music volume", Prefs.musicVolume(this, game) + " %", v ->
            Ui.slider(this, "Music volume", 0, 100, Prefs.musicVolume(this, game), " %", n -> Prefs.setMusicVolume(this, game, n))));

        section(list, t, "Advanced");
        String st = Prefs.startup(this, game);
        list.addView(Ui.card(this, "Startup commands",
            st.isEmpty() ? "Engine commands that run each time this game starts, for example +set cg_gibs 0" : st, v -> {
                final EditText e = new EditText(this);
                e.setText(Prefs.startup(this, game));
                new Dlg(this).setTitle("Startup commands").setView(e)
                    .setPositiveButton("Save", (d, w) -> { Prefs.setStartup(this, game, e.getText().toString().trim()); refresh(); })
                    .setNegativeButton("Cancel", null).show();
            }));

        ScrollView sv = new ScrollView(this);
        scroll = sv;

        sv.setVerticalScrollBarEnabled(false);
        sv.setBackgroundColor(t.bg);
        sv.addView(list);
        setContentView(sv);
    }

    /** FPS limit: "Engine default" or a slider from 30 up to the highest rate the engine supports. */
    private void fpsDialog() {
        final Ui.Theme t = Ui.theme(this);
        final int cur = Prefs.fpsLimit(this, game);
        final android.widget.Switch auto = new android.widget.Switch(this);
        auto.setText("Engine default");
        auto.setTextColor(t.text);
        auto.setTextSize(16);
        auto.setChecked(cur == 0);
        final Ui.SliderView sv = new Ui.SliderView(this, t, null, Prefs.FPS_MIN, Prefs.FPS_MAX, cur == 0 ? 60 : cur, " FPS", null);
        sv.setActive(cur != 0);
        auto.setOnCheckedChangeListener((b2, on) -> sv.setActive(!on));
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        int p = Ui.dp(this, 20);
        box.setPadding(p, p, p, 0);
        box.addView(auto);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.topMargin = Ui.dp(this, 14);
        box.addView(sv, lp);
        TextView hint = Ui.text(this, "A steady 30 or 60 usually feels smoother than a higher number the phone cannot hold.", 12, t.sub, false);
        hint.setPadding(0, Ui.dp(this, 10), 0, 0);
        box.addView(hint);
        new Dlg(this).setTitle("FPS limit").setView(box)
            .setPositiveButton("Save", (d, w) -> {
                Prefs.setFpsLimit(this, game, auto.isChecked() ? 0 : sv.value());
                refresh();
            })
            .setNegativeButton("Cancel", null).show();
    }

    private void section(LinearLayout l, Ui.Theme t, String name) {
        TextView v = Ui.text(this, name, 14, t.acc, true);
        v.setPadding(Ui.dp(this, 4), Ui.dp(this, 22), 0, Ui.dp(this, 10));
        l.addView(v);
    }
}

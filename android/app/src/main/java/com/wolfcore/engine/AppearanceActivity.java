package com.wolfcore.engine;

import android.app.Activity;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/** Appearance as a page of its own (like Settings): mode, accent color and background as round swatches. The page restyles itself on every pick. */
public class AppearanceActivity extends Activity {
    private Ui.Theme t;

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        build();
    }

    private void build() {
        t = Ui.theme(this);
        Ui.applyWindow(this, t);
        int pad = Ui.dp(this, Ui.GUTTER);

        LinearLayout list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        list.setPadding(pad, Ui.dp(this, 28), pad, Ui.dp(this, 32));

        LinearLayout bar = new LinearLayout(this);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        FrameLayout back = Ui.iconButton(this, t, R.drawable.ic_back, 44);
        back.setOnClickListener(v -> finish());
        bar.addView(back, new LinearLayout.LayoutParams(Ui.dp(this, 44), Ui.dp(this, 44)));
        TextView ttl = Ui.text(this, "Appearance", 24, t.text, true);
        ttl.setPadding(Ui.dp(this, 14), 0, 0, 0);
        bar.addView(ttl);
        list.addView(bar);

        int[] modeFill = new int[Prefs.THEME_NAMES.length];       // modes are neutral discs: the icon tells them apart
        java.util.Arrays.fill(modeFill, t.field);
        group(list, "Mode", Prefs.THEME_NAMES, modeFill, new String[]{"contrast", "moon", "sun", "auto"},
              Prefs.theme(this), i -> Prefs.setTheme(this, i));
        group(list, "Color", Prefs.ACCENT_NAMES, Prefs.ACCENTS, new String[]{"bolt", "cloud", "leaf", "sparkle", "heart", "drop"},
              Prefs.accentIndex(this), i -> Prefs.setAccentIndex(this, i));
        int[] bgFill = new int[Prefs.BG_COLORS.length];
        for (int i = 0; i < bgFill.length; i++)
            bgFill[i] = Prefs.BG_COLORS[i] == 0 ? t.field : (Prefs.BG_COLORS[i] == 1 ? t.acc : Prefs.BG_COLORS[i]);
        group(list, "Background", Prefs.BG_NAMES, bgFill, new String[]{"none", "ring", "moon", "sparkle", "sunset", "waves"},
              Prefs.background(this), i -> Prefs.setBackground(this, i));

        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(t.bg);
        root.addView(Ui.glowView(this, t), new FrameLayout.LayoutParams(-1, Ui.dp(this, 460)));
        ScrollView sv = new ScrollView(this);
        sv.setVerticalScrollBarEnabled(false);
        sv.addView(list);
        root.addView(sv, new FrameLayout.LayoutParams(-1, -1));
        setContentView(root);
    }

    interface Pick { void on(int index); }

    /** A titled card with rows of four swatches; fill 0 = half dark / half light (Auto). */
    private void group(LinearLayout list, String name, String[] names, int[] fill, String[] glyph, int selected, final Pick pick) {
        TextView s = Ui.text(this, name, 14, t.acc, true);
        s.setPadding(Ui.dp(this, 4), Ui.dp(this, 22), 0, Ui.dp(this, 10));
        list.addView(s);

        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setPadding(Ui.dp(this, 10), Ui.dp(this, 14), Ui.dp(this, 10), Ui.dp(this, 8));
        card.setBackground(Ui.glass(this, t, Ui.R_CARD));
        LinearLayout row = null;
        for (int i = 0; i < names.length; i++) {
            if (i % 4 == 0) {
                row = new LinearLayout(this);
                card.addView(row, new LinearLayout.LayoutParams(-1, -2));
            }
            final int idx = i;
            LinearLayout cell = new LinearLayout(this);
            cell.setOrientation(LinearLayout.VERTICAL);
            cell.setGravity(Gravity.CENTER_HORIZONTAL);
            cell.setPadding(0, Ui.dp(this, 4), 0, Ui.dp(this, 10));

            FrameLayout dot = new FrameLayout(this);
            GradientDrawable g = new GradientDrawable();
            g.setShape(GradientDrawable.OVAL);
            g.setColor(fill[i]);
            boolean on = i == selected;
            g.setStroke(Ui.dp(this, on ? 3 : 1), on ? t.text : t.line);
            dot.setBackground(g);
            // dark icon on light discs, light icon on dark ones; neutral discs use the text colors
            int gc;
            if (fill[i] == t.field) gc = on ? t.text : t.sub;
            else {
                int r = (fill[i] >> 16) & 255, gg = (fill[i] >> 8) & 255, bb = fill[i] & 255;
                gc = (0.299 * r + 0.587 * gg + 0.114 * bb) > 170 ? 0xFF1A1100 : 0xFFFFFFFF;
            }
            dot.addView(new Glyph(this, glyph[i], gc), new FrameLayout.LayoutParams(Ui.dp(this, 28), Ui.dp(this, 28), Gravity.CENTER));
            cell.addView(dot, new LinearLayout.LayoutParams(Ui.dp(this, 56), Ui.dp(this, 56)));

            TextView label = Ui.text(this, names[i], 12, on ? t.text : t.sub, on);
            label.setSingleLine(true);
            label.setGravity(Gravity.CENTER);
            label.setPadding(0, Ui.dp(this, 6), 0, 0);
            cell.addView(label, new LinearLayout.LayoutParams(-2, -2));
            cell.setOnClickListener(v -> { pick.on(idx); build(); });
            row.addView(cell, new LinearLayout.LayoutParams(0, -2, 1));
        }
        if (names.length % 4 != 0) for (int k = names.length % 4; k < 4; k++)
            row.addView(new View(this), new LinearLayout.LayoutParams(0, 1, 1));
        list.addView(card);
    }
}

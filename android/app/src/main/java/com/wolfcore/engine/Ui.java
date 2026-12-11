package com.wolfcore.engine;

import android.app.Activity;
import android.content.Context;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.view.Gravity;
import android.view.View;
import android.widget.LinearLayout;
import android.widget.TextView;

/** Theme (AMOLED / Dark / Light) and small view helpers for the glass-card look. */
final class Ui {
    private Ui() {}

    /** One palette of the design: bg, card, field, line, text, sub, acc, on, ok. */
    static final class Theme {
        int bg, card, glass, field, line, text, sub, acc, on, ok, glow; boolean light;
    }

    static Theme theme(Context c) {
        int t = Prefs.theme(c);
        if (t == 3) {      // Auto: follows the system setting
            boolean night = (c.getResources().getConfiguration().uiMode
                    & android.content.res.Configuration.UI_MODE_NIGHT_MASK) == android.content.res.Configuration.UI_MODE_NIGHT_YES;
            t = night ? 0 : 2;
        }
        Theme p = new Theme();
        switch (t) {
            case 1:
                p.bg = 0xFF0E1419; p.card = 0xFF151C23; p.glass = 0x9E151C23; p.field = 0xFF1D2630;
                p.line = 0xFF2A3541; p.text = 0xFFE8EEF4; p.sub = 0xFF93A1AF; p.on = 0xFF1A1100; p.ok = 0xFF4ADE80;
                break;
            case 2:
                p.bg = 0xFFF2F7FB; p.card = 0xFFFFFFFF; p.glass = 0xB8FFFFFF; p.field = 0xFFE8F0F6;
                p.line = 0xFFD3E0EA; p.text = 0xFF0E1A24; p.sub = 0xFF5A6B7B; p.on = 0xFFFFFFFF; p.ok = 0xFF15803D;
                p.light = true;
                break;
            default:
                p.bg = 0xFF000000; p.card = 0xFF0A0F14; p.glass = 0x9E0A0F14; p.field = 0xFF131A21;
                p.line = 0xFF1C252E; p.text = 0xFFF1F6FA; p.sub = 0xFF8A99A8; p.on = 0xFF1A1100; p.ok = 0xFF4ADE80;
        }
        int a = Prefs.accent(c);
        // the light theme uses the darker amber of the design so text stays readable
        p.acc = (p.light && Prefs.accentIndex(c) == 0) ? 0xFFB45309 : a;
        if (p.light) p.on = 0xFFFFFFFF;
        int bgc = Prefs.BG_COLORS[Prefs.background(c)];
        p.glow = bgc == 0 ? 0 : (bgc == 1 ? p.acc : bgc);
        return p;
    }

    /** Soft colored glow in the top corner of a screen (the "background" choice of Appearance). */
    static View glowView(Context c, Theme t) {
        View glow = new View(c);
        if (t.glow != 0) {
            GradientDrawable g = new GradientDrawable();
            g.setGradientType(GradientDrawable.RADIAL_GRADIENT);
            g.setGradientRadius(dp(c, 280));
            g.setGradientCenter(0.15f, 0.1f);
            g.setColors(new int[]{(t.glow & 0x00FFFFFF) | (t.light ? 0x33000000 : 0x38000000), 0x00000000});
            glow.setBackground(g);
        }
        return glow;
    }

    static int dp(Context c, int v) {
        return (int) (v * c.getResources().getDisplayMetrics().density + 0.5f);
    }

    static GradientDrawable round(Context c, int color, int radiusDp) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(color);
        d.setCornerRadius(dp(c, radiusDp));
        return d;
    }

    /** Rounded fill with a 1 dp outline. */
    static GradientDrawable glass(Context c, Theme t, int radiusDp) {
        GradientDrawable d = round(c, t.glass, radiusDp);
        d.setStroke(Math.max(1, dp(c, 1)), t.line);
        return d;
    }

    /** Window colors (status/navigation bar) follow the theme. */
    static void applyWindow(Activity a, Theme t) {
        a.getWindow().setStatusBarColor(t.bg);
        a.getWindow().setNavigationBarColor(t.bg);
        if (Build.VERSION.SDK_INT >= 23) {
            int f = a.getWindow().getDecorView().getSystemUiVisibility();
            f = t.light ? (f | View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR) : (f & ~View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR);
            if (Build.VERSION.SDK_INT >= 26)
                f = t.light ? (f | View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR) : (f & ~View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
            a.getWindow().getDecorView().setSystemUiVisibility(f);
        }
    }

    static TextView text(Context c, String s, int sp, int color, boolean bold) {
        TextView t = new TextView(c);
        t.setText(s);
        t.setTextSize(sp);
        t.setTextColor(color);
        if (bold) t.setTypeface(Typeface.DEFAULT_BOLD);
        return t;
    }

    static TextView pill(Context c, String label, int bg, int fg) {
        TextView t = text(c, label, 16, fg, true);
        t.setGravity(Gravity.CENTER);
        t.setBackground(round(c, bg, 28));
        t.setClickable(true);
        return t;
    }

    /** A vector icon tinted with a color. */
    static android.widget.ImageView icon(Context c, int res, int color, int sizeDp) {
        android.widget.ImageView v = new android.widget.ImageView(c);
        v.setImageResource(res);
        v.setColorFilter(color, android.graphics.PorterDuff.Mode.SRC_IN);
        int p = dp(c, sizeDp);
        v.setLayoutParams(new LinearLayout.LayoutParams(p, p));
        return v;
    }

    /** Round icon button: the icon in the accent color on the field color (size in dp). */
    static android.widget.FrameLayout iconButton(Context c, Theme t, int res, int sizeDp) {
        android.widget.FrameLayout b = new android.widget.FrameLayout(c);
        b.setBackground(round(c, t.field, sizeDp / 2));
        b.setClickable(true);
        android.widget.ImageView i = new android.widget.ImageView(c);
        i.setImageResource(res);
        i.setColorFilter(t.acc, android.graphics.PorterDuff.Mode.SRC_IN);
        int ip = dp(c, sizeDp * 5 / 11);
        android.widget.FrameLayout.LayoutParams lp = new android.widget.FrameLayout.LayoutParams(ip, ip, Gravity.CENTER);
        b.addView(i, lp);
        return b;
    }

    /** A glass settings card with a title and an optional subtitle. */
    static LinearLayout card(Context c, String title, String subtitle, View.OnClickListener click) {
        Theme t = theme(c);
        LinearLayout l = new LinearLayout(c);
        l.setOrientation(LinearLayout.VERTICAL);
        l.setPadding(dp(c, 18), dp(c, 16), dp(c, 18), dp(c, 16));
        l.setBackground(glass(c, t, 22));
        l.addView(text(c, title, 16, t.text, true));
        if (subtitle != null) {
            TextView s = text(c, subtitle, 13, t.sub, false);
            s.setPadding(0, dp(c, 4), 0, 0);
            l.addView(s);
        }
        if (click != null) l.setOnClickListener(click);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.bottomMargin = dp(c, 10);
        l.setLayoutParams(lp);
        return l;
    }

    interface IntSetter { void set(int v); }

    /** Slider dialog: title, current value with unit, Save/Cancel. */
    /** The one slider look of the app: accent thumb and progress on the theme's line color. */
    static android.widget.SeekBar styledSeek(Context c, Theme t) {
        android.widget.SeekBar sb = new android.widget.SeekBar(c);
        sb.setProgressTintList(android.content.res.ColorStateList.valueOf(t.acc));
        sb.setThumbTintList(android.content.res.ColorStateList.valueOf(t.acc));
        sb.setProgressBackgroundTintList(android.content.res.ColorStateList.valueOf(t.line));
        return sb;
    }

    /** Name (optional), big value in the accent color, the slider, and the range under it. Same for every slider. */
    static final class SliderView extends LinearLayout {
        final android.widget.SeekBar bar;
        final int min;
        final TextView value;
        SliderView(Context c, Theme t, String name, final int min, final int max, int start, final String unit, final IntSetter live) {
            super(c);
            this.min = min;
            setOrientation(VERTICAL);
            if (name != null) {
                TextView n = text(c, name, 14, t.sub, true);
                n.setPadding(0, dp(c, 8), 0, 0);
                addView(n);
            }
            value = text(c, "", 26, t.acc, true);
            value.setGravity(Gravity.CENTER);
            addView(value, new LayoutParams(-1, -2));
            bar = styledSeek(c, t);
            bar.setMax(max - min);
            bar.setProgress(Math.max(min, Math.min(max, start)) - min);
            value.setText((bar.getProgress() + min) + unit);
            bar.setOnSeekBarChangeListener(new android.widget.SeekBar.OnSeekBarChangeListener() {
                public void onProgressChanged(android.widget.SeekBar s, int p, boolean user) {
                    value.setText((p + min) + unit);
                    if (user && live != null) live.set(p + min);
                }
                public void onStartTrackingTouch(android.widget.SeekBar s) {}
                public void onStopTrackingTouch(android.widget.SeekBar s) {}
            });
            addView(bar, new LayoutParams(-1, dp(c, 40)));
            LinearLayout range = new LinearLayout(c);
            range.addView(text(c, min + unit, 11, t.sub, false), new LayoutParams(0, -2, 1));
            range.addView(text(c, max + unit, 11, t.sub, false));
            addView(range);
        }
        int value() { return bar.getProgress() + min; }
        void setActive(boolean on) { bar.setEnabled(on); setAlpha(on ? 1f : 0.35f); }
    }

    static void slider(Activity a, String title, int min, int max, int value, String unit, IntSetter setter) {
        final SliderView sv = new SliderView(a, theme(a), null, min, max, value, unit, null);
        LinearLayout box = new LinearLayout(a);
        box.setOrientation(LinearLayout.VERTICAL);
        int p = dp(a, 20);
        box.setPadding(p, p, p, 0);
        box.addView(sv);
        new Dlg(a).setTitle(title).setView(box)
            .setPositiveButton("Save", (d, w) -> { setter.set(sv.value()); a.recreate(); })
            .setNegativeButton("Cancel", null).show();
    }

    /** A card with a title and a switch on the right. */
    static LinearLayout toggleCard(Context c, String title, String subtitle, boolean on,
                                   android.widget.CompoundButton.OnCheckedChangeListener l) {
        final Theme th = theme(c);
        LinearLayout card = new LinearLayout(c);
        card.setGravity(Gravity.CENTER_VERTICAL);
        card.setPadding(dp(c, 18), dp(c, 14), dp(c, 16), dp(c, 14));
        card.setBackground(glass(c, th, 22));
        LinearLayout txt = new LinearLayout(c);
        txt.setOrientation(LinearLayout.VERTICAL);
        txt.addView(text(c, title, 16, th.text, true));
        if (subtitle != null) {
            TextView s = text(c, subtitle, 13, th.sub, false);
            s.setPadding(0, dp(c, 4), 0, 0);
            txt.addView(s);
        }
        card.addView(txt, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
        final android.widget.Switch sw = new android.widget.Switch(c);
        int[][] st = { {android.R.attr.state_checked}, {} };
        sw.setThumbTintList(new android.content.res.ColorStateList(st, new int[]{ th.acc, 0xFFB0B4BA }));
        sw.setTrackTintList(new android.content.res.ColorStateList(st,
            new int[]{ (th.acc & 0x00FFFFFF) | 0x66000000, 0x55808890 }));
        sw.setChecked(on);
        sw.setOnCheckedChangeListener(l);
        LinearLayout.LayoutParams slp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        slp.leftMargin = dp(c, 12);
        card.addView(sw, slp);
        card.setOnClickListener(v -> sw.toggle());
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.bottomMargin = dp(c, 10);
        card.setLayoutParams(lp);
        return card;
    }
}

package com.wolfcore.engine;

import android.app.Activity;
import android.content.Context;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.widget.LinearLayout;
import android.widget.TextView;

/** The app theme and small view helpers: solid neutral surfaces, shaped like the Android system. */
final class Ui {
    private Ui() {}

    /** One palette of the design: bg, card, field, line, text, sub, acc, on, ok. */
    static final class Theme {
        int bg, card, glass, field, strong, line, text, sub, acc, on, ok, glow;
    }

    /** The one look of the app: neutral dark, like the Android system. Colour only says something: green is ready.
     *  Same colours on Android, Linux and Windows. */

    static Theme theme(Context c) {
        Theme p = new Theme();
        p.bg = 0xFF000000; p.card = 0xFF151515; p.glass = 0xFF151515; p.field = 0xFF222222; p.strong = 0xFF3A3A3A;
        p.line = 0xFF2C2C2C; p.text = 0xFFF1F1F1; p.sub = 0xFF9E9E9E; p.on = 0xFFFFFFFF; p.ok = 0xFF4ADE80;
        p.acc = 0xFFE3E3E3;
        p.glow = 0;                                      // flat black, nothing see-through
        return p;
    }

    /** Screens that can redraw themselves in place (no restart, the scroll position stays). */
    interface Refreshable { void refresh(); }

    /** Redraws a screen after a change: in place when it can, otherwise the activity restarts. */
    static void refresh(Activity a) {
        if (a instanceof Refreshable) ((Refreshable) a).refresh(); else a.recreate();
    }

    /** Soft colored glow in the top corner of a screen. */
    static View glowView(Context c, Theme t) {
        View glow = new View(c);
        if (t.glow != 0) {
            GradientDrawable g = new GradientDrawable();
            g.setGradientType(GradientDrawable.RADIAL_GRADIENT);
            g.setGradientRadius(dp(c, 280));
            g.setGradientCenter(0.15f, 0.1f);
            g.setColors(new int[]{(t.glow & 0x00FFFFFF) | 0x38000000, 0x00000000});
            glow.setBackground(g);
        }
        return glow;
    }

    /** Corner radii (dp). Every rounded shape in the app uses one of these, so nested shapes line up. */
    static final int R_CHIP = 10;   // tags, small labels
    static final int R_FIELD = 14;  // inputs, tiles, list rows
    static final int R_CARD = 22;   // cards and panels
    static final int R_BTN = 24;    // buttons
    static final int R_SHEET = 28;  // dialogs and floating bars

    /** Screen layout (dp): side gutter and the gap between stacked cards. */
    static final int GUTTER = 18;
    static final int GAP = 12;

    static int dp(Context c, int v) {
        return (int) (v * c.getResources().getDisplayMetrics().density + 0.5f);
    }

    static GradientDrawable round(Context c, int color, int radiusDp) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(color);
        d.setCornerRadius(dp(c, radiusDp));
        return d;
    }

    /** Rounded fill of cards and panels. */
    static GradientDrawable glass(Context c, Theme t, int radiusDp) {
        return round(c, t.glass, radiusDp);
    }

    /** Window colors (status/navigation bar) follow the theme. */
    static void applyWindow(Activity a, Theme t) {
        a.getWindow().setStatusBarColor(t.bg);
        a.getWindow().setNavigationBarColor(t.bg);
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
        t.setBackground(round(c, bg, Ui.R_SHEET));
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
        l.setBackground(glass(c, t, Ui.R_CARD));
        l.addView(text(c, title, 16, t.text, true));
        if (subtitle != null) {
            TextView s = text(c, subtitle, 13, t.sub, false);
            s.setPadding(0, dp(c, 4), 0, 0);
            l.addView(s);
        }
        if (click != null) l.setOnClickListener(click);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.bottomMargin = dp(c, GAP);
        l.setLayoutParams(lp);
        return l;
    }

    interface IntSetter { void set(int v); }

    /** The one slider of the app: a thick track and an upright handle, like the Android system. */
    static final class Slide extends View {
        interface Listener { void onChange(int progress, boolean fromUser); void onStop(); }
        private final android.graphics.Paint p = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
        private final int acc, line;
        private final float dp;
        private int max = 100, progress = 0;
        private boolean held;
        private Listener listener;

        Slide(Context c, Theme t) {
            super(c);
            acc = t.acc; line = t.line;
            dp = c.getResources().getDisplayMetrics().density;
        }
        void setMax(int m) { max = Math.max(1, m); invalidate(); }
        int getMax() { return max; }
        int getProgress() { return progress; }
        void setProgress(int v) { progress = Math.max(0, Math.min(max, v)); invalidate(); }
        void setListener(Listener l) { listener = l; }
        @Override public void setEnabled(boolean on) { super.setEnabled(on); setAlpha(on ? 1f : 0.4f); }

        private float left() { return 16 * dp; }
        private float right() { return getWidth() - 16 * dp; }

        @Override protected void onDraw(android.graphics.Canvas c) {
            float cy = getHeight() / 2f, l = left(), r = right();
            float x = l + (r - l) * progress / max;
            // the handle never fills the whole row, so two sliders under each other keep clear air between them
            float tall = Math.max(8 * dp, Math.min(getHeight() / 2f - 5 * dp, 16 * dp));
            float h = Math.min(14 * dp, tall * 0.9f), gap = (held ? 6 : 7) * dp, bar = (held ? 2 : 4) * dp;
            p.setStyle(android.graphics.Paint.Style.FILL);
            p.setColor(acc);
            if (x - gap > l - h / 2) segment(c, l - h / 2, x - gap, cy, h, true);
            p.setColor(line);
            if (x + gap < r + h / 2) segment(c, x + gap, r + h / 2, cy, h, false);
            p.setColor(acc);
            c.drawRoundRect(x - bar / 2, cy - tall, x + bar / 2, cy + tall, bar / 2, bar / 2, p);
        }

        /** One half of the track: round at the outer end, nearly square next to the handle. */
        private void segment(android.graphics.Canvas c, float from, float to, float cy, float h, boolean first) {
            float outer = h / 2, inner = 2 * dp;
            float a = first ? outer : inner, b = first ? inner : outer;
            android.graphics.Path path = new android.graphics.Path();
            path.addRoundRect(new android.graphics.RectF(from, cy - h / 2, to, cy + h / 2),
                    new float[]{a, a, b, b, b, b, a, a}, android.graphics.Path.Direction.CW);
            c.drawPath(path, p);
        }

        private void setFromX(float x, boolean user) {
            float l = left(), r = right();
            int v = Math.round(max * Math.max(0f, Math.min(1f, (x - l) / Math.max(1f, r - l))));
            if (v != progress) {
                progress = v;
                invalidate();
                if (listener != null) listener.onChange(v, user);
            }
        }

        @Override public boolean onTouchEvent(android.view.MotionEvent e) {
            if (!isEnabled()) return false;
            switch (e.getActionMasked()) {
                case android.view.MotionEvent.ACTION_DOWN:
                    if (getParent() != null) getParent().requestDisallowInterceptTouchEvent(true);
                    held = true; invalidate();
                    setFromX(e.getX(), true);
                    return true;
                case android.view.MotionEvent.ACTION_MOVE:
                    setFromX(e.getX(), true);
                    return true;
                case android.view.MotionEvent.ACTION_UP:
                case android.view.MotionEvent.ACTION_CANCEL:
                    held = false; invalidate();
                    if (listener != null) listener.onStop();
                    return true;
            }
            return super.onTouchEvent(e);
        }
    }

    static final class SliderView extends LinearLayout {
        final Slide bar;
        final int min;
        final TextView value;
        SliderView(Context c, Theme t, String name, final int min, final int max, int start, final String unit, final IntSetter live) {
            super(c);
            this.min = min;
            setOrientation(VERTICAL);
            // one line: name on the left, value on the right; the slider under it
            LinearLayout headline = new LinearLayout(c);
            headline.setPadding(dp(c, 8), dp(c, 4), dp(c, 8), 0);
            headline.setGravity(Gravity.CENTER_VERTICAL);
            headline.addView(text(c, name == null ? "" : name, 14, t.sub, true), new LayoutParams(0, -2, 1));
            value = text(c, "", 15, t.text, true);
            headline.addView(value);
            addView(headline, new LayoutParams(-1, -2));
            bar = new Slide(c, t);
            bar.setMax(max - min);
            bar.setProgress(Math.max(min, Math.min(max, start)) - min);
            value.setText((bar.getProgress() + min) + unit);
            bar.setListener(new Slide.Listener() {
                public void onChange(int p, boolean user) {
                    value.setText((p + min) + unit);
                    if (user && live != null) live.set(p + min);
                }
                public void onStop() { }
            });
            addView(bar, new LayoutParams(-1, dp(c, 40)));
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
            .setPositiveButton("Save", (d, w) -> { setter.set(sv.value()); refresh(a); })
            .setNegativeButton("Cancel", null).show();
    }

    /** The On/Off switch as Android 13 draws it: a wide pill with a big round thumb inside, blue-grey when on. */
    static void styleSwitch(android.widget.Switch sw, Theme t) {
        Context c = sw.getContext();
        android.graphics.drawable.StateListDrawable track = new android.graphics.drawable.StateListDrawable();
        track.addState(new int[]{android.R.attr.state_checked}, pillOf(c, 0xFF6B7D8D));
        track.addState(new int[]{}, pillOf(c, 0xFF47484A));
        android.graphics.drawable.StateListDrawable thumb = new android.graphics.drawable.StateListDrawable();
        thumb.addState(new int[]{android.R.attr.state_checked}, dot(c, 0xFFC7E7FF));
        thumb.addState(new int[]{}, dot(c, 0xFF919294));
        sw.setThumbTintList(null);
        sw.setTrackTintList(null);
        sw.setThumbDrawable(thumb);
        sw.setTrackDrawable(track);
        sw.setThumbTextPadding(0);
        sw.setSwitchPadding(0);
        sw.setSwitchMinWidth(dp(c, 56));
        sw.setShowText(false);
        sw.setSplitTrack(false);
        sw.setBackground(null);
    }

    private static GradientDrawable pillOf(Context c, int color) {
        GradientDrawable d = round(c, color, 14);
        d.setSize(dp(c, 56), dp(c, 28));
        return d;
    }

    /** The thumb: 20 dp to see inside a 28 dp square (the clear outline is the gap to the edge of the track). */
    private static GradientDrawable dot(Context c, int color) {
        GradientDrawable d = new GradientDrawable();
        d.setShape(GradientDrawable.OVAL);
        d.setColor(color);
        d.setStroke(dp(c, 4), 0x00000000);
        d.setSize(dp(c, 28), dp(c, 28));
        return d;
    }

    /** A card with a title and a switch on the right. */
    static LinearLayout toggleCard(Context c, String title, String subtitle, boolean on,
                                   android.widget.CompoundButton.OnCheckedChangeListener l) {
        final Theme th = theme(c);
        LinearLayout card = new LinearLayout(c);
        card.setGravity(Gravity.CENTER_VERTICAL);
        card.setPadding(dp(c, 18), dp(c, 14), dp(c, 16), dp(c, 14));
        card.setBackground(glass(c, th, Ui.R_CARD));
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
        styleSwitch(sw, th);
        sw.setChecked(on);
        sw.setOnCheckedChangeListener(l);
        LinearLayout.LayoutParams slp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        slp.leftMargin = dp(c, 12);
        card.addView(sw, slp);
        card.setOnClickListener(v -> sw.toggle());
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.bottomMargin = dp(c, GAP);
        card.setLayoutParams(lp);
        return card;
    }
}

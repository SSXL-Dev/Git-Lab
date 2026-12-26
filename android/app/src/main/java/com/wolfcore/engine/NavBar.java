package com.wolfcore.engine;

import android.animation.ValueAnimator;
import android.app.Activity;
import android.content.Intent;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.view.animation.DecelerateInterpolator;
import android.view.animation.OvershootInterpolator;
import android.widget.FrameLayout;
import android.widget.TextView;

/**
 * The floating bottom bar shared by the main screens: Games | Settings | Guide.
 * Icons only. The chosen tab sits in a pill that slides over from the tab you came from, and a small white label
 * pops up above it for a moment when you tap the tab.
 */
final class NavBar {
    static final int GAMES = 0, SETTINGS = 1, GUIDE = 2;
    private static final int[] ICONS = {R.drawable.ic_eagle, R.drawable.ic_options, R.drawable.ic_book};
    private static final String[] NAMES = {"Games", "Settings", "Guide"};
    private static final int SIDE = 16, PAD = 6, HEIGHT = 64, GAP = 14;

    private NavBar() { }

    static void attach(final Activity a, final FrameLayout root, final Ui.Theme t, final int active) {
        // fade the content out before it reaches the bar
        View scrim = new View(a);
        scrim.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{t.bg & 0x00FFFFFF, t.bg | 0xFF000000}));
        root.addView(scrim, new FrameLayout.LayoutParams(-1, Ui.dp(a, 130), Gravity.BOTTOM));

        final FrameLayout bar = new FrameLayout(a);
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(t.card | 0xFF000000);
        bg.setCornerRadius(Ui.dp(a, Ui.R_SHEET + 4));
        bg.setStroke(Ui.dp(a, 1), t.line);
        bar.setBackground(bg);
        FrameLayout.LayoutParams bp = new FrameLayout.LayoutParams(-1, Ui.dp(a, HEIGHT), Gravity.BOTTOM);
        bp.leftMargin = bp.rightMargin = Ui.dp(a, SIDE);
        bp.bottomMargin = Ui.dp(a, 16);
        root.addView(bar, bp);

        // the pill that marks the chosen tab; it is moved with translationX
        final View pill = new View(a);
        pill.setBackground(Ui.round(a, t.strong, Ui.R_SHEET + 4 - PAD));
        bar.addView(pill, new FrameLayout.LayoutParams(0, Ui.dp(a, HEIGHT - 2 * PAD), Gravity.CENTER_VERTICAL));

        // the three icons, laid out by hand so they line up with the pill
        final View[] cells = new View[3];
        for (int i = 0; i < 3; i++) {
            final int idx = i;
            FrameLayout cell = new FrameLayout(a);
            cell.setClickable(true);
            cell.setContentDescription(NAMES[i]);
            int size = i == GAMES ? 36 : 26;          // the eagle is wide and low: it needs a bigger box
            cell.addView(Ui.icon(a, ICONS[i], i == active ? t.acc : t.sub, size),
                    new FrameLayout.LayoutParams(Ui.dp(a, size), Ui.dp(a, size), Gravity.CENTER));
            cell.setOnClickListener(v -> {
                if (idx == active) { showLabel(a, root, bar, idx, NAMES[idx], t, true); return; }
                go(a, idx == GAMES ? LibraryActivity.class : idx == SETTINGS ? SettingsActivity.class : GuideActivity.class, active);
            });
            cells[i] = cell;
            bar.addView(cell, new FrameLayout.LayoutParams(0, -1));
        }

        bar.addOnLayoutChangeListener((v, l, tp, r, b, ol, ot, or, ob) -> {
            int inner = (r - l) - 2 * Ui.dp(a, PAD);
            int w = inner / 3;
            for (int i = 0; i < 3; i++) {
                FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams) cells[i].getLayoutParams();
                lp.width = w;
                lp.leftMargin = Ui.dp(a, PAD) + w * i;
                cells[i].setLayoutParams(lp);
            }
            FrameLayout.LayoutParams pl = (FrameLayout.LayoutParams) pill.getLayoutParams();
            pl.width = w - Ui.dp(a, 4);
            pl.leftMargin = Ui.dp(a, PAD) + Ui.dp(a, 2);
            pill.setLayoutParams(pl);
            if (ol == or) {                                  // first layout: place the pill, slide it from the old tab
                int from = a.getIntent() == null ? active : a.getIntent().getIntExtra("navFrom", active);
                if (from < 0 || from > 2) from = active;
                final float x0 = w * from, x1 = w * active;
                pill.setTranslationX(x0);
                if (x0 != x1) {
                    ValueAnimator va = ValueAnimator.ofFloat(x0, x1);
                    va.setDuration(280);
                    va.setInterpolator(new DecelerateInterpolator(1.6f));
                    va.addUpdateListener(an -> pill.setTranslationX((float) an.getAnimatedValue()));
                    va.start();
                }
            }
        });
    }

    private static TextView label;
    private static Runnable hide;

    /** The white label above the chosen tab: pops in, stays a moment, fades away. */
    private static void showLabel(final Activity a, final FrameLayout root, final FrameLayout bar, int idx, String text,
                                  Ui.Theme t, boolean immediate) {
        if (label != null && label.getParent() == root) { label.removeCallbacks(hide); root.removeView(label); }
        final TextView tv = Ui.text(a, text, 13, t.bg | 0xFF000000, true);
        tv.setGravity(Gravity.CENTER);
        tv.setPadding(Ui.dp(a, 16), Ui.dp(a, 8), Ui.dp(a, 16), Ui.dp(a, 8));
        tv.setBackground(Ui.round(a, t.text | 0xFF000000, Ui.R_BTN));
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2, -2, Gravity.BOTTOM | Gravity.START);
        lp.bottomMargin = Ui.dp(a, 16 + HEIGHT + 8);
        root.addView(tv, lp);
        label = tv;
        tv.setAlpha(0f);
        tv.setScaleX(0.8f); tv.setScaleY(0.8f);
        tv.post(() -> {
            int inner = bar.getWidth() - 2 * Ui.dp(a, PAD);
            float cx = Ui.dp(a, SIDE) + Ui.dp(a, PAD) + inner / 3f * (idx + 0.5f);
            tv.setTranslationX(cx - tv.getWidth() / 2f);
            tv.setPivotX(tv.getWidth() / 2f);
            tv.animate().alpha(1f).scaleX(1f).scaleY(1f).setStartDelay(immediate ? 0 : 160).setDuration(220)
                .setInterpolator(new OvershootInterpolator(1.4f)).start();
        });
        hide = () -> tv.animate().alpha(0f).setStartDelay(0).setDuration(240).withEndAction(() -> root.removeView(tv)).start();
        tv.postDelayed(hide, 1900);
    }

    /** Switch screen without a slide animation, so it feels like tabs; the next screen slides its pill from here. */
    private static void go(Activity a, Class<?> target, int from) {
        Intent i = new Intent(a, target);
        i.putExtra("navFrom", from);
        if (target == LibraryActivity.class) i.addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP);
        a.startActivity(i);
        a.overridePendingTransition(0, 0);
    }
}

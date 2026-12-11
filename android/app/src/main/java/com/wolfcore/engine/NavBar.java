package com.wolfcore.engine;

import android.app.Activity;
import android.content.Intent;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

/** The floating bottom bar shared by the main screens: Games | Settings | Guide. */
final class NavBar {
    static final int GAMES = 0, SETTINGS = 1, GUIDE = 2;

    private NavBar() { }

    static void attach(final Activity a, FrameLayout root, Ui.Theme t, int active) {
        // fade the content out before it reaches the bar
        View scrim = new View(a);
        scrim.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{t.bg & 0x00FFFFFF, t.bg | 0xFF000000}));
        root.addView(scrim, new FrameLayout.LayoutParams(-1, Ui.dp(a, 130), Gravity.BOTTOM));

        LinearLayout bar = new LinearLayout(a);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.setPadding(Ui.dp(a, 6), Ui.dp(a, 6), Ui.dp(a, 6), Ui.dp(a, 6));
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(t.card | 0xFF000000);
        bg.setCornerRadius(Ui.dp(a, 30));
        bg.setStroke(Ui.dp(a, 1), t.line);
        bar.setBackground(bg);

        bar.addView(item(a, t, R.drawable.ic_play, "Games", active == GAMES, v -> {
            if (active == GAMES) return;
            go(a, LibraryActivity.class, false);
        }), lp(a, 0));
        bar.addView(item(a, t, R.drawable.ic_gear, "Settings", active == SETTINGS, v -> {
            if (active == SETTINGS) return;
            go(a, SettingsActivity.class, false);
        }), lp(a, 4));
        bar.addView(item(a, t, R.drawable.ic_info, "Guide", active == GUIDE, v -> {
            if (active == GUIDE) return;
            go(a, GuideActivity.class, false);
        }), lp(a, 4));

        FrameLayout.LayoutParams bp = new FrameLayout.LayoutParams(-1, Ui.dp(a, 68), Gravity.BOTTOM);
        bp.leftMargin = bp.rightMargin = Ui.dp(a, 16);
        bp.bottomMargin = Ui.dp(a, 16);
        root.addView(bar, bp);
    }

    /** Switch screen without a slide animation, so it feels like tabs. */
    private static void go(Activity a, Class<?> target, boolean unused) {
        Intent i = new Intent(a, target);
        if (target == LibraryActivity.class) i.addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP);
        a.startActivity(i);
        a.overridePendingTransition(0, 0);
    }

    private static LinearLayout.LayoutParams lp(Activity a, int leftDp) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, -1, 1);
        p.leftMargin = Ui.dp(a, leftDp);
        return p;
    }

    private static LinearLayout item(Activity a, Ui.Theme t, int icon, String label, boolean on, View.OnClickListener click) {
        LinearLayout v = new LinearLayout(a);
        v.setOrientation(LinearLayout.VERTICAL);
        v.setGravity(Gravity.CENTER);
        v.setBackground(Ui.round(a, on ? ((t.acc & 0x00FFFFFF) | 0x2E000000) : 0x00000000, 24));
        v.setClickable(true);
        int color = on ? t.acc : t.sub;
        v.addView(Ui.icon(a, icon, color, 24), new LinearLayout.LayoutParams(Ui.dp(a, 24), Ui.dp(a, 24)));
        TextView tv = Ui.text(a, label, 11, color, true);
        tv.setGravity(Gravity.CENTER);
        tv.setSingleLine(true);
        tv.setPadding(0, Ui.dp(a, 3), 0, 0);
        v.addView(tv, new LinearLayout.LayoutParams(-2, -2));
        v.setOnClickListener(click);
        return v;
    }
}

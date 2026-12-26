package com.wolfcore.engine;

import android.app.Activity;
import android.app.Dialog;
import android.content.DialogInterface;
import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/** Themed dialog (rounded card, accent buttons) with the same calls as AlertDialog.Builder. */
final class Dlg {
    private final Activity a;
    private final Ui.Theme t;
    private CharSequence title, message, posText, negText, neuText;
    private DialogInterface.OnClickListener pos, neg, neu, itemClick;
    private CharSequence[] items;
    private View view;
    private int maxWidth = 420;     // dp

    Dlg(Activity a) { this.a = a; this.t = Ui.theme(a); }

    Dlg setTitle(CharSequence s) { title = s; return this; }
    Dlg setMessage(CharSequence s) { message = s; return this; }
    Dlg setWidth(int dp) { maxWidth = dp; return this; }
    Dlg setView(View v) { view = v; return this; }
    Dlg setItems(CharSequence[] i, DialogInterface.OnClickListener l) { items = i; itemClick = l; return this; }
    Dlg setPositiveButton(CharSequence s, DialogInterface.OnClickListener l) { posText = s; pos = l; return this; }
    Dlg setNeutralButton(CharSequence s, DialogInterface.OnClickListener l) { neuText = s; neu = l; return this; }
    Dlg setNegativeButton(CharSequence s, DialogInterface.OnClickListener l) { negText = s; neg = l; return this; }

    private void tint(View v) {
        if (v instanceof EditText) {
            EditText e = (EditText) v;
            e.setTextColor(t.text); e.setHintTextColor(t.sub);
            e.setBackground(Ui.round(a, t.field, Ui.R_FIELD));
            e.setPadding(Ui.dp(a, 14), Ui.dp(a, 10), Ui.dp(a, 14), Ui.dp(a, 10));
        } else if (v instanceof TextView) {
            ((TextView) v).setTextColor(t.text);
        } else if (v instanceof ViewGroup) {
            ViewGroup g = (ViewGroup) v;
            for (int i = 0; i < g.getChildCount(); i++) tint(g.getChildAt(i));
        }
    }

    Dialog show() {
        final Dialog d = new Dialog(a);
        d.requestWindowFeature(Window.FEATURE_NO_TITLE);
        LinearLayout card = new LinearLayout(a);
        card.setOrientation(LinearLayout.VERTICAL);
        int p = Ui.dp(a, 22);
        card.setPadding(p, p, p, Ui.dp(a, 14));
        card.setBackground(Ui.glass(a, t, Ui.R_SHEET));

        if (title != null) card.addView(Ui.text(a, title.toString(), 20, t.text, true));
        if (message != null) {
            TextView m = Ui.text(a, message.toString(), 14, t.sub, false);
            m.setPadding(0, Ui.dp(a, 10), 0, 0);
            m.setLineSpacing(0, 1.15f);
            card.addView(m);
        }
        if (view != null) {
            tint(view);
            if (view.getParent() instanceof ViewGroup) ((ViewGroup) view.getParent()).removeView(view);
            LinearLayout.LayoutParams vp = new LinearLayout.LayoutParams(-1, -2);
            vp.topMargin = Ui.dp(a, 12);
            card.addView(view, vp);
        }
        if (items != null) {
            LinearLayout list = new LinearLayout(a);
            list.setOrientation(LinearLayout.VERTICAL);
            for (int i = 0; i < items.length; i++) {
                final int idx = i;
                TextView row = Ui.text(a, items[i].toString(), 16, t.text, false);
                row.setPadding(Ui.dp(a, 14), Ui.dp(a, 14), Ui.dp(a, 14), Ui.dp(a, 14));
                row.setBackground(Ui.round(a, t.field, Ui.R_FIELD));
                row.setClickable(true);
                row.setOnClickListener(v -> { d.dismiss(); if (itemClick != null) itemClick.onClick(d, idx); });
                LinearLayout.LayoutParams rp = new LinearLayout.LayoutParams(-1, -2);
                rp.topMargin = Ui.dp(a, 8);
                list.addView(row, rp);
            }
            ScrollView sv = new ScrollView(a);
            sv.setVerticalScrollBarEnabled(false);
            sv.addView(list);
            LinearLayout.LayoutParams sp = new LinearLayout.LayoutParams(-1, -2);
            sp.topMargin = Ui.dp(a, 6);
            card.addView(sv, sp);
        }
        if (posText != null || negText != null || neuText != null) {
            LinearLayout row = new LinearLayout(a);
            row.setGravity(Gravity.END | Gravity.CENTER_VERTICAL);
            if (neuText != null) row.addView(button(neuText.toString(), false, d, neu));
            if (negText != null) row.addView(button(negText.toString(), false, d, neg));
            if (posText != null) row.addView(button(posText.toString(), true, d, pos));
            LinearLayout.LayoutParams rp = new LinearLayout.LayoutParams(-1, -2);
            rp.topMargin = Ui.dp(a, 18);
            card.addView(row, rp);
        }

        d.setContentView(card);
        Window w = d.getWindow();
        if (w != null) {
            w.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
            w.setDimAmount(0.6f);
            int width = Math.min(a.getResources().getDisplayMetrics().widthPixels - Ui.dp(a, 32), Ui.dp(a, maxWidth));
            w.setLayout(width, ViewGroup.LayoutParams.WRAP_CONTENT);
            w.setSoftInputMode(android.view.WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        }
        d.show();
        return d;
    }

    private TextView button(String s, boolean primary, final Dialog d, final DialogInterface.OnClickListener l) {
        TextView b = Ui.text(a, s, 14, primary ? t.on : t.acc, true);
        b.setGravity(Gravity.CENTER);
        b.setPadding(Ui.dp(a, 20), 0, Ui.dp(a, 20), 0);
        b.setBackground(Ui.round(a, primary ? t.strong : t.field, Ui.R_BTN));       // one shape for every button
        b.setClickable(true);
        b.setOnClickListener(v -> { d.dismiss(); if (l != null) l.onClick(d, primary ? DialogInterface.BUTTON_POSITIVE : DialogInterface.BUTTON_NEGATIVE); });
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-2, Ui.dp(a, 40));
        lp.leftMargin = Ui.dp(a, 8);
        b.setLayoutParams(lp);
        return b;
    }
}

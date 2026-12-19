package com.wolfcore.engine;

import android.content.Context;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.widget.LinearLayout;
import android.widget.TextView;

/**
 * The keyboard of the engine: a full PC layout (Esc, F1-F12, digits, letters, Tab, Ctrl, Shift, Alt, arrows, Home, End...)
 * instead of the phone's keyboard, which has no arrows or function keys. Every key sends a real key event (so binds work),
 * and keys that type something also send the character (console, chat, menus). Shift, Ctrl and Alt latch for the next key.
 */
final class GameKeyboard extends LinearLayout {
    interface Sink {
        void key(int androidKeyCode, boolean down);
        void text(String s);
        void close();
    }

    private static final int SHIFT = KeyEvent.KEYCODE_SHIFT_LEFT, CTRL = KeyEvent.KEYCODE_CTRL_LEFT, ALT = KeyEvent.KEYCODE_ALT_LEFT;

    private final Sink sink;
    private final Ui.Theme t;
    private boolean shift, ctrl, alt;
    private final java.util.ArrayList<TextView> shiftable = new java.util.ArrayList<>();
    private final java.util.ArrayList<String[]> shiftLabels = new java.util.ArrayList<>();
    private TextView shiftKey, ctrlKey, altKey;

    GameKeyboard(Context c, Ui.Theme theme, Sink sink) {
        super(c);
        this.t = theme;
        this.sink = sink;
        setOrientation(VERTICAL);
        int p = Ui.dp(c, 6);
        setPadding(p, p, p, p);
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(0xF2101418);
        float r = Ui.dp(c, 18);
        bg.setCornerRadii(new float[]{r, r, r, r, 0, 0, 0, 0});
        bg.setStroke(Ui.dp(c, 1), 0x33FFFFFF);
        setBackground(bg);

        // function row
        LinearLayout f = row(c, 30);
        key(f, "Esc", null, KeyEvent.KEYCODE_ESCAPE, null, null, 1.4f);
        for (int i = 1; i <= 12; i++) key(f, "F" + i, null, KeyEvent.KEYCODE_F1 + i - 1, null, null, 1f);
        close(f, 1.4f);

        LinearLayout r1 = row(c, 36);
        key(r1, "`", "~", KeyEvent.KEYCODE_GRAVE, "`", "~", 1f);
        String n = "1234567890", ns = "!@#$%^&*()";
        for (int i = 0; i < 10; i++)
            key(r1, n.substring(i, i + 1), ns.substring(i, i + 1), i == 9 ? KeyEvent.KEYCODE_0 : KeyEvent.KEYCODE_1 + i, n.substring(i, i + 1), ns.substring(i, i + 1), 1f);
        key(r1, "-", "_", KeyEvent.KEYCODE_MINUS, "-", "_", 1f);
        key(r1, "=", "+", KeyEvent.KEYCODE_EQUALS, "=", "+", 1f);
        key(r1, "\u232B", null, KeyEvent.KEYCODE_DEL, null, null, 2f, true);

        LinearLayout r2 = row(c, 36);
        key(r2, "Tab", null, KeyEvent.KEYCODE_TAB, null, null, 1.5f);
        letters(r2, "qwertyuiop");
        key(r2, "[", "{", KeyEvent.KEYCODE_LEFT_BRACKET, "[", "{", 1f);
        key(r2, "]", "}", KeyEvent.KEYCODE_RIGHT_BRACKET, "]", "}", 1f);
        key(r2, "\\", "|", KeyEvent.KEYCODE_BACKSLASH, "\\", "|", 1.5f);

        LinearLayout r3 = row(c, 36);
        ctrlKey = mod(r3, "Ctrl", CTRL, 1.75f);
        letters(r3, "asdfghjkl");
        key(r3, ";", ":", KeyEvent.KEYCODE_SEMICOLON, ";", ":", 1f);
        key(r3, "'", "\"", KeyEvent.KEYCODE_APOSTROPHE, "'", "\"", 1f);
        key(r3, "Enter", null, KeyEvent.KEYCODE_ENTER, null, null, 2.25f);

        LinearLayout r4 = row(c, 36);
        shiftKey = mod(r4, "Shift", SHIFT, 2.25f);
        letters(r4, "zxcvbnm");
        key(r4, ",", "<", KeyEvent.KEYCODE_COMMA, ",", "<", 1f);
        key(r4, ".", ">", KeyEvent.KEYCODE_PERIOD, ".", ">", 1f);
        key(r4, "/", "?", KeyEvent.KEYCODE_SLASH, "/", "?", 1f);
        key(r4, "\u2191", null, KeyEvent.KEYCODE_DPAD_UP, null, null, 1f, true);
        key(r4, "Del", null, KeyEvent.KEYCODE_FORWARD_DEL, null, null, 1.75f, true);

        LinearLayout r5 = row(c, 36);
        altKey = mod(r5, "Alt", ALT, 1.5f);
        key(r5, "Space", null, KeyEvent.KEYCODE_SPACE, " ", " ", 6.5f);
        key(r5, "\u2190", null, KeyEvent.KEYCODE_DPAD_LEFT, null, null, 1f, true);
        key(r5, "\u2193", null, KeyEvent.KEYCODE_DPAD_DOWN, null, null, 1f, true);
        key(r5, "\u2192", null, KeyEvent.KEYCODE_DPAD_RIGHT, null, null, 1f, true);
        key(r5, "Home", null, KeyEvent.KEYCODE_MOVE_HOME, null, null, 1f, true);
        key(r5, "End", null, KeyEvent.KEYCODE_MOVE_END, null, null, 1f, true);
        key(r5, "PgUp", null, KeyEvent.KEYCODE_PAGE_UP, null, null, 1f, true);
        key(r5, "PgDn", null, KeyEvent.KEYCODE_PAGE_DOWN, null, null, 1f, true);
    }

    private LinearLayout row(Context c, int heightDp) {
        LinearLayout r = new LinearLayout(c);
        LayoutParams lp = new LayoutParams(-1, Ui.dp(c, heightDp));
        lp.topMargin = Ui.dp(c, 3);
        addView(r, lp);
        return r;
    }

    private void letters(LinearLayout row, String s) {
        for (int i = 0; i < s.length(); i++) {
            char ch = s.charAt(i);
            String up = String.valueOf(Character.toUpperCase(ch));
            key(row, up, up, KeyEvent.KEYCODE_A + (ch - 'a'), String.valueOf(ch), up, 1f);
        }
    }

    private GradientDrawable face(int color) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(color);
        g.setCornerRadius(Ui.dp(getContext(), 8));
        return g;
    }

    private TextView cap(LinearLayout row, String label, float weight) {
        Context c = getContext();
        TextView k = Ui.text(c, label, label.length() <= 2 ? 16 : 12, 0xFFFFFFFF, true);
        k.setGravity(Gravity.CENTER);
        k.setSingleLine(true);
        k.setBackground(face(0x33FFFFFF));
        LayoutParams lp = new LayoutParams(0, -1, weight);
        lp.leftMargin = lp.rightMargin = Ui.dp(c, 2);
        row.addView(k, lp);
        return k;
    }

    private void press(TextView k, boolean on) {
        k.setBackground(face(on ? ((t.acc & 0x00FFFFFF) | 0xCC000000) : 0x33FFFFFF));
    }

    private void latchLook(TextView k, boolean on) {
        k.setBackground(face(on ? ((t.acc & 0x00FFFFFF) | 0xAA000000) : 0x33FFFFFF));
    }

    /** One key. text / shiftText: what it types (null = only a key event). repeat: holding sends the key again. */
    private void key(LinearLayout row, String label, String shiftLabel, final int code, final String text, final String shiftText,
                     float weight) { key(row, label, shiftLabel, code, text, shiftText, weight, false); }

    private void key(LinearLayout row, String label, String shiftLabel, final int code, final String text, final String shiftText,
                     float weight, final boolean repeatKey) {
        final TextView k = cap(row, label, weight);
        if (shiftLabel != null && !shiftLabel.equals(label)) { shiftable.add(k); shiftLabels.add(new String[]{label, shiftLabel}); }
        final android.os.Handler h = getHandler() != null ? getHandler() : new android.os.Handler(android.os.Looper.getMainLooper());
        k.setOnTouchListener(new View.OnTouchListener() {
            private Runnable again;
            @Override public boolean onTouch(View v, MotionEvent e) {
                switch (e.getActionMasked()) {
                    case MotionEvent.ACTION_DOWN:
                        press(k, true);
                        sink.key(code, true);
                        if (text != null && !ctrl && !alt) sink.text(shift ? shiftText : text);
                        // holding repeats: the typed character for keys that type, the key itself for arrows, Backspace...
                        if (text != null || repeatKey) {
                            again = new Runnable() {
                                @Override public void run() {
                                    if (text != null) { if (!ctrl && !alt) sink.text(shift ? shiftText : text); }
                                    else { sink.key(code, false); sink.key(code, true); }
                                    h.postDelayed(this, 70);
                                }
                            };
                            h.postDelayed(again, 380);
                        }
                        return true;
                    case MotionEvent.ACTION_UP:
                    case MotionEvent.ACTION_CANCEL:
                        press(k, false);
                        if (again != null) h.removeCallbacks(again);
                        sink.key(code, false);
                        releaseLatched();
                        return true;
                    default:
                        return true;
                }
            }
        });
    }

    /** Shift / Ctrl / Alt: tap to latch for the next key, tap again to release. */
    private TextView mod(LinearLayout row, String label, final int code, float weight) {
        final TextView k = cap(row, label, weight);
        k.setOnTouchListener((v, e) -> {
            if (e.getActionMasked() != MotionEvent.ACTION_DOWN) return true;
            boolean now;
            if (code == SHIFT) { shift = !shift; now = shift; refreshShift(); }
            else if (code == CTRL) { ctrl = !ctrl; now = ctrl; }
            else { alt = !alt; now = alt; }
            latchLook(k, now);
            sink.key(code, now);
            return true;
        });
        return k;
    }

    private void releaseLatched() {
        if (shift) { shift = false; sink.key(SHIFT, false); latchLook(shiftKey, false); refreshShift(); }
        if (ctrl) { ctrl = false; sink.key(CTRL, false); latchLook(ctrlKey, false); }
        if (alt) { alt = false; sink.key(ALT, false); latchLook(altKey, false); }
    }

    /** Shows the shifted symbols on the keys while Shift is latched. */
    private void refreshShift() {
        for (int i = 0; i < shiftable.size(); i++) shiftable.get(i).setText(shiftLabels.get(i)[shift ? 1 : 0]);
    }

    private void close(LinearLayout row, float weight) {
        TextView k = cap(row, "Hide", weight);
        k.setTextColor(t.acc);
        k.setOnClickListener(v -> sink.close());
    }

    /** Lets go of everything that is latched (when the keyboard is closed). */
    void reset() { releaseLatched(); }
}

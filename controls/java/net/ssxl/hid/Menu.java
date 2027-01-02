package net.ssxl.hid;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Rect;
import android.graphics.Typeface;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;

import java.util.Locale;

/**
 * Ctrl+Home: the PC game's menus (Controller Setup, Mouse Settings, Foot and Vehicle Controls), drawn on a 1920x1080
 * sheet as on the PC and fitted to the screen.
 */
final class Menu extends View {
    private static final int BLUE = Color.rgb(172, 203, 241), DIM = Color.rgb(74, 90, 108),
            PANEL = Color.rgb(20, 40, 60);
    private static final int ROOT = 0, SETUP = 1, MOUSE = 2, FOOT = 3, CAR = 4, MOD = 5;
    private static final int BARS = 16;

    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Runnable close;
    private int page = ROOT, at;
    private boolean waiting;  // for the key to bind to row `at`
    private float scale = 1, left, top;
    private final Rect bounds = new Rect();
    private final Face gothic, item, big, row, key, hint;
    private final Bitmap mouseArt, setupArt;

    Menu(Context context, Runnable close) {
        super(context);
        this.close = close;
        setFocusable(false);
        gothic = new Face("sa-gothic.ttf", Typeface.create(Typeface.SERIF, Typeface.BOLD_ITALIC), 70,
                "Mouse Settings", 605, paint);
        Typeface plain = Typeface.create("sans-serif", Typeface.BOLD);
        item = new Face("sa-menu.ttf", plain, 27, "MOUSE SENSITIVITY", 714, paint);
        big = new Face("sa-menu.ttf", plain, 27, "BACK", 173, paint);
        row = new Face("sa-menu.ttf", plain, 16, "PREVIOUS WEAPON/TARGET", 534, paint);
        hint = new Face("sa-menu.ttf", plain, 18, "CLICK LMB / RETURN - CHANGE", 576, paint);
        key = new Face("sa-text.ttf", plain, 16, "MS WHEEL DN", 161, paint);
        mouseArt = BitmapFactory.decodeFile(HidView.folder() + "art_mouse.png");
        setupArt = BitmapFactory.decodeFile(HidView.folder() + "art_setup.png");
    }

    private boolean controls() {
        return page == FOOT || page == CAR;
    }

    private String[] items() {
        switch (page) {
            case ROOT: return new String[] {"MOUSE SETTINGS", "CONTROLLER SETUP", "MOD SETTINGS"};
            case SETUP: return new String[] {"FOOT CONTROLS", "VEHICLE CONTROLS"};
            case MOUSE: return new String[] {"MOUSE SENSITIVITY", "INVERT MOUSE VERTICALLY", "STEER WITH MOUSE",
                    "FLY WITH MOUSE"};
            default: return new String[] {"HIDE TOUCH BUTTONS", "FREE CAMERA", "CAMERA LOW ANGLE LIMIT",
                    "BLOCK TOUCH SCREEN"};
        }
    }

    private static final int[] MOUSE_SET = {0, 1, 6, 7};
    private static final int[] MOD_SET = {2, 3, 4, 5};

    private int count() {
        return controls() ? HidView.rows(page - FOOT) : items().length;
    }

    // ------------------------------------------------------------------ drawing
    // Every place and size below is measured on 1920x1080 screenshots of the PC game.
    private float rowY(int i) {
        if (controls()) return 181 + i * rowHeight();
        return page == MOUSE || page == MOD ? 338 + i * 72.4f : 483 + i * 72;
    }

    // the PC spreads the rows of a list over the same height
    private float rowHeight() {
        return (940f - 181) / Math.max(1, HidView.rows(page - FOOT) - 1) * (HidView.rows(page - FOOT) > 23 ? 0.99f : 1);
    }

    private float backY() {
        return controls() ? 1014 : page == MOUSE || page == MOD ? 724 : page == SETUP ? 676 : 748;
    }

    /** One of the game's fonts, sized by the height of a capital and widened to what a line measures on the PC. */
    private static final class Face {
        final Typeface type;
        float size, wide = 1;

        Face(String file, Typeface other, float cap, String sample, float width, Paint p) {
            Typeface t = null;
            try {
                t = Typeface.createFromFile(HidView.folder() + "fonts/" + file);
            } catch (RuntimeException e) {
                HidView.note("font " + file + ": " + e);
            }
            type = t != null ? t : other;
            Rect r = new Rect();
            p.setTypeface(type);
            p.setTextScaleX(1);
            p.setTextSize(100);
            p.getTextBounds("H", 0, 1, r);
            size = 100f * cap / Math.max(1, r.height());
            p.setTextSize(size);
            wide = width / Math.max(1, p.measureText(sample));
        }
    }

    private void use(Face f) {
        paint.setStyle(Paint.Style.FILL);
        paint.setTypeface(f.type);
        paint.setTextSize(f.size);
        paint.setTextScaleX(f.wide);
    }

    private float cap(Face f) {
        use(f);
        paint.getTextBounds("H", 0, 1, bounds);
        return bounds.height();
    }

    // y is the middle of the capitals
    private void text(Canvas c, Face f, String s, float x, float y, int color, Paint.Align align) {
        float half = cap(f) / 2;
        paint.setTextAlign(align);
        paint.setColor(color);
        c.drawText(s, x, y + half, paint);
    }

    private void heading(Canvas c, String s, float x, Paint.Align align) {
        use(gothic);
        paint.setTextAlign(align);
        paint.setColor(BLUE);
        c.drawText(s, x, controls() ? 97 : 154, paint);
    }

    // the PC's pointer to the chosen row; y is the middle of the row
    private void marker(Canvas c, float x, float y) {
        Path p = new Path();
        p.moveTo(x, y - 30);
        p.quadTo(x + 4, y - 17, x + 10, y - 14);
        p.lineTo(x + 6, y - 8);
        p.quadTo(x + 18, y - 12, x + 31, y - 3);
        p.quadTo(x + 18, y + 7, x + 6, y + 3);
        p.quadTo(x + 9, y + 16, x, y + 53);
        p.quadTo(x - 9, y + 16, x - 6, y + 3);
        p.quadTo(x - 18, y + 7, x - 31, y - 3);
        p.quadTo(x - 18, y - 12, x - 6, y - 8);
        p.lineTo(x - 10, y - 14);
        p.quadTo(x - 4, y - 17, x, y - 30);
        p.close();
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(Color.rgb(140, 165, 205));
        c.drawPath(p, paint);
    }

    // The PC's picture in the top right corner, if the player put one next to the settings: nothing of the game's art is
    // carried by the mod.
    private void art(Canvas c) {
        if (page != MOUSE && page != SETUP) return;
        Bitmap b = page == MOUSE ? mouseArt : setupArt;
        if (b != null) c.drawBitmap(b, 1920 - b.getWidth(), 0, paint);
    }

    @Override
    protected void onDraw(Canvas c) {
        scale = Math.min(getWidth() / 1920f, getHeight() / 1080f);
        left = (getWidth() - 1920 * scale) / 2;
        top = (getHeight() - 1080 * scale) / 2;
        c.drawColor(Color.BLACK);
        c.translate(left, top);
        c.scale(scale, scale);
        paint.setColor(Color.WHITE);
        art(c);
        String[] heads = {"Options", "Controller Setup", "Mouse Settings", "Foot Controls", "Vehicle Controls",
                "Mod Settings"};
        heading(c, heads[page], page == SETUP ? 133 : 120, Paint.Align.LEFT);
        if (controls()) drawControls(c);
        else drawList(c);
        text(c, controls() ? big : item, "BACK", controls() ? 169 : 959, backY(), at == count() ? BLUE : DIM,
                Paint.Align.CENTER);
    }

    private void drawList(Canvas c) {
        String[] items = items();
        boolean values = page == MOUSE || page == MOD;
        for (int i = 0; i < items.length; i++) {
            int color = i == at ? BLUE : DIM;
            float y = rowY(i);
            if (values) {
                text(c, item, items[i], 122, y, color, Paint.Align.LEFT);
                if (i == at) marker(c, 61, y - 3);
                drawValue(c, (page == MOUSE ? MOUSE_SET : MOD_SET)[i], y, color);
            } else {
                text(c, item, items[i], 958, y, color, Paint.Align.CENTER);
                if (i == at) marker(c, 958 - paint.measureText(items[i]) / 2 - 60, y - 1);
            }
        }
        if (values) text(c, hint, "LEFT / RIGHT / MOUSEWHEEL - ADJUST", 1830, 1045, Color.WHITE, Paint.Align.RIGHT);
        else if (page == ROOT) text(c, hint, "CTRL + HOME - CLOSE", 1830, 1045, Color.WHITE, Paint.Align.RIGHT);
    }

    private void drawValue(Canvas c, int setting, float y, int color) {
        float v = HidView.get(setting);
        if (setting == 0) {
            int lit = Math.round((v - 0.2f) / 3.8f * (BARS - 1)) + 1;
            paint.setStyle(Paint.Style.FILL);
            for (int i = 0; i < BARS; i++) {
                float x = 1559 + i * 15, h = 10 + i * 2.4f, bottom = y + 12;
                paint.setColor(Color.rgb(20, 20, 20));
                c.drawRect(x + 5, bottom - h + 5, x + 12, bottom + 5, paint);
                paint.setColor(i < lit ? BLUE : DIM);
                c.drawRect(x, bottom - h, x + 7, bottom, paint);
            }
            return;
        }
        String s = setting == 4 ? String.format(Locale.US, "%.0f", v) : v != 0 ? "ON" : "OFF";
        text(c, item, s, 1796, y, color, Paint.Align.RIGHT);
    }

    private void drawControls(Canvas c) {
        heading(c, "Mouse + Keys", 1808, Paint.Align.RIGHT);
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(PANEL);
        c.drawRect(49, 121, 1872, 960, paint);
        int p = page - FOOT;
        for (int i = 0; i < count(); i++) {
            float y = rowY(i);
            if (i == at) {
                paint.setStyle(Paint.Style.FILL);
                paint.setColor(waiting ? Color.rgb(230, 190, 90) : BLUE);
                c.drawRect(627, y - 12, 1872, y + 12, paint);
            }
            text(c, row, HidView.title(p, i), 98, y, i == at ? BLUE : DIM, Paint.Align.LEFT);
            if (i == at && waiting) {
                text(c, key, "PRESS A KEY", 651, y, Color.BLACK, Paint.Align.LEFT);
                continue;
            }
            int x = 0;
            for (int s = 0; s < 3; s++) {
                int code = HidView.bound(p, i, s);
                if (code != 0) text(c, key, HidView.name(code), 651 + 180 * x++, y, Color.WHITE, Paint.Align.LEFT);
            }
        }
        text(c, big, "DEFAULT", 500, 1014, at == count() + 1 ? BLUE : DIM, Paint.Align.CENTER);
        text(c, hint, "BACKSPACE - CLEAR", 1842, 1019, Color.WHITE, Paint.Align.RIGHT);
        text(c, hint, "CLICK LMB / RETURN - CHANGE", 1828, 1045, Color.WHITE, Paint.Align.RIGHT);
    }

    // ------------------------------------------------------------------ actions
    private void open(int next) {
        page = next;
        at = 0;
        waiting = false;
    }

    void back() {
        if (waiting) waiting = false;
        else if (page == ROOT) close.run();
        else open(controls() ? SETUP : ROOT);
        invalidate();
    }

    private void adjust(int way) {
        if (page != MOUSE && page != MOD || at >= count()) return;
        int setting = (page == MOUSE ? MOUSE_SET : MOD_SET)[at];
        float v = HidView.get(setting);
        if (setting == 0) v = Math.max(0.2f, Math.min(4f, v + way * 3.8f / (BARS - 1)));
        else if (setting == 4) v = Math.max(0f, Math.min(70f, v + way * 5));
        else v = v != 0 ? 0 : 1;
        HidView.set(setting, v);
    }

    private void choose() {
        if (at == count()) {
            back();
        } else if (controls() && at == count() + 1) {
            HidView.defaults();
        } else if (controls()) {
            waiting = true;
        } else if (page == ROOT) {
            open(at == 0 ? MOUSE : at == 1 ? SETUP : MOD);
        } else if (page == SETUP) {
            open(at == 0 ? FOOT : CAR);
        } else {
            adjust(1);
        }
    }

    private void take(int code) {
        HidView.bind(page - FOOT, at, code);
        waiting = false;
    }

    // a mouse's right button that came as a Back key: the button to bind, or nothing
    void rightButton() {
        if (waiting) take(1002);
        invalidate();
    }

    void key(int code) {
        if (waiting) {
            if (code != KeyEvent.KEYCODE_ESCAPE) take(code);
            else waiting = false;
        } else if (code == KeyEvent.KEYCODE_ESCAPE) {
            back();
        } else if (code == KeyEvent.KEYCODE_DPAD_UP || code == KeyEvent.KEYCODE_DPAD_DOWN) {
            int n = count() + (controls() ? 2 : 1);
            at = (at + (code == KeyEvent.KEYCODE_DPAD_UP ? n - 1 : 1)) % n;
        } else if (code == KeyEvent.KEYCODE_DPAD_LEFT) {
            adjust(-1);
        } else if (code == KeyEvent.KEYCODE_DPAD_RIGHT) {
            adjust(1);
        } else if (code == KeyEvent.KEYCODE_ENTER || code == KeyEvent.KEYCODE_NUMPAD_ENTER) {
            choose();
        } else if (code == KeyEvent.KEYCODE_DEL && controls() && at < count()) {
            HidView.bind(page - FOOT, at, 0);
        }
        invalidate();
    }

    // ------------------------------------------------------------------ mouse and finger
    private int rowAt(float x, float y) {
        x = (x - left) / scale;
        y = (y - top) / scale;
        if (controls()) {
            if (Math.abs(y - 1014) < 35) return x < 330 ? count() : x < 680 ? count() + 1 : -1;
            for (int i = 0; i < count(); i++)
                if (Math.abs(y - rowY(i)) <= rowHeight() / 2) return i;
            return -1;
        }
        if (Math.abs(y - backY()) < 36) return count();
        for (int i = 0; i < count(); i++)
            if (Math.abs(y - rowY(i)) <= 36) return i;
        return -1;
    }

    private static int buttonCode(int button) {
        if (button == MotionEvent.BUTTON_SECONDARY) return 1002;
        if (button == MotionEvent.BUTTON_TERTIARY) return 1003;
        return 1001;
    }

    @Override
    public boolean onTouchEvent(MotionEvent e) {
        if (e.getActionMasked() != MotionEvent.ACTION_DOWN) return true;
        if (waiting) {
            take(buttonCode(e.getButtonState()));
        } else {
            int row = rowAt(e.getX(), e.getY());
            if (row >= 0 && (e.getButtonState() & MotionEvent.BUTTON_SECONDARY) == 0) {
                at = row;
                choose();
            }
        }
        invalidate();
        return true;
    }

    @Override
    public boolean onHoverEvent(MotionEvent e) {
        int row = rowAt(e.getX(), e.getY());
        if (!waiting && row >= 0 && row != at) {
            at = row;
            invalidate();
        }
        return true;
    }

    @Override
    public boolean onGenericMotionEvent(MotionEvent e) {
        if ((e.getSource() & InputDevice.SOURCE_MOUSE) != InputDevice.SOURCE_MOUSE) return false;
        if (e.getActionMasked() == MotionEvent.ACTION_SCROLL) {
            int way = e.getAxisValue(MotionEvent.AXIS_VSCROLL) > 0 ? 1 : -1;
            if (waiting) take(way > 0 ? 1004 : 1005);
            else adjust(way);
            invalidate();
        }
        return true;
    }
}

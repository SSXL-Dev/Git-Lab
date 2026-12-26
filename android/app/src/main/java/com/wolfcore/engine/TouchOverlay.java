package com.wolfcore.engine;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.DashPathEffect;
import android.graphics.Paint;
import android.util.SparseArray;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;

import org.libsdl.app.SDLActivity;

/**
 * On-screen controls drawn over the SDL surface.
 *   stick   : floating (or fixed) joystick   -> W A S D
 *   look    : drag anywhere else             -> mouse look (relative motion)
 *   buttons : fire, jump, duck, use, reload, run, lean, weapon alt/prev/next, menu
 * Every element can be moved, resized or hidden in the layout editor (in-game, MainActivity),
 * which uses this same view in edit mode. In game it is only visible during gameplay; in menus
 * touches go straight to SDL (SDL turns them into mouse clicks).
 */
final class TouchOverlay extends View {

    /** One element of the layout. rx/ry are dp offsets of its center; negative = from the right/bottom edge. */
    static final class El {
        final String id, label; final float r; final int key;   // key: Android keycode, -1 mouse1, -2 joystick, -3 look pad
        final float defX, defY;
        float rx, ry, scale = 1f, defScale = 1f; boolean visible = true;
        float zw = 1f, zh = 1f;                             // pads: part of their half of the screen (width, height)
        boolean square() { return key == -3; }              // the look pad
        boolean down; int pointer = -1;
        El(String id, String label, float x, float y, float r, int key) {
            this.id = id; this.label = label; this.defX = x; this.defY = y; this.r = r; this.key = key;
            rx = x; ry = y;
        }
        El sized(float s) { defScale = scale = s; return this; }
        void reset() { rx = defX; ry = defY; scale = defScale; zw = zh = 1f; visible = true; }
    }

    /** The buttons of one game. Every game (SP, MP, Co-op) has its own set and its own saved layout. */
    static El[] defaults(String game) {
        java.util.ArrayList<El> l = new java.util.ArrayList<>();
        // the same arrangement in every game: fire and the soldiers at the right thumb, the menu and weapons
        // above them, movement and lean at the left, small buttons in the top left corner
        l.add(new El("stick",  "MOVE",    100,   -80, 54, -2));
        l.add(new El("look",   "LOOK",   -330,   150, 30, -3));
        l.add(new El("fire",   "FIRE",    -74,   -84, 44, -1));
        l.add(new El("jump",   "JUMP",    -74,  -176, 28, KeyEvent.KEYCODE_SPACE));
        l.add(new El("use",    "USE",    -158,  -150, 26, KeyEvent.KEYCODE_E));
        l.add(new El("duck",   "DUCK",   -166,   -68, 26, KeyEvent.KEYCODE_C));
        l.add(new El("reload", "RELOAD",  -236,  -112, 24, KeyEvent.KEYCODE_R));
        l.add(new El("run",    "RUN",    -232,   -38, 24, KeyEvent.KEYCODE_SHIFT_LEFT));
        l.add(new El("alt",    "ALT",    -120,   100, 22, KeyEvent.KEYCODE_G));
        l.add(new El("prev",   "<",       -40,   100, 19, KeyEvent.KEYCODE_LEFT_BRACKET));
        l.add(new El("next",   ">",       -40,    40, 19, KeyEvent.KEYCODE_RIGHT_BRACKET));
        l.add(new El("menu",   "MENU",    48,    36, 19, KeyEvent.KEYCODE_ESCAPE));
        l.add(new El("leanl",  "\u25C1",    60,  -180, 22, KeyEvent.KEYCODE_Q));
        l.add(new El("leanr",  "\u25B7",   140,  -180, 22, KeyEvent.KEYCODE_X));
        if ("sp".equals(game)) {
            // campaign: objectives, zoom, quick save and load, kick
            l.add(new El("scores", "Goals",       48,    84, 19, KeyEvent.KEYCODE_TAB));
            l.add(new El("zoom",   "Zoom",       96,    84, 19, KeyEvent.KEYCODE_Z));
            l.add(new El("save",   "Save",        48,   132, 19, KeyEvent.KEYCODE_F5));
            l.add(new El("load",   "Load",       96,   132, 19, KeyEvent.KEYCODE_F9));
            l.add(new El("kick",   "Kick",     -300,   -74, 19, KeyEvent.KEYCODE_F));
        } else {
            // online and co-op: scoreboard, chat, zoom, kick
            l.add(new El("scores", "Score",       48,    84, 19, KeyEvent.KEYCODE_TAB));
            l.add(new El("chat",   "Chat",       96,    84, 19, KeyEvent.KEYCODE_T));
            l.add(new El("zoom",   "Zoom",      144,    84, 19, KeyEvent.KEYCODE_Z));
            l.add(new El("kick",   "Kick",     -300,   -74, 19, KeyEvent.KEYCODE_F));
        }
        return l.toArray(new El[0]);
    }

    // -------------------------------------------------------------- saved layout (one file per game)
    /** Documents/WolfCore-Engine/<game>/config/touch.layout, next to the engine's own config. */
    static java.io.File layoutFile(Context c, String game) {
        return new java.io.File(ConfigSync.dir(game), "touch.layout");
    }

    private static String encode(El[] els) {
        StringBuilder sb = new StringBuilder("#v6\n");
        for (El e : els)
            sb.append(e.id).append(':').append(e.rx).append(':').append(e.ry).append(':')
              .append(e.scale).append(':').append(e.visible ? 1 : 0).append(':')
              .append(e.zw).append(':').append(e.zh).append('\n');
        return sb.toString();
    }

    private static boolean wasDefault(String id, float x, float y) {
        String[] old = {"menu:420:160", "kick:340:-40", "scores:60:80", "chat:100:80", "zoom:140:80", "zoom:100:80",
                        "save:60:120", "load:100:120"};
        return java.util.Arrays.asList(old).contains(id + ":" + Math.round(x) + ":" + Math.round(y));
    }

    private static void apply(String s, El[] els) {
        for (String part : s.split("[;\\n]")) {
            String[] f = part.trim().split(":");
            if (f.length < 5) continue;
            for (El e : els) if (e.id.equals(f[0])) {
                try {
                    // a button still where the old arrangement put it moves to its new place
                    if (wasDefault(e.id, Float.parseFloat(f[1]), Float.parseFloat(f[2]))) continue;
                    e.rx = Float.parseFloat(f[1]); e.ry = Float.parseFloat(f[2]);
                    e.scale = Float.parseFloat(f[3]); e.visible = "1".equals(f[4]);
                    if (f.length > 6) { e.zw = Float.parseFloat(f[5]); e.zh = Float.parseFloat(f[6]); }
                } catch (NumberFormatException ignored) { }
            }
        }
    }

    /** Reads this game's layout. A missing file (deleted, first start) is created with the defaults of the game. */
    static void load(Context c, String game, El[] els) {
        String s = null;
        boolean files = false;
        try {
            files = GameFiles.hasStorageAccess(c);
            if (files) {
                java.io.File f = layoutFile(c, game);
                if (f.isFile()) s = new String(java.nio.file.Files.readAllBytes(f.toPath()), "UTF-8");
            }
        } catch (Throwable ignored) { }
        if (s != null && !s.startsWith("#v6")) s = null;     // layout of an older arrangement: start from the new defaults
        if (s == null || s.trim().isEmpty()) {
            // no file: with storage access that means "deleted / first start" -> the game's defaults are written;
            // without storage access the copy kept inside the app is used
            s = files ? "" : Prefs.layout(c, game);
            if (!s.isEmpty() && !s.startsWith("#v6")) s = "";
            if (s.isEmpty()) { persist(c, game, els); return; }
        }
        apply(s, els);
    }

    static void persist(Context c, String game, El[] els) {
        String s = encode(els);
        Prefs.setLayout(c, game, s);
        try {
            if (!GameFiles.hasStorageAccess(c)) return;
            java.io.File f = layoutFile(c, game);
            f.getParentFile().mkdirs();
            try (java.io.FileOutputStream os = new java.io.FileOutputStream(f)) { os.write(s.getBytes("UTF-8")); }
        } catch (Throwable ignored) { }
    }

    /** Back to the default buttons of this game (also removes the saved file). */
    static void resetLayout(Context c, String game) {
        Prefs.setLayout(c, game, "");
        try { layoutFile(c, game).delete(); } catch (Throwable ignored) { }
    }

    interface Listener { void onSelect(El e); }

    private final float dp;
    private float sizeK, lookScale;
    private float alphaK;
    private boolean gameplay, haptics = true;
    private final int accent;
    private final boolean invertY;
    private boolean edit;
    private final String game;
    private final El[] els;
    private El stick, look, selected;
    private int moveType, lookType;                   // from the settings: see Prefs.MOVE_NAMES / LOOK_NAMES
    private Listener listener;

    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint line = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint text = new Paint(Paint.ANTI_ALIAS_FLAG);

    // pointer id -> role
    private static final int ROLE_STICK = 1, ROLE_LOOK = 2, ROLE_BTN = 3, ROLE_DRAG = 4;
    private final SparseArray<Integer> roles = new SparseArray<>();
    private final SparseArray<float[]> last = new SparseArray<>();
    private int stickPointer = -1;
    private float stickX, stickY, stickDX, stickDY;
    private int mouseState;                         // mouse buttons currently held (bit 0 = left)
    private final boolean[] wasd = new boolean[4]; // W A S D
    private static final int[] WASD_KEYS = {
        KeyEvent.KEYCODE_W, KeyEvent.KEYCODE_A, KeyEvent.KEYCODE_S, KeyEvent.KEYCODE_D };

    TouchOverlay(Context c, String game) { this(c, game, false); }

    /** Re-reads the saved layout (after the editor was used in game). */
    void reloadLayout() {
        load(getContext(), game, els);
        for (El e : els) { if (e.key == -2) stick = e; if (e.key == -3) look = e; }
        invalidate();
    }

    /** Saves the buttons of this game. */
    void persist() { persist(getContext(), game, els); }

    TouchOverlay(Context c, String game, boolean edit) {
        super(c);
        this.game = game;
        this.els = defaults(game);
        this.edit = edit;
        dp = c.getResources().getDisplayMetrics().density;
        sizeK = Prefs.touchSize(c) / 100f;
        lookScale = 1.6f * Prefs.touchLook(c) / 100f;
        alphaK = edit ? 1f : Prefs.touchOpacity(c) / 100f;
        accent = Ui.theme(c).acc;
        moveType = Prefs.moveType(c);
        lookType = Prefs.lookType(c);
        haptics = Prefs.haptics(c);
        invertY = Prefs.invertY(c);
        load(c, game, els);
        for (El e : els) { if (e.key == -2) stick = e; if (e.key == -3) look = e; }
        line.setStyle(Paint.Style.STROKE);
        line.setStrokeWidth(1.6f * dp);
        text.setTextAlign(Paint.Align.CENTER);
        text.setTypeface(android.graphics.Typeface.create(android.graphics.Typeface.DEFAULT, android.graphics.Typeface.BOLD));
        setWillNotDraw(false);
    }

    void setListener(Listener l) { this.listener = l; }
    El[] elements() { return els; }
    El selected() { return selected; }

    void select(El e) { selected = e; if (listener != null) listener.onSelect(e); invalidate(); }

    void setGameplay(boolean game) {
        if (gameplay == game) return;
        gameplay = game;
        releaseAll();
        invalidate();
    }

    /** Edit mode (in game): the buttons can be dragged, resized or hidden over the live game. */
    void setEditMode(boolean on) {
        if (edit == on) return;
        if (on) releaseAll();
        edit = on;
        alphaK = on ? 1f : Prefs.touchOpacity(getContext()) / 100f;
        if (!on) persist();
        select(null);
        roles.clear(); last.clear();
        invalidate();
    }

    boolean isEditing() { return edit; }

    /** Editor: the control type of the selected stick or look pad. Saved in the settings, so it holds for every game. */
    int controlType(El e) { return e.key == -2 ? moveType : e.key == -3 ? lookType : 0; }
    String controlName(El e) {
        if (e.key == -2) { String[] n = {"Circle", "Fixed circle", "Square"}; return n[Math.max(0, Math.min(n.length - 1, moveType))]; }
        if (e.key == -3) { String[] n = {"Screen", "Square"}; return n[Math.max(0, Math.min(n.length - 1, lookType))]; }
        return "";
    }
    void cycleControl(El e) {
        if (e.key == -2) { moveType = (moveType + 1) % 3; Prefs.setMoveType(getContext(), moveType); }
        else if (e.key == -3) { lookType = (lookType + 1) % 2; Prefs.setLookType(getContext(), lookType); }
        invalidate();
    }
    /** Live change from the editor (percent). */
    void setSizePercent(int p) { sizeK = p / 100f; invalidate(); }
    void setLookPercent(int p) { lookScale = 1.6f * p / 100f; }

    @Override
    protected void onLayout(boolean changed, int l, int t, int r, int b) {
        super.onLayout(changed, l, t, r, b);
        readInsets();
        // in edit mode the screen edges must not trigger the system Back gesture
        if (android.os.Build.VERSION.SDK_INT >= 29) {
            setSystemGestureExclusionRects(java.util.Collections.singletonList(new android.graphics.Rect(0, 0, r - l, b - t)));
        }
    }

    private float rad(El e) {
        if (e.key == -3 && !isPad(e)) return 30 * dp;              // the look mark of the editor
        return e.r * e.scale * sizeK * dp;
    }

    // Buttons always stay inside the visible screen: not under a camera cut-out or rounded corner, not over the edge.
    private int insL, insT, insR, insB;

    private void readInsets() {
        insL = insT = insR = insB = 0;
        try {
            if (android.os.Build.VERSION.SDK_INT >= 28) {
                android.view.WindowInsets wi = getRootWindowInsets();
                android.view.DisplayCutout dc = wi == null ? null : wi.getDisplayCutout();
                if (dc != null) {
                    insL = dc.getSafeInsetLeft(); insT = dc.getSafeInsetTop();
                    insR = dc.getSafeInsetRight(); insB = dc.getSafeInsetBottom();
                }
            }
        } catch (Throwable ignored) { }
    }

    private float clampX(float x, float r) {
        float lo = insL + r + 4 * dp, hi = getWidth() - insR - r - 4 * dp;
        return hi < lo ? getWidth() / 2f : Math.max(lo, Math.min(hi, x));
    }
    private float clampY(float y, float r) {
        float lo = insT + r + 4 * dp, hi = getHeight() - insB - r - 4 * dp;
        return hi < lo ? getHeight() / 2f : Math.max(lo, Math.min(hi, y));
    }

    private float bx(El e) { return clampX(e.rx < 0 ? getWidth()  + e.rx * dp : e.rx * dp, rad(e)); }
    private float by(El e) { return clampY(e.ry < 0 ? getHeight() + e.ry * dp : e.ry * dp, rad(e)); }

    // grid for the editor: buttons snap to it while dragging
    private boolean grid = true;
    private static final float GRID_DP = 20f;
    void setGrid(boolean on) { grid = on; invalidate(); }
    /** Snaps to the grid that starts at the middle of the screen, so the left and the right side mirror each other. */
    private float snap(float v, float size) { float s = GRID_DP * dp; return size / 2f + Math.round((v - size / 2f) / s) * s; }

    /** A pad is an invisible half of the screen: the move pad on the left, the look pad on the right. */
    boolean isPad(El e) { return (e.key == -3 && lookType == 1) || (e.key == -2 && moveType == 2); }
    private boolean lookPadOn() { return lookType == 1 && look != null && look.visible; }

    /** A pad sits in the lower outer corner of its half; its width and height are chosen in the editor. */
    private android.graphics.RectF zone(El e) {
        float w = getWidth(), h = getHeight(), zw = w / 2f * e.zw, zh = h * e.zh;
        return e.key == -2 ? new android.graphics.RectF(0, h - zh, zw, h) : new android.graphics.RectF(w - zw, h - zh, w, h);
    }

    private boolean inside(El e, float x, float y, float pad) {
        if (isPad(e)) return zone(e).contains(x, y);
        float dx = x - bx(e), dy = y - by(e), r = rad(e) + pad;
        return dx * dx + dy * dy <= r * r;
    }

    private El hit(float x, float y) {
        for (int i = els.length - 1; i >= 0; i--) {
            El e = els[i];
            if (isPad(e) || absent(e)) continue;                       // pads are the background, tested last
            if (!edit && (!e.visible || e.key == -2 || e.key == -3)) continue;
            if (inside(e, x, y, 8 * dp)) return e;
        }
        if (edit) for (El e : els) if (isPad(e) && zone(e).contains(x, y)) return e;
        return null;
    }

    /** Opens the keyboard when the chat button is pressed. */
    Runnable onChat;
    // Crouch: a short tap keeps the soldier down until the next tap; a long press crouches only while held.
    private static final long TAP_MS = 300;
    private boolean duckLocked, duckWasLocked;
    private long duckAt;

    private void touchDown(El b) {
        if ("duck".equals(b.id)) {
            duckWasLocked = duckLocked;
            duckAt = android.os.SystemClock.uptimeMillis();
            if (duckLocked && haptics) performHapticFeedback(android.view.HapticFeedbackConstants.VIRTUAL_KEY);
        }
        press(b, true);
        if ("chat".equals(b.id) && onChat != null) post(onChat);
    }

    private void lift(El b) {
        if ("duck".equals(b.id)) {
            duckLocked = !duckWasLocked && android.os.SystemClock.uptimeMillis() - duckAt < TAP_MS;
            if (duckLocked) return;      // the key stays down
        }
        press(b, false);
    }

    private void press(El b, boolean down) {
        if (b.down == down) return;
        b.down = down;
        if (down && haptics) performHapticFeedback(android.view.HapticFeedbackConstants.VIRTUAL_KEY);
        if (b.key == -1) {
            mouseState = down ? 1 : 0;
            // SDL wants the whole button state: 1 = left held, 0 = nothing held
            SDLActivity.onNativeMouse(mouseState, down ? MotionEvent.ACTION_DOWN : MotionEvent.ACTION_UP, 0, 0, true);
        } else if (down) {
            SDLActivity.onNativeKeyDown(b.key);
        } else {
            SDLActivity.onNativeKeyUp(b.key);
        }
    }

    private void setWasd(int i, boolean on) {
        if (wasd[i] == on) return;
        wasd[i] = on;
        if (on) SDLActivity.onNativeKeyDown(WASD_KEYS[i]); else SDLActivity.onNativeKeyUp(WASD_KEYS[i]);
    }

    private void releaseAll() {
        if (edit) return;
        duckLocked = false;
        if (mouseState != 0) { mouseState = 0; SDLActivity.onNativeMouse(0, MotionEvent.ACTION_UP, 0, 0, true); }
        for (El b : els) if (b.key != -2 && b.key != -3) { press(b, false); b.pointer = -1; }
        MainActivity.axis(0f, 0f);
        for (int i = 0; i < 4; i++) setWasd(i, false);
        roles.clear(); last.clear(); stickPointer = -1; stickDX = stickDY = 0;
        postInvalidate();
    }

    // ---------------------------------------------------------------- layout editor
    // two fingers resize the selected element: buttons and the stick as a whole, the pads in width and height
    private boolean pinching;
    private float pinchX, pinchY, pinchD, pinchScale, pinchW, pinchH;

    static float clamp(float v, float lo, float hi) { return Math.max(lo, Math.min(hi, v)); }

    private boolean editTouch(MotionEvent e) {
        int action = e.getActionMasked();
        float x = e.getX(), y = e.getY();
        if (action == MotionEvent.ACTION_DOWN) {
            El h = hit(x, y);
            select(h);
            pinching = false;
            if (h != null && !isPad(h)) roles.put(0, ROLE_DRAG);
        } else if (action == MotionEvent.ACTION_POINTER_DOWN && selected != null && e.getPointerCount() == 2) {
            roles.clear();                                      // no dragging while resizing
            pinching = true;
            pinchX = Math.abs(e.getX(0) - e.getX(1)); pinchY = Math.abs(e.getY(0) - e.getY(1));
            pinchD = Math.max(20 * dp, (float) Math.hypot(pinchX, pinchY));
            pinchScale = selected.scale; pinchW = selected.zw; pinchH = selected.zh;
        } else if (action == MotionEvent.ACTION_MOVE && pinching && selected != null && e.getPointerCount() >= 2) {
            float sx = Math.abs(e.getX(0) - e.getX(1)), sy = Math.abs(e.getY(0) - e.getY(1));
            if (isPad(selected)) {
                selected.zw = clamp(pinchW + (sx - pinchX) / (getWidth() / 2f), 0.3f, 1f);
                selected.zh = clamp(pinchH + (sy - pinchY) / getHeight(), 0.3f, 1f);
            } else {
                selected.scale = clamp(pinchScale * (float) Math.hypot(sx, sy) / pinchD, 0.4f, 2.5f);
            }
            if (listener != null) listener.onSelect(selected);
            invalidate();
        } else if (action == MotionEvent.ACTION_MOVE && selected != null && roles.get(0) != null) {
            float r = rad(selected);
            float cx = clampX(grid ? snap(x, getWidth()) : x, r);
            float cy = clampY(grid ? snap(y, getHeight()) : y, r);
            selected.rx = cx < getWidth() / 2f ? cx / dp : (cx - getWidth()) / dp;
            selected.ry = cy < getHeight() / 2f ? cy / dp : (cy - getHeight()) / dp;
            if (selected.rx == 0) selected.rx = 0.01f;
            if (selected.ry == 0) selected.ry = 0.01f;
            invalidate();
        } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
            roles.clear();
            pinching = false;
            persist();
        }
        return true;
    }

    /** Menus: the cursor goes exactly where the finger is, a tap is a click. */
    private boolean menuTouch(MotionEvent e) {
        int action = e.getActionMasked();
        float x = e.getX(), y = e.getY();
        if (action == MotionEvent.ACTION_DOWN) {
            MainActivity.uiMouse(x, y, getWidth(), getHeight());
            SDLActivity.onNativeMouse(1, MotionEvent.ACTION_DOWN, 0, 0, true);
            mouseState = 1;
        } else if (action == MotionEvent.ACTION_MOVE) {
            MainActivity.uiMouse(x, y, getWidth(), getHeight());
        } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
            SDLActivity.onNativeMouse(0, MotionEvent.ACTION_UP, 0, 0, true);
            mouseState = 0;
        }
        return true;
    }

    @Override
    public boolean onTouchEvent(MotionEvent e) {
        if (edit) return editTouch(e);
        if (onCancelButton(e)) return true;
        if (scene) return skipTouch(e);
        if (!gameplay) return menuTouch(e);
        int action = e.getActionMasked();
        int idx = e.getActionIndex();
        switch (action) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN: {
                int id = e.getPointerId(idx);
                float x = e.getX(idx), y = e.getY(idx);
                El b = hit(x, y);
                if (b != null) {
                    roles.put(id, ROLE_BTN); b.pointer = id; touchDown(b);
                    last.put(id, new float[]{x, y, 0});
                } else if (stickPointer < 0 && stickStarts(x, y)) {
                    roles.put(id, ROLE_STICK); stickPointer = id;
                    if (moveType == 1) { stickX = bx(stick); stickY = by(stick); }   // fixed stick; the others start where you touch
                    else { stickX = x; stickY = y; }
                    stickDX = stickDY = 0;
                    updateStick(x, y);
                } else if (!lookPadOn() || inside(look, x, y, 0)) {
                    // look: anywhere on the screen, or only inside the look pad when that is turned on
                    roles.put(id, ROLE_LOOK); last.put(id, new float[]{x, y});
                }
                break;
            }
            case MotionEvent.ACTION_MOVE: {
                for (int i = 0; i < e.getPointerCount(); i++) {
                    int id = e.getPointerId(i);
                    Integer role = roles.get(id);
                    if (role == null) continue;
                    float x = e.getX(i), y = e.getY(i);
                    if (role == ROLE_STICK) {
                        updateStick(x, y);
                    } else if (role == ROLE_BTN) {
                        // drag from a held button (FIRE...) still turns the view, like in Xash3D
                        float[] p = last.get(id);
                        if (p != null) {
                            if (p[2] == 0 && Math.hypot(x - p[0], y - p[1]) > 10 * dp) { p[2] = 1; p[0] = x; p[1] = y; }
                            else if (p[2] == 1) {
                                float dy = (y - p[1]) * lookScale * (invertY ? -1f : 1f);
                                SDLActivity.onNativeMouse(mouseState, MotionEvent.ACTION_MOVE,
                                        (x - p[0]) * lookScale, dy, true);
                                p[0] = x; p[1] = y;
                            }
                        }
                    } else if (role == ROLE_LOOK) {
                        float[] p = last.get(id);
                        if (p != null) {
                            float dy = (y - p[1]) * lookScale * (invertY ? -1f : 1f);
                            // pass the held buttons: a state of 0 here would release FIRE while looking
                            SDLActivity.onNativeMouse(mouseState, MotionEvent.ACTION_MOVE,
                                    (x - p[0]) * lookScale, dy, true);
                            p[0] = x; p[1] = y;
                        }
                    }
                }
                break;
            }
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
            case MotionEvent.ACTION_CANCEL: {
                int id = e.getPointerId(idx);
                Integer role = roles.get(id);
                if (action == MotionEvent.ACTION_CANCEL) { releaseAll(); break; }
                if (role != null) {
                    if (role == ROLE_BTN) {
                        for (El b : els) if (b.pointer == id) { lift(b); b.pointer = -1; }
                    } else if (role == ROLE_STICK) {
                        stickPointer = -1; stickDX = stickDY = 0;
                        MainActivity.axis(0f, 0f);
                        for (int i = 0; i < 4; i++) setWasd(i, false);
                    }
                    roles.remove(id); last.remove(id);
                }
                break;
            }
        }
        invalidate();
        return true;
    }

    private boolean stickStarts(float x, float y) {
        if (!stick.visible) return false;
        if (moveType == 2) return zone(stick).contains(x, y);           // move pad: inside its square
        if (moveType == 1) {
            float dx = x - bx(stick), dy = y - by(stick), r = rad(stick) * 1.5f;
            return dx * dx + dy * dy <= r * r;
        }
        // floating stick: the left part of the screen, but not on top of the look pad
        return x < getWidth() * 0.4f && !(lookPadOn() && inside(look, x, y, 0));
    }

    private void updateStick(float x, float y) {
        float max = rad(stick);
        float dx = x - stickX, dy = y - stickY;
        float len = (float) Math.hypot(dx, dy);
        // direction and strength come from the real finger vector, so going past the ring never slows the player down
        float ux = len > 0.001f ? dx / len : 0f, uy = len > 0.001f ? dy / len : 0f;
        float m = len / max;
        if (moveType == 2) {
            // square pad: the thumb stays inside the square; a corner is a full-speed diagonal
            float sx = Math.max(-max, Math.min(max, dx)), sy = Math.max(-max, Math.min(max, dy));
            stickDX = sx; stickDY = sy;
            float sl = (float) Math.hypot(sx, sy);
            ux = sl > 0.001f ? sx / sl : 0f; uy = sl > 0.001f ? sy / sl : 0f;
            m = sl / max;
        } else {
            if (len > max) { dx *= max / len; dy *= max / len; }
            stickDX = dx; stickDY = dy;
        }
        final float dead = 0.08f, full = 0.80f;          // full speed before the edge of the stick
        float mm = m <= dead ? 0f : Math.min(1f, (m - dead) / (full - dead));
        float fwd = -uy * mm, side = ux * mm;
        if (MainActivity.axis(fwd, side)) {
            for (int i = 0; i < 4; i++) setWasd(i, false);
            return;
        }
        // no analog support in this engine build: the old four keys
        float t = 0.35f * max;
        setWasd(0, dy < -t); setWasd(2, dy > t);
        setWasd(1, dx < -t); setWasd(3, dx > t);
    }

    // ---------------------------------------------------------------- drawing
    /** color with its alpha scaled by the opacity setting */
    private int a(int color) {
        int al = Math.min(255, Math.round(((color >>> 24) & 0xFF) * alphaK));
        return (al << 24) | (color & 0x00FFFFFF);
    }

    @Override
    protected void onAttachedToWindow() { super.onAttachedToWindow(); readInsets(); }

    @Override
    protected void onDraw(Canvas c) {
        int acc = accent & 0x00FFFFFF;
        if (edit && grid) {
            float s = GRID_DP * dp;
            line.setPathEffect(null);
            line.setStrokeWidth(1f);
            float mx = getWidth() / 2f, my = getHeight() / 2f;
            // from the middle outwards: the middle lines in the accent colour, every fifth one stronger
            for (int k = -(int) (mx / s); k * s <= mx; k++) {
                line.setColor(k == 0 ? (0xCC000000 | acc) : k % 5 == 0 ? 0x44FFFFFF : 0x1EFFFFFF);
                c.drawLine(mx + k * s, 0, mx + k * s, getHeight(), line);
            }
            for (int k = -(int) (my / s); k * s <= my; k++) {
                line.setColor(k == 0 ? (0xCC000000 | acc) : k % 5 == 0 ? 0x44FFFFFF : 0x1EFFFFFF);
                c.drawLine(0, my + k * s, getWidth(), my + k * s, line);
            }
            line.setStrokeWidth(1.6f * dp);
        }
        if (busy && !edit) {
            android.graphics.Bitmap bm = skin("@cancel");
            float r = CANCEL_DP * dp, x = getWidth() / 2f, y = cancelY();
            skinPaint.setAlpha(Math.round(255 * 0.95f));
            if (bm != null) c.drawBitmap(bm, null, new android.graphics.RectF(x - r, y - r, x + r, y + r), skinPaint);
        }
        if (scene && !edit) {
            El m = menuButton();
            android.graphics.Bitmap bm = skin("@skip");
            float r = SKIP_DP * dp;
            skinPaint.setAlpha(Math.round(255 * 0.9f));
            if (bm != null) c.drawBitmap(bm, null, new android.graphics.RectF(bx(m) - r, by(m) - r, bx(m) + r, by(m) + r), skinPaint);
            return;
        }
        for (El b : els) {
            if (absent(b)) continue;
            if (!edit && !b.visible) continue;
            if (!edit && !gameplay) continue;
            if (!edit && (b.key == -3 || (b.key == -2 && moveType == 2))) continue;   // the pads are never drawn in the game
            float x = bx(b), y = by(b), r = rad(b);
            if (b.key == -2) { drawStick(c, b, x, y, r); }
            else if (b.key == -3) { drawLook(c, b, x, y, r); }
            else if (drawSkin(c, b, x, y, r)) { /* drawn from the button pack */ }
            else {
                fill.setColor(b.down ? a(0xCC000000 | acc) : a(0x66000000));
                line.setColor(b.down ? a(0xFFFFFFFF) : a(0xCCFFFFFF));
                line.setPathEffect(null);
                c.drawCircle(x, y, r, fill);
                c.drawCircle(x, y, r, line);
                if (b.key == -1) {                        // FIRE: crosshair
                    line.setColor(b.down ? a(0xFFFFFFFF) : a(0xFF000000 | acc));
                    c.drawCircle(x, y, r * 0.42f, line);
                    float t0 = r * 0.42f, t1 = r * 0.72f;
                    c.drawLine(x - t1, y, x - t0, y, line); c.drawLine(x + t0, y, x + t1, y, line);
                    c.drawLine(x, y - t1, x, y - t0, line); c.drawLine(x, y + t0, x, y + t1, line);
                } else {
                    String lab = b.label.equals("JUMP") ? "▲" : b.label.equals("DUCK") ? "▼" : b.label;
                    text.setColor(a(0xFFFFFFFF));
                    text.setTextSize(Math.max(9, Math.min(15, r / dp * (lab.length() > 3 ? 0.34f : 0.5f))) * dp);
                    c.drawText(lab, x, y + text.getTextSize() * 0.35f, text);
                }
            }
            if (edit) {
                if (!b.visible) {                          // hidden: dashed and dimmed
                    fill.setColor(0x99000000);
                    shape(c, b, x, y, r, fill);
                    line.setColor(0xAAFFFFFF);
                    line.setPathEffect(new DashPathEffect(new float[]{8 * dp, 6 * dp}, 0));
                    shape(c, b, x, y, r, line);
                    line.setPathEffect(null);
                }
                if (b == selected) {
                    line.setColor(0xFF000000 | acc);
                    line.setStrokeWidth(3 * dp);
                    shape(c, b, x, y, r + 5 * dp, line);
                    line.setStrokeWidth(1.6f * dp);
                }
            }
        }
    }

    private static final java.util.HashMap<String, String> SKIN = new java.util.HashMap<>();
    static {
        SKIN.put("fire", "shoot"); SKIN.put("jump", "jump"); SKIN.put("duck", "tduck"); SKIN.put("use", "use");
        SKIN.put("reload", "reload"); SKIN.put("run", "run"); SKIN.put("leanl", "lean_l"); SKIN.put("leanr", "lean_r");
        SKIN.put("alt", "weap_alt"); SKIN.put("prev", "prev_weap"); SKIN.put("next", "next_weap");
        SKIN.put("menu", "menu"); SKIN.put("scores", "score"); SKIN.put("chat", "chat"); SKIN.put("zoom", "zoom");
        SKIN.put("kick", "kick"); SKIN.put("save", "save"); SKIN.put("load", "load");
    }
    private final java.util.HashMap<String, android.graphics.Bitmap> skins = new java.util.HashMap<>();
    private final Paint skinPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);

    // The soldier buttons have two drawings: with a helmet (the player has armor) and without one.
    private static final java.util.List<String> SOLDIERS = java.util.Arrays.asList("jump", "lean_l", "lean_r", "run", "tduck");
    private boolean helmet = true;

    void setHelmet(boolean on) {
        if (helmet == on) return;
        helmet = on;
        for (java.util.Map.Entry<String, String> e : SKIN.entrySet())
            if (SOLDIERS.contains(e.getValue())) skins.remove(e.getKey());    // loaded again from the other folder
        invalidate();
    }

    // The weapon button follows the weapon in hand: a crosshair for a scope, silencer / second pistol, or no button
    // when the player owns neither for this weapon.
    private int weapon;

    void setWeapon(int kind) {
        if (weapon == kind) return;
        weapon = kind;
        String f = kind == 1 ? "scope" : "weap_alt";
        if (!f.equals(SKIN.get("alt"))) { SKIN.put("alt", f); skins.remove("alt"); }
        if (kind == 0 && !edit) for (El b : els) if ("alt".equals(b.id)) { press(b, false); b.pointer = -1; }
        invalidate();
    }

    private boolean absent(El b) { return !edit && weapon == 0 && "alt".equals(b.id); }

    // A video or a camera cutscene: every button goes away, only Skip stays, where the menu button is.
    private boolean scene;

    void setScene(boolean on) {
        if (scene == on) return;
        scene = on;
        if (on) releaseAll();
        invalidate();
    }

    private El menuButton() {
        for (El b : els) if ("menu".equals(b.id)) return b;
        return els[0];
    }

    private boolean skipTouch(MotionEvent e) {
        int action = e.getActionMasked(), idx = e.getActionIndex();
        if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
            El m = menuButton();
            float dx = e.getX(idx) - bx(m), dy = e.getY(idx) - by(m), r = SKIP_DP * dp + 10 * dp;
            if (dx * dx + dy * dy <= r * r) {       // space: what the game itself takes to end a cutscene
                if (haptics) performHapticFeedback(android.view.HapticFeedbackConstants.VIRTUAL_KEY);
                SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_SPACE);
                postDelayed(() -> SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_SPACE), 60);
            }
        }
        return true;
    }

    private static final float SKIP_DP = 26, CANCEL_DP = 30;

    // Joining a server or downloading its files: one Cancel button at the bottom, in the same style.
    private boolean busy;
    Runnable onCancel;

    void setBusy(boolean on) {
        if (busy == on) return;
        busy = on;
        invalidate();
    }

    private float cancelY() { return getHeight() - (CANCEL_DP + 14) * dp; }

    private boolean onCancelButton(MotionEvent e) {
        if (!busy) return false;
        int action = e.getActionMasked(), idx = e.getActionIndex();
        if (action != MotionEvent.ACTION_DOWN && action != MotionEvent.ACTION_POINTER_DOWN) return false;
        float dx = e.getX(idx) - getWidth() / 2f, dy = e.getY(idx) - cancelY(), r = (CANCEL_DP + 8) * dp;
        if (dx * dx + dy * dy > r * r) return false;
        if (haptics) performHapticFeedback(android.view.HapticFeedbackConstants.VIRTUAL_KEY);
        if (onCancel != null) onCancel.run();
        return true;
    }

    private android.graphics.Bitmap skin(String id) {
        if (skins.containsKey(id)) return skins.get(id);
        android.graphics.Bitmap bm = null;
        String f = id.startsWith("@") ? id.substring(1) : SKIN.get(id);
        if (f != null) {
            try (java.io.InputStream in = getContext().getAssets().open((!helmet && SOLDIERS.contains(f) ? "touch/bare/" : "touch/") + "touch_" + f + ".png")) {
                bm = android.graphics.BitmapFactory.decodeStream(in);
                if (bm != null) bm.setHasMipMap(true);      // no jagged edges when a button is drawn small
            } catch (Throwable ignored) { }
        }
        skins.put(id, bm);
        return bm;
    }

    /** Draws the button from the PNG pack (pressed = accent glow). False: no image, use the plain circle. */
    private boolean drawSkin(Canvas c, El b, float x, float y, float r) {
        android.graphics.Bitmap bm = skin(b.id);
        if (bm == null) return false;
        android.graphics.RectF dst = new android.graphics.RectF(x - r, y - r, x + r, y + r);
        skinPaint.setAlpha(Math.round(255 * (b.down ? 1f : 0.85f) * alphaK));
        c.drawBitmap(bm, null, dst, skinPaint);
        if (b.down) {
            fill.setColor(a(0x88000000 | (accent & 0x00FFFFFF)));
            c.drawCircle(x, y, r * 0.96f, fill);
        }
        return true;
    }

    /** A circle; the pads are their half of the screen, the look mark a rounded square. */
    private void shape(Canvas c, El b, float x, float y, float r, Paint p) {
        if (isPad(b)) {
            android.graphics.RectF z = zone(b);
            float in = 6 * dp - (r - rad(b));
            z.inset(in, in);
            c.drawRoundRect(z, Ui.R_CARD * dp, Ui.R_CARD * dp, p);
        } else if (b.key == -3) {
            c.drawRoundRect(new android.graphics.RectF(x - r, y - r, x + r, y + r), r * 0.35f, r * 0.35f, p);
        } else c.drawCircle(x, y, r, p);
    }

    private void bitmapAt(Canvas c, android.graphics.Bitmap bm, float x, float y, float r, int alpha) {
        if (bm == null) return;
        skinPaint.setAlpha(Math.round(alpha * alphaK));
        c.drawBitmap(bm, null, new android.graphics.RectF(x - r, y - r, x + r, y + r), skinPaint);
    }

    private void drawStick(Canvas c, El b, float x, float y, float r) {
        if (moveType == 2) { if (edit) drawZone(c, b, "MOVE pad"); return; }   // invisible in the game
        boolean active = stickPointer >= 0;
        float cx = active ? stickX : x, cy = active ? stickY : y;          // a floating stick appears where you touch
        android.graphics.Bitmap bg = skin("@analog_bg"), knob = skin("@analog");
        if (bg != null) {
            bitmapAt(c, bg, cx, cy, r, active ? 255 : edit ? 230 : 150);
        } else {
            fill.setColor(a(0x30FFFFFF)); line.setColor(a(0x99FFFFFF)); line.setPathEffect(null);
            c.drawCircle(cx, cy, r, fill); c.drawCircle(cx, cy, r, line);
        }
        float kx = cx + (active ? stickDX : 0f), ky = cy + (active ? stickDY : 0f), kr = r * 0.42f;
        if (knob != null) {
            bitmapAt(c, knob, kx, ky, kr, active ? 255 : 150);
            if (active) { fill.setColor(a(0x66000000 | (accent & 0x00FFFFFF))); c.drawCircle(kx, ky, kr * 0.9f, fill); }
        } else {
            fill.setColor(a(active ? (0xCC000000 | (accent & 0x00FFFFFF)) : 0x30FFFFFF));
            c.drawCircle(kx, ky, kr, fill);
        }
        if (edit) {
            text.setColor(0xFFFFFFFF);
            text.setTextSize(11 * dp);
            c.drawText("MOVE", cx, cy + r + 14 * dp, text);
        }
    }

    /** The editor view of a pad: a faint half of the screen with a dashed edge. Nothing of it exists in the game. */
    private void drawZone(Canvas c, El b, String label) {
        android.graphics.RectF z = zone(b);
        z.inset(6 * dp, 6 * dp);
        int acc = accent & 0x00FFFFFF;
        float rr = Ui.R_CARD * dp;
        fill.setColor(b == selected ? (0x26000000 | acc) : 0x14FFFFFF);
        c.drawRoundRect(z, rr, rr, fill);
        line.setColor(b.visible ? 0x99FFFFFF : 0x55FFFFFF);
        line.setPathEffect(new DashPathEffect(new float[]{10 * dp, 7 * dp}, 0));
        c.drawRoundRect(z, rr, rr, line);
        line.setPathEffect(null);
        text.setColor(0xFFFFFFFF);
        text.setTextSize(14 * dp);
        c.drawText(b.visible ? label : label + " (off)", z.centerX(), z.centerY(), text);
        text.setColor(0xAAFFFFFF);
        text.setTextSize(11 * dp);
        c.drawText("not drawn in the game", z.centerX(), z.centerY() + 18 * dp, text);
    }

    /** Look pad: the right half. Look "Screen": a small mark, only to be selected in the editor. */
    private void drawLook(Canvas c, El b, float x, float y, float r) {
        if (isPad(b)) { drawZone(c, b, "LOOK pad"); return; }
        android.graphics.RectF rc = new android.graphics.RectF(x - r, y - r, x + r, y + r);
        fill.setColor(0x33000000);
        c.drawRoundRect(rc, r * 0.35f, r * 0.35f, fill);
        line.setColor(0x99FFFFFF);
        line.setPathEffect(new DashPathEffect(new float[]{8 * dp, 6 * dp}, 0));
        c.drawRoundRect(rc, r * 0.35f, r * 0.35f, line);
        line.setPathEffect(null);
        text.setColor(0xFFFFFFFF);
        text.setTextSize(12 * dp);
        c.drawText("LOOK", x, y - 1 * dp, text);
        text.setColor(0xAAFFFFFF);
        text.setTextSize(10 * dp);
        c.drawText("Screen", x, y + 12 * dp, text);
    }
}

package net.ssxl.hid;

import android.app.Activity;
import android.content.Context;
import android.graphics.Rect;
import android.os.Handler;
import android.os.Looper;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;

import java.lang.reflect.Field;
import java.util.Map;

/**
 * A one-pixel view over the game. While the game is being played it holds the mouse (the pointer is hidden and its
 * movements arrive without end); in menus and outside the game the pointer is Android's again. F1 frees it by hand, Ctrl+Home opens the menu.
 */
public final class HidView extends View {
    static native boolean inGame();
    static native boolean menuOpen();
    static native void present(boolean is);
    static native void mouse(float dx, float dy, int buttons, float wheel);
    static native void key(int code, boolean down);
    static native void note(String line);
    static native void clear();
    static native void captured(boolean has);
    static native float get(int setting);
    static native void set(int setting, float value);
    static native int bound(int page, int action, int slot);
    static native void bind(int page, int action, int code);
    static native void defaults();
    static native int rows(int page);
    static native String title(int page, int action);
    static native String name(int code);
    static native String folder();

    private final Handler handler = new Handler(Looper.getMainLooper());
    private boolean freed;
    private Menu panel;  // Ctrl+Home
    private TouchBlock touch;

    private HidView(Context context) {
        super(context);
        setFocusable(true);
        setFocusableInTouchMode(true);
    }

    public static void start(final Context context) {
        final Handler main = new Handler(Looper.getMainLooper());
        main.post(new Runnable() {
            private int tries;

            @Override
            public void run() {
                Activity activity = context instanceof Activity ? (Activity) context : find();
                if (activity == null) {
                    if (++tries < 120) main.postDelayed(this, 500);
                    else note("no activity found");
                    return;
                }
                HidView view = new HidView(activity);
                activity.addContentView(view, new ViewGroup.LayoutParams(1, 1));
                note("view added to " + activity.getClass().getName());
                view.touch = TouchBlock.over(activity);
                view.watch();
            }
        });
    }

    private static Activity find() {
        try {
            Class<?> type = Class.forName("android.app.ActivityThread");
            Object thread = type.getMethod("currentActivityThread").invoke(null);
            Field all = type.getDeclaredField("mActivities");
            all.setAccessible(true);
            for (Object record : ((Map<?, ?>) all.get(thread)).values()) {
                Field one = record.getClass().getDeclaredField("activity");
                one.setAccessible(true);
                Activity activity = (Activity) one.get(record);
                if (activity != null && !activity.isFinishing()) return activity;
            }
        } catch (Exception e) {
            note("looking for the activity: " + e);
        }
        return null;
    }

    // Without a mouse the screen stays as it was: its buttons are what there is to play with. A held mouse reports
    // itself as another kind of source (a relative one), so while it is held only its presence is asked, by its number:
    // asking its kind again let it go and took it back several times a second (0.04).
    private int mouseId = -1;

    private boolean hasMouse() {
        if (hasPointerCapture()) return mouseId >= 0 && InputDevice.getDevice(mouseId) != null;
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            if (device != null && !device.isVirtual()
                    && (device.getSources() & InputDevice.SOURCE_MOUSE) == InputDevice.SOURCE_MOUSE) {
                mouseId = id;
                return true;
            }
        }
        return false;
    }

    private boolean hadMouse, hadKeyboard;

    // a keyboard with letters: the phone's own keys (power, volume) are not one
    private boolean hasKeyboard() {
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            if (device != null && !device.isVirtual()
                    && device.getKeyboardType() == InputDevice.KEYBOARD_TYPE_ALPHABETIC) return true;
        }
        return false;
    }

    private void watch() {
        handler.postDelayed(new Runnable() {
            @Override
            public void run() {
                boolean mouse = hasMouse(), keyboard = hasKeyboard(), menu = menuOpen();
                boolean attached = (mouse || keyboard) && !freed;
                present(attached);
                // the screen is dead while they are attached; with a keyboard alone the menus keep the finger
                if (touch != null) touch.block(attached && get(5) != 0 && !panelOpen() && (mouse || !menu));
                boolean want = !freed && !panelOpen() && !menu && hasWindowFocus() && mouse;
                if (mouse != hadMouse || keyboard != hadKeyboard) {
                    hadMouse = mouse;
                    hadKeyboard = keyboard;
                    note("attached: mouse " + mouse + ", keyboard " + keyboard);
                }
                if (want && !hasPointerCapture()) {
                    requestFocus();
                    requestPointerCapture();
                } else if (!want && hasPointerCapture()) {
                    releasePointerCapture();
                }
                handler.postDelayed(this, 100);
            }
        }, 200);
    }

    private boolean panelOpen() {
        return panel != null && panel.getParent() != null;
    }

    private void togglePanel() {
        if (panelOpen()) {
            ((ViewGroup) panel.getParent()).removeView(panel);
            panel = null;
            return;
        }
        if (hasPointerCapture()) releasePointerCapture();
        clear();
        panel = new Menu((Activity) getContext(), new Runnable() {
            @Override
            public void run() {
                if (panelOpen()) togglePanel();
            }
        });
        ((Activity) getContext()).addContentView(panel, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        requestFocus();
    }

    @Override
    public void onPointerCaptureChange(boolean has) {
        super.onPointerCaptureChange(has);
        note("pointer capture: " + has);
        captured(has);
        if (!has) mouse(0, 0, 0, 0);
    }

    // no focus, no key-up: nothing stays held
    @Override
    public void onWindowFocusChanged(boolean has) {
        super.onWindowFocusChanged(has);
        if (!has) clear();
    }

    @Override
    protected void onFocusChanged(boolean gained, int direction, Rect previous) {
        super.onFocusChanged(gained, direction, previous);
        if (!gained) clear();
    }

    @Override
    public boolean onCapturedPointerEvent(MotionEvent e) {
        if ((e.getSource() & InputDevice.SOURCE_MOUSE_RELATIVE) != InputDevice.SOURCE_MOUSE_RELATIVE) return false;
        float dx = 0, dy = 0, wheel = 0;
        if (e.getActionMasked() == MotionEvent.ACTION_SCROLL) {
            wheel = e.getAxisValue(MotionEvent.AXIS_VSCROLL);
        } else {
            for (int i = 0; i < e.getHistorySize(); i++) {
                dx += e.getHistoricalX(i);
                dy += e.getHistoricalY(i);
            }
            dx += e.getX();
            dy += e.getY();
        }
        mouse(dx, dy, e.getButtonState(), wheel);
        return true;
    }

    // Android keeps these: Escape goes on to open the pause menu, the volume and power keys work as ever.
    private static boolean passes(int code) {
        return code == KeyEvent.KEYCODE_ESCAPE || code == KeyEvent.KEYCODE_VOLUME_UP
                || code == KeyEvent.KEYCODE_VOLUME_DOWN || code == KeyEvent.KEYCODE_VOLUME_MUTE
                || code == KeyEvent.KEYCODE_POWER || code == KeyEvent.KEYCODE_HOME;
    }

    // a mouse's right button can come as a Back key of its own: it is the button, not "back"
    private static boolean mouseBack(int code, KeyEvent e) {
        return code == KeyEvent.KEYCODE_BACK
                && (e.getSource() & InputDevice.SOURCE_MOUSE) == InputDevice.SOURCE_MOUSE;
    }

    @Override
    public boolean onKeyDown(int code, KeyEvent e) {
        if (code == KeyEvent.KEYCODE_F1) {
            if (e.getRepeatCount() == 0) freed = !freed;
            return true;
        }
        if (code == KeyEvent.KEYCODE_MOVE_HOME && e.isCtrlPressed()) {
            if (e.getRepeatCount() == 0) togglePanel();
            return true;
        }
        if (mouseBack(code, e)) {
            if (panelOpen() && e.getRepeatCount() == 0) panel.rightButton();
            return true;
        }
        if (panelOpen() && code != KeyEvent.KEYCODE_VOLUME_UP && code != KeyEvent.KEYCODE_VOLUME_DOWN) {
            if (e.getRepeatCount() == 0 && code != KeyEvent.KEYCODE_BACK) panel.key(code);
            else if (code == KeyEvent.KEYCODE_BACK) panel.back();
            return true;
        }
        if (passes(code) || code == KeyEvent.KEYCODE_BACK) return false;
        if (e.getRepeatCount() == 0) key(code, true);
        return hasPointerCapture();  // while playing, Tab, the arrows and Space do not move Android's focus
    }

    @Override
    public boolean onKeyUp(int code, KeyEvent e) {
        if (mouseBack(code, e)) return true;
        if (passes(code) || code == KeyEvent.KEYCODE_BACK) return false;
        key(code, false);
        return hasPointerCapture();
    }
}

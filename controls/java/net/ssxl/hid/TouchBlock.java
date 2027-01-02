package net.ssxl.hid;

import android.app.Activity;
import android.view.MotionEvent;
import android.view.Window;

import java.lang.reflect.InvocationHandler;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.lang.reflect.Proxy;

/** While a keyboard or a mouse is attached, fingers on the screen reach nothing. A mouse's clicks go on as they came. */
final class TouchBlock implements InvocationHandler {
    private final Window.Callback game;
    private boolean blocked, swallowing;

    private TouchBlock(Window.Callback game) {
        this.game = game;
    }

    static TouchBlock over(Activity activity) {
        try {
            Window window = activity.getWindow();
            TouchBlock block = new TouchBlock(window.getCallback());
            window.setCallback((Window.Callback) Proxy.newProxyInstance(HidView.class.getClassLoader(),
                    new Class<?>[] {Window.Callback.class}, block));
            return block;
        } catch (Exception e) {
            HidView.note("touch block: " + e);
            return null;
        }
    }

    void block(boolean wanted) {
        blocked = wanted;
    }

    @Override
    public Object invoke(Object proxy, Method method, Object[] args) throws Throwable {
        if (method.getName().equals("dispatchTouchEvent")) {
            MotionEvent e = (MotionEvent) args[0];
            // decided when a finger comes down, so that the game never loses the lifting of one it saw
            if (e.getActionMasked() == MotionEvent.ACTION_DOWN)
                swallowing = blocked && e.getToolType(0) != MotionEvent.TOOL_TYPE_MOUSE;
            if (swallowing) return Boolean.TRUE;
        }
        try {
            return method.invoke(game, args);
        } catch (InvocationTargetException e) {
            throw e.getCause();
        }
    }
}

package com.wolfcore.engine;

import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.ViewGroup;

import org.libsdl.app.SDLActivity;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

/** SDL activity that runs the WolfCore engine (libmain.so) and adds the touch overlay. */
public class MainActivity extends SDLActivity {

    /** Implemented in android_glue.c */
    private static native boolean nativeIsGameplay();
    /** Implemented in android_glue.c: put the menu cursor at a pixel position. */
    private static native void nativeUiMouse(int x, int y, int w, int h);
    private static native void nativeAxis(float fwd, float side);
    private static native void nativeText(String s);
    private static boolean axisFailed;

    /** Analog movement (-1..1 each). False when the engine library has no analog support: the caller uses the keys then. */
    static boolean axis(float fwd, float side) {
        if (axisFailed) return false;
        try { nativeAxis(fwd, side); return true; }
        catch (Throwable t) { axisFailed = true; return false; }
    }
    static void uiMouse(float x, float y, int w, int h) {
        try { nativeUiMouse(Math.round(x), Math.round(y), w, h); } catch (Throwable ignored) { }
    }

    private TouchOverlay overlay;
    private android.view.View kbBtn, padBtn;
    private boolean wasGameplay;
    private int ticks;

    private void syncConfigAsync() {
        final android.content.Context app = getApplicationContext();
        new Thread(() -> ConfigSync.push(app), "cfg-sync").start();
    }

    private final Handler handler = new Handler(Looper.getMainLooper());
    private final Runnable poll = new Runnable() {
        @Override public void run() {
            boolean game = false;
            try { game = nativeIsGameplay(); } catch (Throwable ignored) { /* lib not loaded yet */ }
            if (overlay != null) overlay.setGameplay(game);
            if (game && !wasGameplay) hideKeyboard();   // never keep the keyboard over the game
            wasGameplay = game;
            if (++ticks % 80 == 0) syncConfigAsync();     // every ~20 s: settings go to the Config folder
            handler.postDelayed(this, 250);
        }
    };

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "openal", GameFiles.libOf(game()) };
    }

    /** Real screen size in landscape (width, height) in pixels. */
    private int[] screen() {
        android.util.DisplayMetrics m = new android.util.DisplayMetrics();
        getWindowManager().getDefaultDisplay().getRealMetrics(m);
        return new int[] { Math.max(m.widthPixels, m.heightPixels), Math.min(m.widthPixels, m.heightPixels) };
    }

    /** "sp", "mp" or "coopmain", chosen by the card on the Library screen. */
    private String game() {
        String g = getIntent() != null ? getIntent().getStringExtra("game") : null;
        return "sp".equals(g) || "mp".equals(g) ? g : "coopmain";
    }

    @Override
    protected String[] getArguments() {
        List<String> a = new ArrayList<>();
        Collections.addAll(a,
            "+set", "fs_basepath", GameFiles.data(this).getAbsolutePath(),
            "+set", "fs_homepath", GameFiles.home(this).getAbsolutePath(),
            "+set", "fs_game", GameFiles.dirOf(game()),
            "+set", "com_recommendedSet", "1",   // skip the first-run auto config (it sets 800x600)
            "+set", "sv_pure", "0",   // native game libraries are loaded from the app, not from a pure pk3
            "+set", "r_mode", "-1",
            "+set", "r_customwidth", String.valueOf(screen()[0]),
            "+set", "r_customheight", String.valueOf(screen()[1]),
            "+set", "r_customaspect", "1",
            "+set", "r_fullscreen", "1",
            "+set", "com_hunkMegs", "128");
        // a saved config can override the +set values above: set them again as commands (run after the config)
        Collections.addAll(a, "+sv_pure", "0");
        String extra = Prefs.startup(this, game());
        if (!extra.isEmpty()) Collections.addAll(a, extra.split("\\s+"));
        return a.toArray(new String[0]);
    }

    @Override
    protected void onCreate(Bundle state) {
        Fullscreen.cutout(this);                // draw behind the camera cutout: no black bar
        // preparing the files: every step on its own, so one failure never keeps the game from starting
        java.io.File flag = new java.io.File(GameFiles.home(this), ".running");
        try { flag.getParentFile().mkdirs(); flag.createNewFile(); } catch (Exception ignored) { }
        try { android.system.Os.setenv("WC_RUNFLAG", flag.getAbsolutePath(), true); } catch (Throwable ignored) { }
        // console commands from the app (join a server...) are handed over through this file
        try { android.system.Os.setenv("WC_CMDFILE", new java.io.File(GameFiles.home(this), ".cmd").getAbsolutePath(), true); } catch (Throwable ignored) { }
        try { ConfigSync.ensure(this); } catch (Throwable t) { android.util.Log.w("WolfCore", "config check failed", t); }
        try { ConfigSync.pull(this); } catch (Throwable t) { android.util.Log.w("WolfCore", "config pull failed", t); }
        try { GameFiles.linkModules(this); } catch (Throwable t) { android.util.Log.e("WolfCore", "linking the game modules failed", t); }
        try { if ("coopmain".equals(game())) GameFiles.installCoopPak(this); } catch (Throwable t) { android.util.Log.e("WolfCore", "co-op pak failed", t); }
        try { AutoTune.firstRun(this, game()); } catch (Throwable t) { android.util.Log.w("WolfCore", "smart setup failed", t); }
        try { GameFiles.writeAutoexec(this, screen()[0], screen()[1], game()); } catch (Throwable t) { android.util.Log.e("WolfCore", "autoexec failed", t); }
        super.onCreate(state);
        if (mBrokenLibraries) return;
        Fullscreen.immersive(this);

        overlay = new TouchOverlay(this, game());
        mLayout.addView(overlay, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

        // top bar in the middle: keyboard | move the buttons | console | menu (Esc)
        android.widget.LinearLayout bar = new android.widget.LinearLayout(this);
        bar.setGravity(android.view.Gravity.CENTER);
        bar.setPadding(Ui.dp(this, 5), Ui.dp(this, 5), Ui.dp(this, 5), Ui.dp(this, 5));
        android.graphics.drawable.GradientDrawable bb = Ui.round(this, 0x80000000, 28);
        bb.setStroke(Ui.dp(this, 1), 0x33FFFFFF);
        bar.setBackground(bb);
        bar.addView(topButton(R.drawable.ic_keyboard, v -> toggleKeyboard()));
        bar.addView(topButton(R.drawable.ic_move, v -> toggleEdit()));
        bar.addView(topButton(R.drawable.ic_console, v -> tapKey(android.view.KeyEvent.KEYCODE_GRAVE)));
        bar.addView(topButton(R.drawable.ic_menu, v -> tapKey(android.view.KeyEvent.KEYCODE_ESCAPE)));
        if (!"sp".equals(game())) bar.addView(topButton(R.drawable.ic_servers, v ->
            ServersDialog.show(this, game(), addr -> engineCmd("connect " + addr))));
        topBar = bar;
        buildKeyboard();
        showBar();
        android.widget.RelativeLayout.LayoutParams bp = new android.widget.RelativeLayout.LayoutParams(-2, -2);
        bp.addRule(android.widget.RelativeLayout.CENTER_HORIZONTAL);
        bp.topMargin = Ui.dp(this, 6);
        mLayout.addView(bar, bp);
        kbBtn = bar;
        padBtn = bar;
    }

    private android.view.View topBar;
    private boolean barShown = true;
    private final Runnable hideBar = () -> {
        if (topBar == null) return;
        barShown = false;
        topBar.animate().alpha(0f).setDuration(300).start();
    };

    /** The four buttons at the top fade out after a few seconds so they never block the view; a tap on their place brings them back. */
    private void showBar() {
        if (topBar == null) return;
        barShown = true;
        topBar.animate().alpha(1f).setDuration(150).start();
        handler.removeCallbacks(hideBar);
        handler.postDelayed(hideBar, 3500);
    }

    /** Runs a console command in the engine (it picks the file up within a fraction of a second). */
    private void engineCmd(String cmd) {
        try {
            java.io.File f = new java.io.File(GameFiles.home(this), ".cmd");
            java.io.File tmp = new java.io.File(GameFiles.home(this), ".cmd.tmp");
            try (java.io.FileOutputStream os = new java.io.FileOutputStream(tmp)) { os.write((cmd + "\n").getBytes("UTF-8")); }
            if (!tmp.renameTo(f)) android.util.Log.w("WolfCore", "command file could not be written");
        } catch (Throwable t) { android.util.Log.w("WolfCore", "command failed", t); }
    }

    // ------------------------------------------------------------ the engine's own keyboard
    private GameKeyboard keyboard;

    private void buildKeyboard() {
        keyboard = new GameKeyboard(this, Ui.theme(this), new GameKeyboard.Sink() {
            @Override public void key(int code, boolean down) {
                if (down) org.libsdl.app.SDLActivity.onNativeKeyDown(code);
                else org.libsdl.app.SDLActivity.onNativeKeyUp(code);
            }
            @Override public void text(String s) {
                try { nativeText(s); } catch (Throwable ignored) { }
            }
            @Override public void close() { hideKeyboard(); }
        });
        android.widget.RelativeLayout.LayoutParams kp = new android.widget.RelativeLayout.LayoutParams(-1, -2);
        kp.addRule(android.widget.RelativeLayout.ALIGN_PARENT_BOTTOM);
        kp.leftMargin = kp.rightMargin = Ui.dp(this, 24);
        keyboard.setVisibility(android.view.View.GONE);
        mLayout.addView(keyboard, kp);
    }

    /** A key press from a button: down, then up a moment later. */
    private void tapKey(final int keyCode) {
        org.libsdl.app.SDLActivity.onNativeKeyDown(keyCode);
        handler.postDelayed(() -> org.libsdl.app.SDLActivity.onNativeKeyUp(keyCode), 60);
    }

    /** Round icon button of the top bar. */
    private android.view.View topButton(int icon, android.view.View.OnClickListener click) {
        android.widget.FrameLayout f = new android.widget.FrameLayout(this);
        f.setBackground(Ui.round(this, 0x26FFFFFF, 20));
        android.widget.ImageView i = new android.widget.ImageView(this);
        i.setImageResource(icon);
        i.setColorFilter(0xFFFFFFFF, android.graphics.PorterDuff.Mode.SRC_IN);
        f.addView(i, new android.widget.FrameLayout.LayoutParams(Ui.dp(this, 22), Ui.dp(this, 22), android.view.Gravity.CENTER));
        // while the bar is faded out the first tap only brings it back
        f.setOnClickListener(v -> {
            boolean wasShown = barShown;
            showBar();
            if (wasShown) click.onClick(v);
        });
        android.widget.LinearLayout.LayoutParams lp = new android.widget.LinearLayout.LayoutParams(Ui.dp(this, 40), Ui.dp(this, 40));
        lp.leftMargin = lp.rightMargin = Ui.dp(this, 3);
        f.setLayoutParams(lp);
        return f;
    }

    /** Button size and look sensitivity, changed live while the buttons are being arranged. */
    private void tuneDialog() {
        final Ui.Theme t = Ui.theme(this);
        android.widget.LinearLayout box = new android.widget.LinearLayout(this);
        box.setOrientation(android.widget.LinearLayout.VERTICAL);
        int p = Ui.dp(this, 20);
        box.setPadding(p, Ui.dp(this, 6), p, 0);
        box.addView(tuneRow(t, "Button size", 60, 160, Prefs.touchSize(this), n -> {
            Prefs.setTouchSize(this, n);
            overlay.setSizePercent(n);
        }));
        box.addView(tuneRow(t, "Look sensitivity", 40, 250, Prefs.touchLook(this), n -> {
            Prefs.setTouchLook(this, n);
            overlay.setLookPercent(n);
        }));
        new Dlg(this).setTitle("Tune controls").setView(box).setPositiveButton("Done", null).show();
    }

    private android.view.View tuneRow(Ui.Theme t, String name, int min, int max, int value, Ui.IntSetter set) {
        Ui.SliderView sv = new Ui.SliderView(this, t, name, min, max, value, " %", set);
        sv.setPadding(0, 0, 0, Ui.dp(this, 10));
        return sv;
    }

    private android.widget.SeekBar styledSeek(Ui.Theme t) { return Ui.styledSeek(this, t); }

    // ------------------------------------------------------------ in-game button editor
    private android.widget.LinearLayout editBar;
    private android.widget.TextView editName, editVis;
    private android.widget.SeekBar editSize;
    private TouchOverlay.El editCur;

    private android.widget.TextView chip(Ui.Theme t, String s, boolean primary) {
        android.widget.TextView v = Ui.text(this, s, 13, primary ? t.on : t.text, true);
        v.setGravity(android.view.Gravity.CENTER);
        v.setPadding(Ui.dp(this, 14), 0, Ui.dp(this, 14), 0);
        v.setBackground(Ui.round(this, primary ? t.acc : t.field, 18));
        v.setClickable(true);
        android.widget.LinearLayout.LayoutParams lp = new android.widget.LinearLayout.LayoutParams(-2, Ui.dp(this, 36));
        lp.leftMargin = Ui.dp(this, 8);
        v.setLayoutParams(lp);
        return v;
    }

    private void toggleEdit() {
        if (overlay == null) return;
        if (overlay.isEditing()) {
            overlay.setEditMode(false);
            if (editBar != null) editBar.setVisibility(android.view.View.GONE);
            if (kbBtn != null) { kbBtn.setVisibility(android.view.View.VISIBLE); padBtn.setVisibility(android.view.View.VISIBLE); }
            showBar();
            return;
        }
        if (kbBtn != null) { kbBtn.setVisibility(android.view.View.GONE); padBtn.setVisibility(android.view.View.GONE); }
        hideKeyboard();
        final Ui.Theme t = Ui.theme(this);
        if (editBar == null) {
            editBar = new android.widget.LinearLayout(this);
            editBar.setGravity(android.view.Gravity.CENTER_VERTICAL);
            editBar.setPadding(Ui.dp(this, 14), Ui.dp(this, 6), Ui.dp(this, 8), Ui.dp(this, 6));
            editBar.setBackground(Ui.glass(this, t, 28));
            editName = Ui.text(this, "Tap a button", 14, t.text, true);
            editName.setMinWidth(Ui.dp(this, 84));
            editBar.addView(editName);
            editSize = styledSeek(t);
            editSize.setMax(150);
            editSize.setEnabled(false);
            editSize.setOnSeekBarChangeListener(new android.widget.SeekBar.OnSeekBarChangeListener() {
                @Override public void onProgressChanged(android.widget.SeekBar sb, int p, boolean user) {
                    if (user && editCur != null) { editCur.scale = (p + 50) / 100f; overlay.invalidate(); }
                }
                @Override public void onStartTrackingTouch(android.widget.SeekBar sb) {}
                @Override public void onStopTrackingTouch(android.widget.SeekBar sb) { overlay.persist(); }
            });
            editBar.addView(editSize, new android.widget.LinearLayout.LayoutParams(Ui.dp(this, 120), Ui.dp(this, 36)));
            editVis = chip(t, "Hide", false);
            editVis.setOnClickListener(v -> {
                if (editCur == null) return;
                editCur.visible = !editCur.visible;
                editVis.setText(editCur.visible ? "Hide" : "Show");
                overlay.persist();
                overlay.invalidate();
            });
            editBar.addView(editVis);
            android.widget.FrameLayout tune = Ui.iconButton(this, t, R.drawable.ic_tune, 36);
            tune.setOnClickListener(v -> tuneDialog());
            android.widget.LinearLayout.LayoutParams tp = new android.widget.LinearLayout.LayoutParams(Ui.dp(this, 36), Ui.dp(this, 36));
            tp.leftMargin = Ui.dp(this, 8);
            editBar.addView(tune, tp);
            android.widget.TextView reset = chip(t, "Reset", false);
            reset.setOnClickListener(v -> new Dlg(this)
                .setTitle("Reset layout?")
                .setMessage("All buttons of this game go back to their default place and size.")
                .setPositiveButton("Reset", (d, w) -> {
                    for (TouchOverlay.El e : overlay.elements()) e.reset();
                    overlay.persist();
                    overlay.select(null);
                })
                .setNegativeButton("Cancel", null).show());
            editBar.addView(reset);
            android.widget.TextView done = chip(t, "Done", true);
            done.setOnClickListener(v -> toggleEdit());
            editBar.addView(done);
            android.widget.RelativeLayout.LayoutParams bp = new android.widget.RelativeLayout.LayoutParams(-2, -2);
            bp.addRule(android.widget.RelativeLayout.CENTER_HORIZONTAL);
            bp.topMargin = Ui.dp(this, 8);
            mLayout.addView(editBar, bp);
            overlay.setListener(e -> {
                editCur = e;
                if (e == null) { editName.setText("Tap a button"); editSize.setEnabled(false); editVis.setText("Hide"); }
                else {
                    editName.setText(e.id.equals("stick") ? "MOVE stick" : e.label.length() <= 3 ? e.id.toUpperCase() : e.label);
                    editSize.setEnabled(true);
                    editSize.setProgress(Math.round(e.scale * 100) - 50);
                    editVis.setText(e.visible ? "Hide" : "Show");
                }
            });
        }
        editBar.setVisibility(android.view.View.VISIBLE);
        editBar.bringToFront();
        overlay.setEditMode(true);
    }

    private void hideKeyboard() {
        if (keyboard == null) return;
        keyboard.reset();
        keyboard.setVisibility(android.view.View.GONE);
    }

    private void toggleKeyboard() {
        if (keyboard == null) return;
        if (keyboard.getVisibility() == android.view.View.VISIBLE) { hideKeyboard(); return; }
        keyboard.setVisibility(android.view.View.VISIBLE);
        keyboard.bringToFront();
    }

    @Override public void onWindowFocusChanged(boolean f) { super.onWindowFocusChanged(f); if (f) Fullscreen.immersive(this); }
    @Override protected void onResume()  { super.onResume(); handler.post(poll); }
    @Override public void onBackPressed() {
        // while editing the buttons, Back (or the edge swipe) only closes the editor
        if (keyboard != null && keyboard.getVisibility() == android.view.View.VISIBLE) { hideKeyboard(); return; }
        if (overlay != null && overlay.isEditing()) { toggleEdit(); return; }
        // watchdog: if the engine does not shut down by itself, end the process
        handler.postDelayed(() -> android.os.Process.killProcess(android.os.Process.myPid()), 3000);
        super.onBackPressed();
    }

    @Override protected void onDestroy() {
        boolean quitting = isFinishing();
        super.onDestroy();
        ConfigSync.push(this);       // the engine wrote its config while quitting
        // the engine keeps static state: start from a clean process next time (no black screen)
        if (quitting) { try { new java.io.File(GameFiles.home(this), ".running").delete(); } catch (Exception ignored) { } }
        android.os.Process.killProcess(android.os.Process.myPid());
    }
    @Override protected void onPause()   { handler.removeCallbacks(poll); syncConfigAsync(); super.onPause(); }
}

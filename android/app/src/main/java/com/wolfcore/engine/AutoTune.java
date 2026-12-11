package com.wolfcore.engine;

import android.app.ActivityManager;
import android.content.Context;
import android.graphics.Point;
import android.os.Build;
import android.util.DisplayMetrics;
import android.view.Display;
import android.view.WindowManager;

/**
 * Smart setup: picks render resolution, FOV, FPS limit and texture detail from the phone itself
 * (screen size, aspect ratio, memory). The goal is a stable game, not the highest numbers.
 */
final class AutoTune {
    private AutoTune() { }

    static final class Result {
        int scale, fov, fps, detail;
        int screenW, screenH, renderW, renderH, tier;
        float refresh, ramGb;
        String device, note;       // set when the phone is one we know

        String summary() {
            String[] tiers = {"Entry", "Mid-range", "High-end"};
            return (device != null ? "Phone: " + device + "\n" : "")
                 + "Screen: " + screenW + " x " + screenH + " @ " + Math.round(refresh) + " Hz\n"
                 + "Memory: " + String.format(java.util.Locale.US, "%.1f", ramGb) + " GB  (" + tiers[tier] + ")\n\n"
                 + "Render resolution: " + scale + " %  (" + renderW + " x " + renderH + ")\n"
                 + "Field of view: " + fov + "\u00B0\n"
                 + "FPS limit: " + fps + "\n"
                 + "Texture detail: " + Prefs.DETAIL_NAMES[detail]
                 + (note != null ? "\n\n" + note : "");
        }
    }

    /** Phones we have tested (or have logs from). Matched on Build.MODEL; -1 keeps what the smart setup computed. */
    private static final class Profile {
        final String model, name, note;
        final int fps, detail;
        Profile(String model, String name, int fps, int detail, String note) {
            this.model = model; this.name = name; this.fps = fps; this.detail = detail; this.note = note;
        }
    }

    private static final Profile[] PROFILES = {
        new Profile("GT60 PRO", "Condor GT60 PRO (Mali-G57)", 60, 1,
            "Medium texture detail and 60 FPS: this GPU is mid-range. All three games run on this phone."),
        new Profile("SM-M145F", "Samsung Galaxy M14 (Adreno 610)", 60, 2,
            "60 FPS with low texture detail, because this GPU is entry level. Single player and multiplayer run on this phone. "
          + "Co-op can freeze on the loading screen with this GPU; this is being investigated."),
    };

    private static Profile profile() {
        String m = Build.MODEL == null ? "" : Build.MODEL.toUpperCase(java.util.Locale.US);
        for (Profile p : PROFILES) if (m.contains(p.model)) return p;
        return null;
    }

    static Result compute(Context c, String game) {
        Result r = new Result();
        int w = 1920, h = 1080;
        float hz = 60f;
        try {
            WindowManager wm = (WindowManager) c.getSystemService(Context.WINDOW_SERVICE);
            Display d = wm.getDefaultDisplay();
            Point p = new Point();
            d.getRealSize(p);
            w = Math.max(p.x, p.y);
            h = Math.min(p.x, p.y);
            hz = d.getRefreshRate();
        } catch (Throwable ignored) { }
        float ram = 4f;
        try {
            ActivityManager am = (ActivityManager) c.getSystemService(Context.ACTIVITY_SERVICE);
            ActivityManager.MemoryInfo mi = new ActivityManager.MemoryInfo();
            am.getMemoryInfo(mi);
            ram = mi.totalMem / (1024f * 1024f * 1024f);
        } catch (Throwable ignored) { }

        int tier = ram >= 7.5f ? 2 : ram >= 4.5f ? 1 : 0;
        if (Build.VERSION.SDK_INT < 26) tier = 0;
        int[] target = {480, 720, 900};     // render height (short side) per tier
        int scale = Math.round(100f * Math.min(1f, (float) target[tier] / h));
        scale = 100;                       // lower resolutions are switched off until they work on every phone

        // FOV: the engine's value is the horizontal angle; keep the vertical angle near 65 degrees
        double aspect = (double) w / h;
        double hf = Math.toDegrees(2 * Math.atan(aspect * Math.tan(Math.toRadians(65) / 2)));
        int fov = (int) (Math.round(hf / 5.0) * 5);
        fov = Math.max(90, Math.min(110, fov));
        if (Prefs.aspect(c, game) > 0) fov = 90;    // widescreen fix: 90 is the 4:3 angle, the engine widens it to the screen

        r.screenW = w; r.screenH = h; r.refresh = hz; r.ramGb = ram; r.tier = tier;
        r.scale = scale;
        r.renderW = Math.max(320, Math.round(w * scale / 200f) * 2);
        r.renderH = Math.max(240, Math.round(h * scale / 200f) * 2);
        r.fov = fov;
        r.fps = tier == 0 ? 30 : 60;           // 30 or 60: steady frame times beat peak numbers
        r.detail = tier == 2 ? 0 : tier == 1 ? 1 : 2;
        Profile p = profile();
        if (p != null) {
            r.device = p.name;
            r.note = p.note;
            if (p.fps > 0) r.fps = p.fps;
            if (p.detail >= 0) r.detail = p.detail;
        }
        return r;
    }

    static void apply(Context c, String game, Result r) {
        Prefs.setRenderScale(c, game, r.scale);
        Prefs.setFov(c, game, r.fov);
        Prefs.setFpsLimit(c, game, r.fps);
        Prefs.setTexDetail(c, game, r.detail);
        Prefs.setAutoTuned(c, game, true);
    }

    /** First start of a game: set it up for this phone once, the user can change everything afterwards. */
    static void firstRun(Context c, String game) {
        if (!Prefs.autoTuned(c, game)) apply(c, game, compute(c, game));
        else {
            // one-time: an earlier Smart setup chose a wide FOV (110) that is too much on top of the widescreen fix
            android.content.SharedPreferences s = c.getSharedPreferences("wolfcore", Context.MODE_PRIVATE);
            // one-time: known phones get their own FPS and texture defaults (an older Smart setup chose 30 FPS for one of them)
            Profile pr = profile();
            if (pr != null && !s.getBoolean(game + "_profile_v2", false)) {
                s.edit().putBoolean(game + "_profile_v2", true).apply();
                Prefs.setFpsLimit(c, game, pr.fps);
                if (pr.detail >= 0) Prefs.setTexDetail(c, game, pr.detail);
            }
            if (!s.getBoolean(game + "_aspect_mig", false)) {
                s.edit().putBoolean(game + "_aspect_mig", true).apply();
                if (Prefs.aspect(c, game) > 0 && Prefs.fov(c, game) > 100) Prefs.setFov(c, game, 90);
            }
        }
    }
}

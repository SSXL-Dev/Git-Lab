package com.wolfcore.engine;

import android.content.Context;
import android.content.SharedPreferences;

/** Saved app settings. */
final class Prefs {
    private Prefs() {}

    static final String DEFAULT_DATA = "/storage/emulated/0/.RTCW";
    static final int FPS_MIN = 30, FPS_MAX = 333;     // 333 is the highest rate the Quake 3 engines keep their physics right at
    private static final int[] OLD_FPS = {0, 30, 60, 90, 120};

    private static SharedPreferences sp(Context c) {
        return c.getSharedPreferences("wolfcore", Context.MODE_PRIVATE);
    }

    static String dataDir(Context c) { return sp(c).getString("data", DEFAULT_DATA); }
    static void setDataDir(Context c, String v) { sp(c).edit().putString("data", v).apply(); }


    static String lastGame(Context c) { return sp(c).getString("last_game", "sp"); }
    static void setLastGame(Context c, String g) { sp(c).edit().putString("last_game", g).apply(); }

    // touch controls: percentages
    static int touchOpacity(Context c) { return sp(c).getInt("t_opacity", 70); }
    static void setTouchOpacity(Context c, int v) { sp(c).edit().putInt("t_opacity", v).apply(); }
    static int touchSize(Context c) { return sp(c).getInt("t_size", 100); }
    static void setTouchSize(Context c, int v) { sp(c).edit().putInt("t_size", v).apply(); }
    static int touchLook(Context c) {
        int v = sp(c).getInt("t_look", 100);
        return v < 40 || v > 250 ? 100 : v; // old builds also wrote the look-pad type (0/1) under this key
    }
    static void setTouchLook(Context c, int v) { sp(c).edit().putInt("t_look", v).apply(); }

    // ---- per-game settings (key prefix = "main" / "coopmain")
    static boolean showFps(Context c, String g) { return sp(c).getBoolean(g + "_fps", false); }
    static void setShowFps(Context c, String g, boolean v) { sp(c).edit().putBoolean(g + "_fps", v).apply(); }

    /** FPS limit of a game: 0 = engine default, otherwise FPS_MIN..FPS_MAX. */
    /** Saved servers, newest first: {name, address}. The name may be empty. */
    static java.util.List<String[]> savedServers(Context c, String g) {
        java.util.List<String[]> l = new java.util.ArrayList<>();
        for (String line : sp(c).getString(g + "_recent", "").split("\n")) {
            if (line.isEmpty()) continue;
            int t = line.indexOf('\t');
            l.add(t < 0 ? new String[]{"", line} : new String[]{line.substring(0, t), line.substring(t + 1)});
        }
        return l;
    }
    static void setSavedServers(Context c, String g, java.util.List<String[]> l) {
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < l.size() && i < 12; i++) b.append(l.get(i)[0]).append('\t').append(l.get(i)[1]).append('\n');
        sp(c).edit().putString(g + "_recent", b.toString()).apply();
    }
    /** A joined server goes to the top; a name given before is kept. */
    static void addSavedServer(Context c, String g, String addr) {
        java.util.List<String[]> l = savedServers(c, g);
        String name = "";
        for (int i = l.size() - 1; i >= 0; i--) if (l.get(i)[1].equals(addr)) name = l.remove(i)[0];
        l.add(0, new String[]{name, addr});
        setSavedServers(c, g, l);
    }

    static String relay(Context c) { return sp(c).getString("relay", ""); }
    static void setRelay(Context c, String s) { sp(c).edit().putString("relay", s.trim()).apply(); }

    static int fpsLimit(Context c, String g) {
        if (sp(c).contains(g + "_fpsv")) return sp(c).getInt(g + "_fpsv", 0);
        int i = sp(c).getInt(g + "_fpslimit", 0);          // value saved by an older version (list index)
        return OLD_FPS[Math.max(0, Math.min(i, OLD_FPS.length - 1))];
    }
    static void setFpsLimit(Context c, String g, int v) { sp(c).edit().putInt(g + "_fpsv", v <= 0 ? 0 : Math.max(FPS_MIN, Math.min(FPS_MAX, v))).apply(); }
    static String fpsText(Context c, String g) { int v = fpsLimit(c, g); return v == 0 ? "Engine default" : v + " FPS"; }

    static String startup(Context c, String g) { return sp(c).getString(g + "_startup", ""); }
    static void setStartup(Context c, String g, String v) { sp(c).edit().putString(g + "_startup", v).apply(); }

    static final String[] ASPECT_NAMES = {"Stretch to screen", "4:3 (black bars on the sides)", "Widescreen fix (recommended)"};
    /** 0 = stretch, 1 = 4:3 with side bars, 2 = widescreen fix (menus stay 4:3, HUD and FOV correct). */
    static int aspect(Context c, String g) { return Math.max(0, Math.min(2, sp(c).getInt(g + "_aspect", 2))); }
    static void setAspect(Context c, String g, int v) { sp(c).edit().putInt(g + "_aspect", v).apply(); }
    static int fov(Context c, String g) { return sp(c).getInt(g + "_fov", 90); }
    static void setFov(Context c, String g, int v) { sp(c).edit().putInt(g + "_fov", v).apply(); }

    static int volume(Context c, String g) { return sp(c).getInt(g + "_vol", 100); }
    static void setVolume(Context c, String g, int v) { sp(c).edit().putInt(g + "_vol", v).apply(); }

    static int musicVolume(Context c, String g) { return sp(c).getInt(g + "_music", 60); }
    static void setMusicVolume(Context c, String g, int v) { sp(c).edit().putInt(g + "_music", v).apply(); }

    static int renderScale(Context c, String g) { return 100; }
    static void setRenderScale(Context c, String g, int v) { sp(c).edit().putInt(g + "_scale", v).apply(); }

    static final String[] DETAIL_NAMES = {"High", "Medium", "Low", "Lowest"};
    static int texDetail(Context c, String g) { return sp(c).getInt(g + "_detail", 0); }
    static void setTexDetail(Context c, String g, int v) { sp(c).edit().putInt(g + "_detail", v).apply(); }

    static boolean autoTuned(Context c, String g) { return sp(c).getBoolean(g + "_autotuned", false); }
    static void setAutoTuned(Context c, String g, boolean v) { sp(c).edit().putBoolean(g + "_autotuned", v).apply(); }

    static boolean haptics(Context c) { return sp(c).getBoolean("t_haptic", true); }
    static void setHaptics(Context c, boolean v) { sp(c).edit().putBoolean("t_haptic", v).apply(); }

    // ---- touch controls
    static boolean touchGrid(Context c) { return sp(c).getBoolean("t_grid", true); }
    static void setTouchGrid(Context c, boolean on) { sp(c).edit().putBoolean("t_grid", on).apply(); }
    static boolean fixedStick(Context c) { return sp(c).getBoolean("t_fixed", false); }
    /** Move control: 0 floating analog stick, 1 fixed analog stick, 2 square pad. */
    static final String[] MOVE_NAMES = {"Analog stick (appears where you touch)", "Analog stick (fixed place)", "Square pad"};
    static int moveType(Context c) {
        int v = sp(c).getInt("t_move", fixedStick(c) ? 1 : 0);
        return v < 0 || v >= MOVE_NAMES.length ? 2 : v;
    }
    static void setMoveType(Context c, int v) { sp(c).edit().putInt("t_move", v).apply(); }
    /** Look control: 0 drag anywhere on the screen, 1 a square pad of its own. */
    static final String[] LOOK_NAMES = {"Drag anywhere", "Square pad"};
    static int lookType(Context c) {
        int v = sp(c).getInt("t_looktype", 1);
        return v < 0 || v >= LOOK_NAMES.length ? 1 : v;
    }
    static void setLookType(Context c, int v) { sp(c).edit().putInt("t_looktype", v).apply(); }
    static void setFixedStick(Context c, boolean v) { sp(c).edit().putBoolean("t_fixed", v).apply(); }

    static boolean invertY(Context c) { return sp(c).getBoolean("t_invy", false); }
    static void setInvertY(Context c, boolean v) { sp(c).edit().putBoolean("t_invy", v).apply(); }

    /** Saved button layout of one game ("id:x:y:scale:visible" per line), empty = defaults. */
    static String layout(Context c, String g) { return sp(c).getString("t_layout_" + g, ""); }
    static void setLayout(Context c, String g, String v) { sp(c).edit().putString("t_layout_" + g, v).apply(); }
}

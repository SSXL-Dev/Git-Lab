package com.wolfcore.engine;

import android.Manifest;
import android.content.Context;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Environment;
import android.system.Os;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

/** Where the game data lives and how the game modules are made visible to the engine. */
final class GameFiles {
    private GameFiles() {}

    /** Private folder of the app: configs, saves and the coopmain mod (fs_homepath). */
    static File home(Context c) {
        // internal storage: symlinks are not allowed on external/shared storage (EACCES)
        File r = new File(c.getFilesDir(), "WolfCore");
        r.mkdirs();
        return r;
    }

    /** Folder chosen in Settings that holds the original game files (fs_basepath). */
    static File data(Context c) {
        return new File(Prefs.dataDir(c));
    }

    /** Case-insensitive child lookup (the folder may be called Main or main). */
    static File child(File dir, String name) {
        File[] list = dir.listFiles();
        if (list != null) {
            for (File f : list) if (f.getName().equalsIgnoreCase(name)) return f;
        }
        return null;
    }

    static boolean hasBaseData(Context c) {
        File main = child(data(c), "main");
        return main != null && child(main, "pak0.pk3") != null;
    }

    /** Game ids: "sp" (single player), "mp" (multiplayer), "coopmain" (co-op). Folder of the game: */
    static String dirOf(String game) {
        return "coopmain".equals(game) ? "coopmain" : "main";
    }

    /** Engine library of the game (libmain.so = co-op, libmain_sp.so, libmain_mp.so). */
    static String libOf(String game) {
        return "sp".equals(game) ? "main_sp" : "mp".equals(game) ? "main_mp" : "main";
    }

    /** Files the game needs and the data folder does not have: mp_pak0..5 (1.41) for MP and co-op, sp_pak1 for SP. */
    static String missingPaks(Context c, String game) {
        File main = child(data(c), "main");
        StringBuilder sb = new StringBuilder();
        if ("sp".equals(game)) {
            if (main == null || child(main, "sp_pak1.pk3") == null) sb.append("sp_pak1.pk3");
            return sb.toString();
        }
        for (int i = 0; i <= 5; i++) {
            String n = "mp_pak" + i + ".pk3";
            if (main == null || child(main, n) == null) sb.append(n).append("  ");
        }
        return sb.toString().trim();
    }

    /**
     * Key binds used by the touch buttons. They can't be passed as command line arguments
     * (the engine splits the line at every '+'), so they go into an autoexec file.
     */
    static void writeAutoexec(Context c, int width, int height, String game) throws Exception {
        String common =
            "bind w \"+forward\"\n" + "bind s \"+back\"\n" +
            "bind a \"+moveleft\"\n" + "bind d \"+moveright\"\n" +
            "bind SPACE \"+moveup\"\n" + "bind c \"+movedown\"\n" +
            "bind e \"+activate\"\n" + "bind r \"+reload\"\n" +
            "bind [ \"weapprev\"\n" + "bind ] \"weapnext\"\n" +
            "bind MOUSE1 \"+attack\"\n" + "bind SHIFT \"+sprint\"\n" +
            "bind q \"+leanleft\"\n" + "bind x \"+leanright\"\n" + "bind g \"weapalt\"\n" +
            "bind F5 \"savegame quicksave\"\n" + "bind F9 \"loadgame quicksave\"\n" + "bind TAB \"+scores\"\n" + "bind t \"messagemode\"\n" + "bind z \"+zoom\"\n" + "bind f \"+kick\"\n" +   // the extra touch buttons
            // Settings that suit every phone. This file runs after the saved config and before
            // video and sound start, so these values always win.
            "set sv_pure 0\n" +
            "set com_recommendedSet 1\n" +               // skip the desktop auto config (800x600)
            "set r_fullscreen 1\n" + "set r_mode -1\n" +
            "set cg_fixedAspect @ASPECT@\nset cg_fixedAspectFOV 0\n" +   // widescreen fix: cg_fov is the 4:3 angle, the engine widens it
            
            "set r_customwidth @W@\nset r_customheight @H@\n" +
            "set r_customaspect 1\n" +
            "set r_swapInterval 1\n" +                    // vsync, no tearing, saves battery
            "set r_texturemode GL_LINEAR_MIPMAP_NEAREST\n" +  // cheaper filtering, looks the same on a phone
            "set r_ext_texture_filter_anisotropic 0\n" +
            "set r_subdivisions 4\n" + "set r_vertexlight 0\n" +
            "set cg_brassTime 1000\n" +                   // fewer shell casings to draw
            "set s_useOpenAL 1\nset s_alDriver libopenal.so\nset s_sdlSpeed 44100\n" + "set s_sdlDevSamps 1024\n" + "set s_sdlChannels 2\n";
        for (String dirName : new String[] {game}) {
            // settings of this game (Library -> game settings)
            int lim = Prefs.fpsLimit(c, dirName);
            int[] rs = renderSize(c, game, width, height);
            int rw = rs[0], rh = rs[1];
            String cfg = common.replace("@W@", String.valueOf(rw)).replace("@H@", String.valueOf(rh))
                .replace("@ASPECT@", String.valueOf(Prefs.aspect(c, game)));
            // Values the player can change in the game menus are only written when the app's own settings changed
            // (or the engine has no saved config yet), otherwise they would be reset at every start.
            String tun = (lim > 0 ? "set com_maxfps " + lim : "reset com_maxfps") + "\n"
                + "set r_picmip " + Math.max(0, Math.min(3, Prefs.texDetail(c, dirName))) + "\n"
                + "set cg_drawFPS " + (Prefs.showFps(c, dirName) ? 1 : 0) + "\n"
                + "set cg_fov " + Prefs.fov(c, dirName) + "\n"
                + "set s_volume " + (Prefs.volume(c, dirName) / 100f) + "\n"
                + "set s_musicvolume " + (Prefs.musicVolume(c, dirName) / 100f) + "\n";
            android.content.SharedPreferences sps = c.getSharedPreferences("wolfcore", Context.MODE_PRIVATE);
            boolean hasSaved = false;
            File[] have = new File(home(c), dirOf(game)).listFiles();
            if (have != null) for (File f : have) if (f.getName().toLowerCase().startsWith("wolfconfig")) hasSaved = true;
            if (!hasSaved || !tun.equals(sps.getString(game + "_applied", ""))) {
                cfg += tun;
                sps.edit().putString(game + "_applied", tun).apply();
            }
            File dir = new File(home(c), dirOf(game));
            dir.mkdirs();
            for (String name : new String[] {"autoexec.coop.cfg", "autoexec.cfg"}) {
                try (OutputStream os = new FileOutputStream(new File(dir, name))) {
                    os.write(cfg.getBytes("UTF-8"));
                }
            }
        }
    }

    /** Size the engine renders at: the screen scaled by the game's "Render resolution" setting (even numbers). */
    static int[] renderSize(Context c, String game, int width, int height) {
        // always the real screen size: a smaller picture ended up in a corner of the screen on some phones
        return new int[] { width, height };
    }

    private static boolean isLink(File f) {
        try { return android.system.OsConstants.S_ISLNK(android.system.Os.lstat(f.getPath()).st_mode); }
        catch (Throwable t) { return false; }
    }

    /** Deletes the engine's own saved files (configs, history); saves and symlinks are left alone. */
    static int resetEngineConfig(Context c) {
        int n = ConfigSync.clear(c);
        for (String dirName : new String[] {"coopmain", "main"}) {
            File[] list = new File(home(c), dirName).listFiles();
            if (list == null) continue;
            for (File f : list) {
                try {
                    if (!f.isFile() || isLink(f)) continue;
                    String nm = f.getName().toLowerCase();
                    if (nm.endsWith(".cfg") || nm.contains("history") || nm.endsWith(".dat")) { if (f.delete()) n++; }
                } catch (Exception ignored) { }
            }
        }
        return n;
    }

    static boolean hasStorageAccess(Context c) {
        if (Build.VERSION.SDK_INT >= 30) return Environment.isExternalStorageManager();
        return c.checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE)
                == PackageManager.PERMISSION_GRANTED;
    }

    /** The name of a game, also the name of its folder in Documents. */
    static String title(String game) {
        return "sp".equals(game) ? "ioRTCW-SP" : "mp".equals(game) ? "ioRTCW-MP" : "RTCW-COOP";
    }

    /** Documents/WolfCore-Engine/<game>: the settings (config) and the engine.log of one game. */
    static File docs(String game) {
        return new File(android.os.Environment.getExternalStoragePublicDirectory(
                android.os.Environment.DIRECTORY_DOCUMENTS), "WolfCore-Engine/" + title(game));
    }

    /** engine.log of the game played last; in the app folder while there is no access to Documents. */
    static File engineLog(Context c) {
        File d = docs(Prefs.lastGame(c));
        d.mkdirs();
        if (!hasStorageAccess(c) || !d.isDirectory() || !d.canWrite()) {
            d = home(c);
            d.mkdirs();
        }
        return new File(d, "engine.log");
    }

    /**
     * The coop mod data (sp_pak_coop1.pk3) is bundled in the app, built from the same sources as
     * the engine. It is put in <data>/coopmain, replacing any older copy the user had there.
     * Returns false when the folder can't be written.
     */
    static boolean installCoopPak(Context c) {
        try {
            File d = child(data(c), "coopmain");
            if (d == null) { d = new File(data(c), "coopmain"); d.mkdirs(); }
            if (!d.isDirectory()) return false;
            long stamp = 0;
            try { stamp = c.getPackageManager().getPackageInfo(c.getPackageName(), 0).lastUpdateTime; } catch (Exception ignored) { }
            android.content.SharedPreferences sp = c.getSharedPreferences("wolfcore", Context.MODE_PRIVATE);
            File have = new File(d, "sp_pak_coop1.pk3");
            if (stamp != 0 && have.isFile() && sp.getLong("pak_stamp", -1) == stamp) return true;
            File old = child(d, "sp_pak_coop1.pk3");
            long size;
            try (java.io.InputStream in = c.getAssets().open("coop/sp_pak_coop1.pk3")) {
                size = 0; byte[] b = new byte[65536]; int n;
                while ((n = in.read(b)) > 0) size += n;
            }
            if (old != null && old.length() == size) return true;   // already the bundled one
            if (old != null && !old.delete()) return false;
            File out = new File(d, "sp_pak_coop1.pk3");
            try (java.io.InputStream in = c.getAssets().open("coop/sp_pak_coop1.pk3");
                 OutputStream os = new FileOutputStream(out)) {
                byte[] b = new byte[65536]; int n;
                while ((n = in.read(b)) > 0) os.write(b, 0, n);
            }
            sp.edit().putLong("pak_stamp", stamp).apply();
            return true;
        } catch (Exception e) {
            android.util.Log.e("WolfCore", "Could not install the coop pk3", e);
            return false;
        }
    }

    /**
     * The engine looks for coopmain/<name>.coop.aarch64.so. The real libraries are in the app's
     * native library directory, so we create symlinks with the names the engine expects.
     */
    static void linkModules(Context c) throws Exception {
        String nat = c.getApplicationInfo().nativeLibraryDir;
        File dir = new File(home(c), "coopmain");
        dir.mkdirs();
        File mainDir = new File(home(c), "main");
        mainDir.mkdirs();
        String[][] map = {
            {"libcgame_coop.so",  "coopmain/cgame.coop.aarch64.so"},
            {"libqagame_coop.so", "coopmain/qagame.coop.aarch64.so"},
            {"libui_coop.so",     "coopmain/ui.coop.aarch64.so"},
            {"libcgame_sp.so",    "main/cgame.sp.aarch64.so"},
            {"libqagame_sp.so",   "main/qagame.sp.aarch64.so"},
            {"libui_sp.so",       "main/ui.sp.aarch64.so"},
            {"libcgame_mp.so",    "main/cgame.mp.aarch64.so"},
            {"libqagame_mp.so",   "main/qagame.mp.aarch64.so"},
            {"libui_mp.so",       "main/ui.mp.aarch64.so"},
        };
        for (String[] m : map) {
            File link = new File(home(c), m[1]);
            link.delete(); // also removes a stale or dangling symlink
            Os.symlink(nat + "/" + m[0], link.getAbsolutePath());
        }
    }
}

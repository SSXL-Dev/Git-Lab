package com.wolfcore.engine;

import android.content.Context;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

/**
 * Keeps the engine's saved settings (wolfconfig*.cfg: key binds, graphics, sound...) visible, one folder per game:
 *
 *   Documents/WolfCore-Engine/ioRTCW-SP/config    wolfconfig.cfg
 *   Documents/WolfCore-Engine/ioRTCW-MP/config    wolfconfig_mp.cfg
 *   Documents/WolfCore-Engine/RTCW-COOP/config    wolfconfig.coop.cfg
 *
 * The engine itself works in the app's private folder (modules must be executable there); this copies the files
 * in before the game starts and back out while it runs and when it is left, so they survive reinstalls too.
 */
final class ConfigSync {
    private ConfigSync() { }

    private static final String[] GAMES = {"sp", "mp", "coopmain"};

    static File dir(String game) { return new File(GameFiles.docs(game), "config"); }

    /** SP and MP share the engine folder "main": their files are told apart by name. */
    private static boolean belongs(String game, String file) {
        if ("coopmain".equals(game)) return true;
        String n = file.toLowerCase();
        return "mp".equals(game) == (n.contains("_mp") || n.equals("rtcwkey"));
    }

    private static boolean wanted(File f) {
        if (!f.isFile()) return false;
        String n = f.getName().toLowerCase();
        if (n.startsWith("autoexec") || n.equals("default.cfg")) return false;
        return n.endsWith(".cfg") || n.equals("rtcwkey");
    }

    private static void copy(File from, File to) throws Exception {
        File tmp = new File(to.getParentFile(), to.getName() + ".tmp");
        try (InputStream in = new FileInputStream(from); OutputStream os = new FileOutputStream(tmp)) {
            byte[] b = new byte[16384];
            int r;
            while ((r = in.read(b)) > 0) os.write(b, 0, r);
        }
        to.delete();
        if (!tmp.renameTo(to)) { tmp.delete(); throw new java.io.IOException("rename failed"); }
        to.setLastModified(from.lastModified());
    }

    private static void sync(File fromDir, File toDir, String game) throws Exception {
        File[] list = fromDir.listFiles();
        if (list == null) return;
        toDir.mkdirs();
        for (File f : list) {
            if (!wanted(f) || !belongs(game, f.getName())) continue;
            File t = new File(toDir, f.getName());
            if (!t.isFile() || f.lastModified() > t.lastModified() + 1000 || f.length() != t.length()
                    && f.lastModified() >= t.lastModified()) {
                copy(f, t);
            }
        }
    }

    /**
     * Checked at every start. Documents is the master copy: if a folder or a file was deleted, the engine's own copy
     * is dropped too, so the game starts from the defaults (and writes fresh files) instead of bringing the old
     * ones back or refusing to start. Settings of earlier versions (.RTCW/config) are moved over once.
     */
    static synchronized void ensure(Context c) {
        try {
            if (!GameFiles.hasStorageAccess(c)) return;
            android.content.SharedPreferences sp = c.getSharedPreferences("wolfcore", Context.MODE_PRIVATE);
            for (String g : GAMES) {
                File cd = dir(g);
                String d = GameFiles.dirOf(g);
                boolean moved = sp.getBoolean("moved_" + g, false);
                if (!moved) {
                    sync(new File(new File(GameFiles.data(c), "config"), d), cd, g);
                    sp.edit().putBoolean("moved_" + g, true).apply();
                }
                boolean reset = moved && !cd.isDirectory();
                cd.mkdirs();
                if (!cd.isDirectory()) continue;                     // Documents can't be written: keep everything
                File[] have = new File(GameFiles.home(c), d).listFiles();
                if (moved && have != null) for (File f : have) {
                    if (wanted(f) && belongs(g, f.getName()) && !new File(cd, f.getName()).isFile()) { f.delete(); reset = true; }
                }
                if (reset) sp.edit().remove("coopmain".equals(g) ? "coopmain_applied" : g + "_applied").apply();
            }
        } catch (Throwable ignored) { }
    }

    /** Before the game starts: the saved settings go from Documents into the engine folder. */
    static synchronized void pull(Context c) {
        try {
            if (!GameFiles.hasStorageAccess(c)) return;
            for (String g : GAMES) sync(dir(g), new File(GameFiles.home(c), GameFiles.dirOf(g)), g);
        } catch (Throwable ignored) { }
    }

    /** While playing and when leaving: what the engine saved is copied to Documents. */
    static synchronized void push(Context c) {
        try {
            if (!GameFiles.hasStorageAccess(c)) return;
            for (String g : GAMES) sync(new File(GameFiles.home(c), GameFiles.dirOf(g)), dir(g), g);
        } catch (Throwable ignored) { }
    }

    /** Used by "Reset game config": also removes the copies in Documents. */
    static synchronized int clear(Context c) {
        int n = 0;
        for (String g : GAMES) {
            File[] list = dir(g).listFiles();
            if (list == null) continue;
            for (File f : list) if (wanted(f) && f.delete()) n++;
        }
        return n;
    }
}

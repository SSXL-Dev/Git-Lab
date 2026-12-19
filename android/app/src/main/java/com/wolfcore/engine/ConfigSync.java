package com.wolfcore.engine;

import android.content.Context;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

/**
 * Keeps the engine's saved settings (wolfconfig*.cfg: key binds, graphics, sound...) in a visible folder
 * next to Main, like the PC version keeps them:
 *
 *   .RTCW/config/main      wolfconfig.cfg (SP), wolfconfig_mp.cfg (MP)
 *   .RTCW/config/coopmain  wolfconfig.coop.cfg
 *
 * The engine itself works in the app's private folder (modules must be executable there); this copies the files
 * in before the game starts and back out while it runs and when it is left, so they survive reinstalls too.
 */
final class ConfigSync {
    private ConfigSync() { }

    private static final String[] DIRS = {"main", "coopmain"};

    static File root(Context c) {
        File data = GameFiles.data(c);
        File dir = new File(data, "config");
        try {
            // older versions used "Config": rename it once (a case-only rename)
            String[] names = data.list();
            if (names != null) for (String n : names)
                if (n.equals("Config") && !n.equals("config")) new File(data, "Config").renameTo(dir);
        } catch (Throwable ignored) { }
        return dir;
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

    private static void sync(File fromDir, File toDir) throws Exception {
        File[] list = fromDir.listFiles();
        if (list == null) return;
        toDir.mkdirs();
        for (File f : list) {
            if (!wanted(f)) continue;
            File t = new File(toDir, f.getName());
            if (!t.isFile() || f.lastModified() > t.lastModified() + 1000 || f.length() != t.length()
                    && f.lastModified() >= t.lastModified()) {
                copy(f, t);
            }
        }
    }

    /**
     * Checked at every start. Config is the master copy: if the folder or a file was deleted, the engine's own copy
     * is dropped too, so the game starts from the defaults (and writes fresh files) instead of bringing the old
     * ones back or refusing to start.
     */
    static synchronized void ensure(Context c) {
        try {
            if (!GameFiles.hasStorageAccess(c)) return;
            File root = root(c);
            root.mkdirs();
            android.content.SharedPreferences sp = c.getSharedPreferences("wolfcore", Context.MODE_PRIVATE);
            for (String d : DIRS) {
                File cd = new File(root, d);
                boolean reset = !cd.isDirectory();
                cd.mkdirs();
                File[] have = new File(GameFiles.home(c), d).listFiles();
                if (have != null) for (File f : have) {
                    if (wanted(f) && !new File(cd, f.getName()).isFile()) { f.delete(); reset = true; }
                }
                if (reset) {
                    android.content.SharedPreferences.Editor ed = sp.edit();
                    if (d.equals("coopmain")) ed.remove("coopmain_applied");
                    else { ed.remove("sp_applied"); ed.remove("mp_applied"); }
                    ed.apply();
                }
            }
        } catch (Throwable ignored) { }
    }

    /** Before the game starts: saved settings from Config go into the engine folder. */
    static synchronized void pull(Context c) {
        try {
            if (!GameFiles.hasStorageAccess(c)) return;
            for (String d : DIRS) sync(new File(root(c), d), new File(GameFiles.home(c), d));
        } catch (Throwable ignored) { }
    }

    /** While playing and when leaving: what the engine saved is copied to Config. */
    static synchronized void push(Context c) {
        try {
            if (!GameFiles.hasStorageAccess(c)) return;
            for (String d : DIRS) sync(new File(GameFiles.home(c), d), new File(root(c), d));
        } catch (Throwable ignored) { }
    }

    /** Used by "Reset game config": also removes the copies in Config. */
    static synchronized int clear(Context c) {
        int n = 0;
        for (String d : DIRS) {
            File[] list = new File(root(c), d).listFiles();
            if (list == null) continue;
            for (File f : list) if (wanted(f) && f.delete()) n++;
        }
        return n;
    }
}

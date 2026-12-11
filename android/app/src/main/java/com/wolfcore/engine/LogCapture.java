package com.wolfcore.engine;

import android.content.Context;
import android.os.Build;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

/**
 * Saves the app's own system log (Java errors, native crashes and everything the engine prints)
 * to engine.log. The log buffer survives a crash, so opening the app again after a crash saves
 * what happened. There is a single engine.log: every start appends what is new (never the same line twice).
 */
final class LogCapture {
    private LogCapture() {}

    interface CrashListener { void onCrash(String excerpt); }

    static void dump(final Context c) { dump(c, null); }

    private static final long MAX = 3L << 20, KEEP = 3L << 19;

    /** Also reports the newest crash found in the log (once per crash). */
    static void dump(final Context c, final CrashListener l) {
        final Context app = c.getApplicationContext();
        new Thread(() -> {
            try {
                File out = GameFiles.engineLog(app);
                // one log only: the old split files of earlier versions are removed
                new File(out.getParentFile(), "engine.old.log").delete();
                File inMain = new File(new File(GameFiles.data(app), "main"), "engine.log");
                if (!inMain.equals(out)) { inMain.delete(); new File(inMain.getParentFile(), "engine.old.log").delete(); }

                android.content.SharedPreferences sp = app.getSharedPreferences("wolfcore", Context.MODE_PRIVATE);
                String last = sp.getString("log_last", "");
                if (out.isFile() && out.length() > MAX) trim(out);

                Process p = Runtime.getRuntime().exec(
                        new String[]{"logcat", "-d", "-v", "time", "-t", "20000"});
                String newest = last;
                try (java.io.BufferedReader in = new java.io.BufferedReader(new java.io.InputStreamReader(p.getInputStream(), "UTF-8"));
                     OutputStream os = new FileOutputStream(out, true)) {
                    if (out.length() == 0) {
                        os.write(("WolfCore Engine " + BuildConfig.VERSION_NAME
                            + "\nDevice: " + Build.MANUFACTURER + " " + Build.MODEL
                            + ", Android " + Build.VERSION.RELEASE + " (API " + Build.VERSION.SDK_INT + ")"
                            + "\nABI: " + Build.SUPPORTED_ABIS[0] + "\n\n").getBytes("UTF-8"));
                    }
                    String ln;
                    boolean any = false;
                    while ((ln = in.readLine()) != null) {
                        // lines start with "MM-DD HH:MM:SS.mmm"; only the ones newer than what is already saved
                        String ts = ln.length() >= 18 ? ln.substring(0, 18) : "";
                        if (ts.isEmpty() || ln.startsWith("---")) continue;
                        if (!last.isEmpty() && ts.compareTo(last) <= 0) continue;
                        if (!any) { os.write(("\n===== " + new java.util.Date() + " =====\n").getBytes("UTF-8")); any = true; }
                        os.write((ln + "\n").getBytes("UTF-8"));
                        if (ts.compareTo(newest) > 0) newest = ts;
                    }
                }
                sp.edit().putString("log_last", newest).apply();
                if (l != null) findCrash(app, out, l);
            } catch (Throwable ignored) {
                // logging must never crash the app
            }
        }, "engine-log").start();
    }

    /** Keeps the newest part of an oversized log. */
    private static void trim(File f) throws Exception {
        byte[] tail = new byte[(int) KEEP];
        try (java.io.RandomAccessFile r = new java.io.RandomAccessFile(f, "r")) {
            r.seek(r.length() - KEEP);
            r.readFully(tail);
        }
        try (OutputStream os = new FileOutputStream(f)) {
            os.write("(older lines removed)\n".getBytes("UTF-8"));
            os.write(tail);
        }
    }

    private static void findCrash(Context app, File log, CrashListener l) throws Exception {
        java.util.List<String> lines = new java.util.ArrayList<>();
        try (java.io.BufferedReader br = new java.io.BufferedReader(new java.io.InputStreamReader(
                new java.io.FileInputStream(log), "UTF-8"))) {
            String ln; while ((ln = br.readLine()) != null) lines.add(ln);
        }
        int at = -1;
        for (int i = lines.size() - 1; i >= 0; i--) {
            String t = lines.get(i);
            if (t.contains("FATAL EXCEPTION") || t.contains("Fatal signal")) { at = i; break; }
        }
        if (at < 0) return;
        String key = lines.get(at);
        android.content.SharedPreferences sp = app.getSharedPreferences("wolfcore", Context.MODE_PRIVATE);
        if (key.equals(sp.getString("last_crash", ""))) return;
        sp.edit().putString("last_crash", key).apply();
        StringBuilder sb = new StringBuilder();
        for (int i = Math.max(0, at - 25); i < Math.min(lines.size(), at + 45); i++)
            sb.append(lines.get(i)).append('\n');
        l.onCrash(sb.toString());
    }
}

package com.wolfcore.engine;

import android.app.Activity;
import android.app.Dialog;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.text.InputType;
import android.view.Gravity;
import android.view.View;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.util.List;

/**
 * The servers window: Host or Join, on the local network or online. The in-game menu of Linux and Windows
 * (scripts/desktop/wc_menu.c) has the same layout and colours.
 */
final class ServersDialog {
    interface Console { void run(String command); }

    private static int tab, net;            // host/join and local/online, remembered while the game runs
    private static boolean publicGame;

    private final Activity a;
    private final String game;
    private final Console console;
    private final boolean playing;
    private final Ui.Theme t;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final LinearLayout body;
    private final TextView[] tabs = new TextView[2], nets = new TextView[2];
    private Dialog dialog;
    private TextView primary;
    private Runnable action;
    private int shown;                      // changes with every redraw: late answers of an old tab are dropped

    static void show(Activity a, String game, boolean playing, Console console) {
        new ServersDialog(a, game, playing, console).open();
    }

    private ServersDialog(Activity a, String game, boolean playing, Console console) {
        this.a = a; this.game = game; this.playing = playing; this.console = console;
        t = Ui.theme(a);
        body = column();
    }

    private void open() {
        LinearLayout col = column(), head = row();
        LinearLayout bar = segment(tabs, "Host", "Join", n -> select(n, net));
        LinearLayout sub = segment(nets, "Local", "Online", n -> select(tab, n));
        head.addView(bar, new LinearLayout.LayoutParams(0, Ui.dp(a, 36), 1));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, Ui.dp(a, 36), 1);
        lp.leftMargin = Ui.dp(a, 8);
        head.addView(sub, lp);
        col.addView(head);

        ScrollView sv = new ScrollView(a);
        sv.setVerticalScrollBarEnabled(false);
        sv.addView(body);
        // as high as the screen allows, so that the buttons below the list are always visible
        android.util.DisplayMetrics m = a.getResources().getDisplayMetrics();
        int height = Math.max(Ui.dp(a, 120), Math.min(Ui.dp(a, 220), m.heightPixels - Ui.dp(a, 170)));
        LinearLayout.LayoutParams mid = new LinearLayout.LayoutParams(-1, height);
        mid.topMargin = Ui.dp(a, 10);
        col.addView(sv, mid);

        LinearLayout foot = row();
        primary = button("", true, () -> { if (action != null) action.run(); });
        foot.addView(primary, new LinearLayout.LayoutParams(0, Ui.dp(a, 38), 1));
        TextView close = button("Close", false, () -> dialog.dismiss());
        LinearLayout.LayoutParams cp = new LinearLayout.LayoutParams(Ui.dp(a, 96), Ui.dp(a, 38));
        cp.leftMargin = Ui.dp(a, 8);
        foot.addView(close, cp);
        col.addView(foot, spaced(38));

        dialog = new Dlg(a).setWidth(560).setView(col).show();
        select(tab, net);
    }

    private interface Pick { void pick(int n); }

    /** Two choices in one rounded bar. */
    private LinearLayout segment(TextView[] out, String first, String second, Pick pick) {
        LinearLayout l = row();
        int p = Ui.dp(a, 3);
        l.setPadding(p, p, p, p);
        l.setBackground(Ui.round(a, t.field, Ui.R_BTN));
        for (int i = 0; i < 2; i++) {
            final int n = i;
            out[i] = button(i == 0 ? first : second, false, () -> pick.pick(n));
            l.addView(out[i], new LinearLayout.LayoutParams(0, -1, 1));
        }
        return l;
    }

    private void select(int n, int where) {
        tab = n; net = where;
        shown++;
        for (int i = 0; i < 2; i++) {
            tabs[i].setTextColor(i == tab ? t.text : t.sub);
            tabs[i].setBackground(Ui.round(a, i == tab ? t.strong : 0, Ui.R_BTN));
            nets[i].setTextColor(i == net ? t.text : t.sub);
            nets[i].setBackground(Ui.round(a, i == net ? t.strong : 0, Ui.R_BTN));
        }
        body.removeAllViews();
        ((ScrollView) body.getParent()).scrollTo(0, 0);
        if (tab == 0) { if (net == 0) hostLocal(); else hostOnline(); }
        else { if (net == 0) joinLocal(); else joinOnline(); }
    }

    /** The button under the list: what this page does. */
    private void action(String label, Runnable run) {
        primary.setText(label);
        primary.setTextColor(t.on);
        action = run;
    }

    // ------------------------------------------------------------ saved and nearby
    private void joinLocal() {
        final EditText ip = field("Address, for example 192.168.1.20:27960", "");
        body.addView(withButton(ip, "Join", () -> join(ip.getText().toString())));
        action("Search again", () -> select(1, 0));

        List<String[]> saved = Prefs.savedServers(a, game);
        if (!saved.isEmpty()) body.addView(heading("Saved"));
        for (int i = 0; i < saved.size(); i++) {
            final int n = i;
            String[] s = saved.get(i);
            LinearLayout line = row();
            line.addView(item(s[0].isEmpty() ? s[1] : s[0], s[0].isEmpty() ? "" : s[1], () -> join(s[1])),
                new LinearLayout.LayoutParams(0, -2, 1));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(Ui.dp(a, 52), Ui.dp(a, 32));
            lp.leftMargin = Ui.dp(a, 6);
            line.addView(button("Edit", false, () -> edit(n)), lp);
            body.addView(line);
        }

        final TextView head = heading("On this Wi-Fi  \u00B7  searching...");
        body.addView(head);
        final LinearLayout found = column();
        body.addView(found);
        final int me = shown;
        final int[] n = {0};
        ServerFinder.scan(new ServerFinder.Listener() {
            @Override public void onFound(ServerFinder.Found f) {
                if (me != shown) return;
                n[0]++;
                found.addView(item(f.host.isEmpty() ? f.address : f.host,
                    f.map + "  " + f.clients + "/" + f.max + "  " + f.address, () -> join(f.address)));
            }
            @Override public void onDone() {
                if (me == shown) head.setText("On this Wi-Fi  \u00B7  " + (n[0] == 0 ? "nobody found" : n[0] + " found"));
            }
        });
        List<String> mine = ServerFinder.localAddresses();
        if (!mine.isEmpty()) body.addView(note("Your address: " + android.text.TextUtils.join(", ", mine)));
    }

    private void edit(final int index) {
        final List<String[]> l = Prefs.savedServers(a, game);
        if (index >= l.size()) return;
        LinearLayout box = column();
        final EditText name = field("Name", l.get(index)[0]);
        final EditText addr = field("Address", l.get(index)[1]);
        box.addView(name, new LinearLayout.LayoutParams(-1, Ui.dp(a, 40)));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, Ui.dp(a, 40));
        lp.topMargin = Ui.dp(a, 8);
        box.addView(addr, lp);
        new Dlg(a).setWidth(340).setTitle("Saved server").setView(box)
            .setNeutralButton("Delete", (d, w) -> { l.remove(index); Prefs.setSavedServers(a, game, l); select(1, 0); })
            .setNegativeButton("Cancel", null)
            .setPositiveButton("Save", (d, w) -> {
                String x = clean(addr.getText().toString());
                if (!x.isEmpty()) l.set(index, new String[]{name.getText().toString().replaceAll("[\\t\\n]", " ").trim(), x});
                Prefs.setSavedServers(a, game, l);
                select(1, 0);
            }).show();
    }

    // ------------------------------------------------------------ online
    private void joinOnline() {
        final EditText code = field("XXXXX-XXXXX-XXXXX", "");
        code.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        body.addView(withButton(code, "Join", () -> joinCode(code.getText().toString())));
        action("Refresh", () -> select(1, 1));

        body.addView(heading("Public games"));
        final TextView status = note("");
        body.addView(status);
        final LinearLayout found = column();
        body.addView(found);
        final String server = Prefs.relay(a);
        if (server.isEmpty()) status.setText("Joining by code needs no server. A public list needs a relay.");
        else {
            status.setText("Searching...");
            final int me = shown;
            new Thread(() -> {
                try {
                    final List<Online.Room> rooms = Online.list(server);
                    ui.post(() -> {
                        if (me != shown) return;
                        status.setText(rooms.isEmpty() ? "No public games now." : "");
                        for (Online.Room r : rooms)
                            found.addView(item(r.name, r.players + " playing", () -> join(r.address)));
                    });
                } catch (Exception e) {
                    ui.post(() -> { if (me == shown) status.setText(e.getMessage()); });
                }
            }, "wc-list").start();
        }
        body.addView(heading("Relay server (optional)"));
        body.addView(note("A computer with a public address that runs wolfcore-relay (folder server/). A 192.168 address works only at home."));
        final EditText relay = field("Address of the relay", server);
        body.addView(withButton(relay, "Save", () -> { Prefs.setRelay(a, relay.getText().toString()); select(1, 1); }));
    }

    private void joinCode(final String code) {
        final String server = Prefs.relay(a);
        final int me = shown;
        new Thread(() -> {
            try {
                final String address = Online.join(server, code);
                ui.post(() -> {
                    if (me != shown) return;
                    if (address == null) toast("No game has this code"); else join(address);
                });
            } catch (Exception e) {
                ui.post(() -> toast(String.valueOf(e.getMessage())));
            }
        }, "wc-join").start();
    }

    // ------------------------------------------------------------ host
    private String map;                     // chosen in the grid

    private void hostLocal() {
        final Runnable start = () -> {
            if (map == null) return;
            startMap();
            dialog.dismiss();
        };
        action("Start game", start);
        mapGrid("Start");
    }

    private void hostOnline() {
        if (Online.isHosting()) { sharing(); return; }
        final EditText name = field("Game name", "");
        LinearLayout line = row();
        line.addView(name, new LinearLayout.LayoutParams(0, Ui.dp(a, 36), 3));
        final TextView[] c = new TextView[2];
        LinearLayout choice = segment(c, "Private", "Public", i -> { publicGame = i == 1; visibility(c); });
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, Ui.dp(a, 36), 2);
        lp.leftMargin = Ui.dp(a, 8);
        line.addView(choice, lp);
        body.addView(line);
        visibility(c);
        action("Create code", () -> {
            if (Prefs.relay(a).isEmpty() && publicGame) toast("No relay: the game is private, share the code");
            if (!playing) {
                if (map == null) return;
                startMap();
            }
            String n = name.getText().toString().replaceAll("[\\t\\n\\\\]", " ").trim();
            Online.host(Prefs.relay(a), n.isEmpty() ? "WolfCore game" : n, publicGame);
            select(0, 1);
        });
        if (playing) body.addView(note("Your running match is shared."));
        else mapGrid("Create code");
    }

    private void visibility(TextView[] c) {
        for (int k = 0; k < 2; k++) {
            boolean on = (k == 1) == publicGame;
            c[k].setTextColor(on ? t.text : t.sub);
            c[k].setBackground(Ui.round(a, on ? t.strong : 0, Ui.R_BTN));
        }
    }

    /** The campaign in playing order; maps that are not in it (and all multiplayer maps) follow by name. */
    private static final String[][] MISSIONS = {
        {"escape1", "escape2", "tram"},
        {"village1", "crypt1", "crypt2", "church", "boss1"},
        {"forest", "rocket", "baseout", "assault"},
        {"sfm", "factory", "trainyard", "swf"},
        {"norway", "xlabs", "boss2"},
        {"dam", "village2", "chateau", "dark"},
        {"dig", "castle", "end"},
    };

    private static String title(String m) {
        String s = m.startsWith("mp_") ? m.substring(3) : m;
        s = s.replaceAll("(?<=[a-z])(?=[0-9]+$)", " ").replace('_', ' ');
        return s.isEmpty() ? m : Character.toUpperCase(s.charAt(0)) + s.substring(1);
    }

    /** The maps of the game files (every maps/*.bsp of the pk3 files) as a grid, without the cutscenes. */
    private void mapGrid(final String verb) {
        final LinearLayout list = column();
        body.addView(list);
        final int me = shown;
        final boolean coop = !"mp".equals(game);
        new Thread(() -> {
            final java.util.TreeSet<String> maps = new java.util.TreeSet<>();
            for (String dir : coop ? new String[]{"main", "coopmain"} : new String[]{"main"}) {
                java.io.File[] files = new java.io.File(GameFiles.data(a), dir).listFiles();
                if (files == null) continue;
                for (java.io.File f : files) {
                    if (!f.getName().toLowerCase().endsWith(".pk3")) continue;
                    try (java.util.zip.ZipFile zip = new java.util.zip.ZipFile(f)) {
                        java.util.Enumeration<? extends java.util.zip.ZipEntry> all = zip.entries();
                        while (all.hasMoreElements()) {
                            String n = all.nextElement().getName().toLowerCase();
                            if (!n.startsWith("maps/") || !n.endsWith(".bsp")) continue;
                            n = clean(n.substring(5, n.length() - 4));
                            if (n.startsWith("mp_") != coop && !n.startsWith("cutscene")) maps.add(n);
                        }
                    } catch (Exception ignored) { }
                }
            }
            ui.post(() -> {
                if (me != shown) return;
                if (maps.isEmpty()) { list.addView(note("No maps found. Copy the game files first.")); return; }
                final java.util.LinkedHashMap<String, java.util.List<String>> groups = new java.util.LinkedHashMap<>();
                final java.util.TreeSet<String> rest = new java.util.TreeSet<>(maps);
                for (int i = 0; coop && i < MISSIONS.length; i++) {
                    java.util.List<String> g = new java.util.ArrayList<>();
                    for (String m : MISSIONS[i]) if (rest.remove(m)) g.add(m);
                    if (!g.isEmpty()) groups.put("Mission " + (i + 1), g);
                }
                if (!rest.isEmpty()) groups.put(groups.isEmpty() ? "Map" : "Other maps", new java.util.ArrayList<>(rest));
                if (map == null || !maps.contains(map)) map = groups.values().iterator().next().get(0);
                primary.setText(verb + "  \u00B7  " + title(map));

                final java.util.HashMap<TextView, String> cells = new java.util.HashMap<>();
                final int columns = a.getResources().getDisplayMetrics().widthPixels >= Ui.dp(a, 560) ? 5 : 3;
                for (java.util.Map.Entry<String, java.util.List<String>> g : groups.entrySet()) {
                    list.addView(heading(g.getKey()));
                    LinearLayout line = null;
                    for (int i = 0; i < g.getValue().size(); i++) {
                        final String m = g.getValue().get(i);
                        if (i % columns == 0) {
                            line = row();
                            line.setWeightSum(columns);
                            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, Ui.dp(a, 34));
                            if (i > 0) lp.topMargin = Ui.dp(a, 6);
                            list.addView(line, lp);
                        }
                        final TextView v = button(title(m), m.equals(map), () -> { });
                        v.setSingleLine(true);
                        v.setOnClickListener(x -> {
                            map = m;
                            primary.setText(verb + "  \u00B7  " + title(map));
                            for (java.util.Map.Entry<TextView, String> o : cells.entrySet()) {
                                boolean on = o.getValue().equals(map);
                                o.getKey().setTextColor(on ? t.on : t.text);
                                o.getKey().setBackground(Ui.round(a, on ? t.strong : t.field, Ui.R_BTN));
                            }
                        });
                        cells.put(v, m);
                        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, -1, 1);
                        if (i % columns > 0) lp.leftMargin = Ui.dp(a, 6);
                        line.addView(v, lp);
                    }
                }
            });
        }, "wc-maps").start();
    }

    private void startMap() {
        console.run("mp".equals(game)
                ? "disconnect\nset sv_maxclients 16\nset g_gametype 5\nmap " + map
                : "disconnect\ncoopmap " + map);
    }

    private void sharing() {
        final TextView code = Ui.text(a, "Creating...", 20, t.text, true);
        code.setGravity(Gravity.CENTER);
        body.addView(code, new LinearLayout.LayoutParams(-1, -2));
        code.setMinHeight(Ui.dp(a, 44));
        action("Copy code", () -> {
            if (Online.code.isEmpty()) return;
            ((ClipboardManager) a.getSystemService(Context.CLIPBOARD_SERVICE))
                .setPrimaryClip(ClipData.newPlainText("WolfCore code", Online.code));
            toast("Copied");
        });
        body.addView(button("Stop sharing", false, () -> { Online.stop(); select(0, 1); }), spaced(34));
        final TextView hint = note("Friends join this game while your match is running.");
        body.addView(hint);
        final int me = shown;
        ui.post(new Runnable() {
            @Override public void run() {
                if (me != shown || !dialog.isShowing()) return;
                if (!Online.error.isEmpty()) { code.setTextSize(13); code.setText(Online.error); }
                else if (!Online.code.isEmpty()) { code.setText(Online.code); if (!Online.note.isEmpty()) hint.setText(Online.note); }
                ui.postDelayed(this, 500);
            }
        });
    }

    // ------------------------------------------------------------ joining and small views
    /** Only characters of an address: nothing else may reach the console. */
    private static String clean(String raw) {
        return raw.trim().replaceAll("[^A-Za-z0-9.:_\\-\\[\\]]", "");
    }

    private void join(String raw) {
        String addr = clean(raw);
        if (addr.isEmpty()) { toast("Write an address first"); return; }
        Prefs.addSavedServer(a, game, addr);
        dialog.dismiss();
        toast("Connecting to " + addr);
        console.run("connect " + addr);
    }

    private void toast(String s) { Toast.makeText(a, s, Toast.LENGTH_SHORT).show(); }

    private LinearLayout column() {
        LinearLayout l = new LinearLayout(a);
        l.setOrientation(LinearLayout.VERTICAL);
        return l;
    }

    private LinearLayout row() {
        LinearLayout l = new LinearLayout(a);
        l.setGravity(Gravity.CENTER_VERTICAL);
        return l;
    }

    private LinearLayout.LayoutParams spaced(int height) {
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, Ui.dp(a, height));
        lp.topMargin = Ui.dp(a, 8);
        return lp;
    }

    private EditText field(String hint, String value) {
        EditText e = new EditText(a);
        e.setHint(hint);
        e.setText(value);
        e.setSingleLine(true);
        e.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        e.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        e.setTextSize(14);
        e.setTextColor(t.text);
        e.setHintTextColor(t.sub);
        e.setPadding(Ui.dp(a, 12), 0, Ui.dp(a, 12), 0);
        e.setBackground(Ui.round(a, t.field, Ui.R_FIELD));
        return e;
    }

    private View withButton(EditText e, String label, Runnable click) {
        LinearLayout r = row();
        r.addView(e, new LinearLayout.LayoutParams(0, Ui.dp(a, 40), 1));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(Ui.dp(a, 64), Ui.dp(a, 36));
        lp.leftMargin = Ui.dp(a, 8);
        r.addView(button(label, true, click), lp);
        r.setLayoutParams(spaced(40));
        return r;
    }

    private TextView button(String s, boolean primary, Runnable click) {
        TextView v = Ui.text(a, s, 13, primary ? t.on : t.text, true);
        v.setGravity(Gravity.CENTER);
        v.setBackground(Ui.round(a, primary ? t.strong : t.field, Ui.R_BTN));
        v.setClickable(true);
        v.setOnClickListener(x -> click.run());
        return v;
    }

    private TextView heading(String s) {
        TextView v = Ui.text(a, s, 12, t.sub, true);
        v.setPadding(Ui.dp(a, 4), Ui.dp(a, 10), 0, Ui.dp(a, 4));
        return v;
    }

    private TextView note(String s) {
        TextView v = Ui.text(a, s, 11, t.sub, false);
        v.setPadding(Ui.dp(a, 4), Ui.dp(a, 6), 0, 0);
        return v;
    }

    private View item(String title, String sub, Runnable click) {
        LinearLayout r = column();
        r.setPadding(Ui.dp(a, 12), Ui.dp(a, 6), Ui.dp(a, 12), Ui.dp(a, 6));
        r.setBackground(Ui.round(a, t.field, Ui.R_FIELD));
        r.setClickable(true);
        r.addView(Ui.text(a, title, 13, t.text, true));
        if (!sub.isEmpty()) r.addView(Ui.text(a, sub, 11, t.sub, false));
        r.setOnClickListener(v -> click.run());
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.topMargin = Ui.dp(a, 4);
        r.setLayoutParams(lp);
        return r;
    }
}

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

/** The servers window: saved and nearby servers, online games by code or from the list, and sharing your own game. */
final class ServersDialog {
    interface Connect { void to(String address); }

    private static int tab;                 // remembered while the game runs
    private static boolean publicGame;

    private final Activity a;
    private final String game;
    private final Connect connect;
    private final Ui.Theme t;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final LinearLayout body;
    private final TextView[] tabs = new TextView[3];
    private Dialog dialog;
    private int shown;                      // changes with every redraw: late answers of an old tab are dropped

    static void show(Activity a, String game, Connect connect) {
        new ServersDialog(a, game, connect).open();
    }

    private ServersDialog(Activity a, String game, Connect connect) {
        this.a = a; this.game = game; this.connect = connect;
        t = Ui.theme(a);
        body = column();
    }

    private void open() {
        LinearLayout col = column();
        LinearLayout bar = row();
        String[] names = {"Servers", "Online", "Host"};
        for (int i = 0; i < 3; i++) {
            final int n = i;
            tabs[i] = button(names[i], false, () -> select(n));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, Ui.dp(a, 32), 1);
            if (i > 0) lp.leftMargin = Ui.dp(a, 6);
            bar.addView(tabs[i], lp);
        }
        col.addView(bar);
        ScrollView sv = new ScrollView(a);
        sv.setVerticalScrollBarEnabled(false);
        sv.addView(body);
        col.addView(sv, new LinearLayout.LayoutParams(-1, Ui.dp(a, 200)));
        dialog = new Dlg(a).setWidth(360).setView(col).setNegativeButton("Close", null).show();
        select(tab);
    }

    private void select(int n) {
        tab = n;
        shown++;
        for (int i = 0; i < 3; i++) {
            tabs[i].setTextColor(i == n ? t.on : t.text);
            tabs[i].setBackground(Ui.round(a, i == n ? t.acc : t.field, Ui.R_BTN));
        }
        body.removeAllViews();
        if (n == 0) servers(); else if (n == 1) online(); else hostTab();
    }

    // ------------------------------------------------------------ saved and nearby
    private void servers() {
        final EditText ip = field("Address, for example 192.168.1.20:27960", "");
        body.addView(withButton(ip, "Join", () -> join(ip.getText().toString())));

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
            .setNeutralButton("Delete", (d, w) -> { l.remove(index); Prefs.setSavedServers(a, game, l); select(0); })
            .setNegativeButton("Cancel", null)
            .setPositiveButton("Save", (d, w) -> {
                String x = clean(addr.getText().toString());
                if (!x.isEmpty()) l.set(index, new String[]{name.getText().toString().replaceAll("[\\t\\n]", " ").trim(), x});
                Prefs.setSavedServers(a, game, l);
                select(0);
            }).show();
    }

    // ------------------------------------------------------------ online
    private void online() {
        final EditText code = field("XXXXX-XXXXX-XXXXX", "");
        code.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        body.addView(withButton(code, "Join", () -> joinCode(code.getText().toString())));

        body.addView(heading("Public games"));
        final TextView status = note("");
        body.addView(status);
        final LinearLayout found = column();
        body.addView(found);
        final String server = Prefs.relay(a);
        if (server.isEmpty()) status.setText("Write the address of your relay server below first.");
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
                    ui.post(() -> { if (me == shown) status.setText("Cannot reach the relay server."); });
                }
            }, "wc-list").start();
        }
        body.addView(heading("Relay server"));
        final EditText relay = field("Address of the relay", server);
        body.addView(withButton(relay, "Save", () -> { Prefs.setRelay(a, relay.getText().toString()); select(1); }));
    }

    private void joinCode(final String code) {
        final String server = Prefs.relay(a);
        if (server.isEmpty()) { toast("Write the relay server address first"); return; }
        final int me = shown;
        new Thread(() -> {
            try {
                final String address = Online.join(server, code);
                ui.post(() -> {
                    if (me != shown) return;
                    if (address == null) toast("No game has this code"); else join(address);
                });
            } catch (Exception e) {
                ui.post(() -> toast("Cannot reach the relay server"));
            }
        }, "wc-join").start();
    }

    // ------------------------------------------------------------ host
    private void hostTab() {
        if (Online.isHosting()) { sharing(); return; }
        final EditText name = field("Game name", "WolfCore game");
        body.addView(name, spaced(40));
        LinearLayout choice = row();
        final TextView[] c = new TextView[2];
        for (int i = 0; i < 2; i++) {
            final boolean pub = i == 1;
            c[i] = button(pub ? "Public" : "Private", pub == publicGame, () -> {
                publicGame = pub;
                for (int k = 0; k < 2; k++) {
                    boolean on = (k == 1) == publicGame;
                    c[k].setTextColor(on ? t.on : t.text);
                    c[k].setBackground(Ui.round(a, on ? t.acc : t.field, Ui.R_BTN));
                }
            });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, Ui.dp(a, 34), 1);
            if (i > 0) lp.leftMargin = Ui.dp(a, 6);
            choice.addView(c[i], lp);
        }
        body.addView(choice, spaced(34));
        body.addView(button("Create code", true, () -> {
            if (Prefs.relay(a).isEmpty()) { toast("Write the relay server address in the Online tab"); return; }
            String n = name.getText().toString().replaceAll("[\\t\\n\\\\]", " ").trim();
            Online.host(Prefs.relay(a), n.isEmpty() ? "WolfCore game" : n, publicGame);
            select(2);
        }), spaced(38));
        body.addView(note("Start your match first. Private: only with the code. Public: also in the list."));
    }

    private void sharing() {
        final TextView code = Ui.text(a, "Creating...", 20, t.text, true);
        code.setGravity(Gravity.CENTER);
        body.addView(code, spaced(44));
        body.addView(button("Copy code", true, () -> {
            if (Online.code.isEmpty()) return;
            ((ClipboardManager) a.getSystemService(Context.CLIPBOARD_SERVICE))
                .setPrimaryClip(ClipData.newPlainText("WolfCore code", Online.code));
            toast("Copied");
        }), spaced(38));
        body.addView(button("Stop sharing", false, () -> { Online.stop(); select(2); }), spaced(34));
        body.addView(note("Friends join this game while your match is running."));
        final int me = shown;
        ui.post(new Runnable() {
            @Override public void run() {
                if (me != shown || !dialog.isShowing()) return;
                if (!Online.error.isEmpty()) code.setText("No answer from the relay");
                else if (!Online.code.isEmpty()) code.setText(Online.code);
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
        connect.to(addr);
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
        v.setBackground(Ui.round(a, primary ? t.acc : t.field, Ui.R_BTN));
        v.setClickable(true);
        v.setOnClickListener(x -> click.run());
        return v;
    }

    private TextView heading(String s) {
        TextView v = Ui.text(a, s, 12, t.acc, true);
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

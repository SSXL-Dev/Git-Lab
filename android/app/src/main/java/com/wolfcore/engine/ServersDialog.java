package com.wolfcore.engine;

import android.app.Activity;
import android.app.Dialog;
import android.text.InputType;
import android.view.Gravity;
import android.view.View;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.util.List;

/** Join a server without typing commands: write an address, pick one found on the Wi-Fi, or pick a recent one. */
final class ServersDialog {
    interface Connect { void to(String address); }

    private ServersDialog() { }

    static void show(final Activity a, final String game, final Connect connect) {
        final Ui.Theme t = Ui.theme(a);
        final Dialog[] dlg = new Dialog[1];
        final LinearLayout col = new LinearLayout(a);
        col.setOrientation(LinearLayout.VERTICAL);
        int pad = Ui.dp(a, 20);
        col.setPadding(pad, Ui.dp(a, 4), pad, 0);

        // 1. by address
        col.addView(label(a, t, "Join by address", false));
        final EditText ip = new EditText(a);
        ip.setHint("192.168.1.20:27960");
        ip.setSingleLine(true);
        ip.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        ip.setTextColor(t.text);
        ip.setHintTextColor(t.sub);
        ip.setTextSize(16);
        ip.setPadding(Ui.dp(a, 14), 0, Ui.dp(a, 14), 0);
        ip.setBackground(Ui.round(a, t.field, Ui.R_FIELD));
        List<String> recent = Prefs.recentServers(a, game);
        if (!recent.isEmpty()) ip.setText(recent.get(0));
        LinearLayout row = new LinearLayout(a);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.addView(ip, new LinearLayout.LayoutParams(0, Ui.dp(a, 48), 1));
        TextView go = Ui.text(a, "Join", 15, t.on, true);
        go.setGravity(Gravity.CENTER);
        go.setBackground(Ui.round(a, t.acc, Ui.R_BTN));
        go.setOnClickListener(v -> join(a, game, ip.getText().toString(), connect, dlg));
        LinearLayout.LayoutParams gp = new LinearLayout.LayoutParams(Ui.dp(a, 84), Ui.dp(a, 48));
        gp.leftMargin = Ui.dp(a, 10);
        row.addView(go, gp);
        col.addView(row);
        ip.setOnEditorActionListener((v, id, ev) -> { join(a, game, ip.getText().toString(), connect, dlg); return true; });

        // 2. your own address, for friends who want to join you
        List<String> mine = ServerFinder.localAddresses();
        if (!mine.isEmpty()) {
            TextView my = Ui.text(a, "Your address: " + android.text.TextUtils.join(", ", mine)
                + "  (port 27960 unless you changed it)", 12, t.sub, false);
            my.setPadding(Ui.dp(a, 4), Ui.dp(a, 8), 0, 0);
            col.addView(my);
        }

        // 3. found on this network
        LinearLayout head = new LinearLayout(a);
        head.setGravity(Gravity.CENTER_VERTICAL);
        final TextView status = label(a, t, "On this Wi-Fi", true);
        head.addView(status, new LinearLayout.LayoutParams(0, -2, 1));
        final FrameLayout refresh = Ui.iconButton(a, t, R.drawable.ic_refresh, 36);
        head.addView(refresh, new LinearLayout.LayoutParams(Ui.dp(a, 36), Ui.dp(a, 36)));
        col.addView(head);
        final LinearLayout found = new LinearLayout(a);
        found.setOrientation(LinearLayout.VERTICAL);
        col.addView(found);
        final Runnable scan = new Runnable() {
            @Override public void run() {
                found.removeAllViews();
                status.setText("On this Wi-Fi  \u00B7  searching...");
                refresh.setEnabled(false);
                final int[] n = {0};
                ServerFinder.scan(new ServerFinder.Listener() {
                    @Override public void onFound(ServerFinder.Found f) {
                        n[0]++;
                        String title = f.host.isEmpty() ? f.address : f.host;
                        String sub = (f.map.isEmpty() ? "" : f.map + "  \u00B7  ") + f.clients + "/" + f.max + "  \u00B7  " + f.address;
                        found.addView(item(a, t, title, sub, v -> join(a, game, f.address, connect, dlg)));
                    }
                    @Override public void onDone() {
                        status.setText("On this Wi-Fi" + (n[0] == 0 ? "  \u00B7  nobody found" : "  \u00B7  " + n[0] + " found"));
                        refresh.setEnabled(true);
                    }
                });
            }
        };
        refresh.setOnClickListener(v -> scan.run());

        // 4. recent
        if (recent.size() > 0) {
            col.addView(label(a, t, "Recent", false));
            for (final String r : recent)
                col.addView(item(a, t, r, "Joined before", v -> join(a, game, r, connect, dlg)));
        }

        ScrollView sv = new ScrollView(a);
        sv.setVerticalScrollBarEnabled(false);
        sv.addView(col);
        dlg[0] = new Dlg(a).setTitle("Servers").setView(sv).setNegativeButton("Close", null).show();
        scan.run();
    }

    private static TextView label(Activity a, Ui.Theme t, String s, boolean inRow) {
        TextView v = Ui.text(a, s, 14, t.acc, true);
        v.setPadding(Ui.dp(a, 4), Ui.dp(a, inRow ? 18 : 16), 0, Ui.dp(a, 8));
        return v;
    }

    private static View item(Activity a, Ui.Theme t, String title, String sub, View.OnClickListener click) {
        LinearLayout r = new LinearLayout(a);
        r.setOrientation(LinearLayout.VERTICAL);
        r.setPadding(Ui.dp(a, 14), Ui.dp(a, 10), Ui.dp(a, 14), Ui.dp(a, 10));
        r.setBackground(Ui.round(a, t.field, Ui.R_FIELD));
        r.setClickable(true);
        r.addView(Ui.text(a, title, 15, t.text, true));
        TextView s = Ui.text(a, sub, 12, t.sub, false);
        s.setSingleLine(true);
        s.setEllipsize(android.text.TextUtils.TruncateAt.END);
        r.addView(s);
        r.setOnClickListener(click);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.bottomMargin = Ui.dp(a, 8);
        r.setLayoutParams(lp);
        return r;
    }

    private static void join(Activity a, String game, String raw, Connect connect, Dialog[] dlg) {
        // only characters of an address: nothing else may reach the console
        String addr = raw.trim().replaceAll("[^A-Za-z0-9.:_\\-\\[\\]]", "");
        if (addr.isEmpty()) {
            Toast.makeText(a, "Write an address first", Toast.LENGTH_SHORT).show();
            return;
        }
        Prefs.addRecentServer(a, game, addr);
        if (dlg[0] != null) dlg[0].dismiss();
        Toast.makeText(a, "Connecting to " + addr, Toast.LENGTH_SHORT).show();
        connect.to(addr);
    }
}

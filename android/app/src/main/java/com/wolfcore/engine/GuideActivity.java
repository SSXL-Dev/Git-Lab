package com.wolfcore.engine;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/** The guide as a page of its own, like Settings: where to get the game, how to install it, how to play. */
public class GuideActivity extends Activity {
    static final String STEAM = "https://store.steampowered.com/app/9010/Return_to_Castle_Wolfenstein/";
    static final String GOG = "https://www.gog.com/en/game/return_to_castle_wolfenstein";

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        build();
    }

    private void build() {
        final Ui.Theme t = Ui.theme(this);
        Ui.applyWindow(this, t);
        int pad = Ui.dp(this, Ui.GUTTER);
        String d = Prefs.dataDir(this);

        LinearLayout list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        list.setPadding(pad, Ui.dp(this, 28), pad, Ui.dp(this, 112));

        TextView ttl = Ui.text(this, "Guide", 24, t.text, true);
        list.addView(ttl);
        TextView gsub = Ui.text(this, "How to get the game and start playing", 13, t.sub, false);
        gsub.setPadding(Ui.dp(this, 4), Ui.dp(this, 2), 0, 0);
        list.addView(gsub);

        section(list, t, "1. Get the game");
        TextView intro = Ui.text(this, "WolfCore Engine does not contain any game data. You need your own copy of Return to Castle Wolfenstein from one of these stores:", 13, t.sub, false);
        intro.setPadding(Ui.dp(this, 4), 0, Ui.dp(this, 4), Ui.dp(this, 10));
        list.addView(intro);
        store(list, t, R.drawable.store_steam, "Steam", "store.steampowered.com", STEAM);
        store(list, t, R.drawable.store_gog, "GOG", "gog.com", GOG);

        section(list, t, "2. Install the files");
        step(list, t, 1, "Install it on a PC", "Install the game with Steam or GOG, then open its install folder. The files you need are in its main folder.");
        step(list, t, 2, "Pick the data folder here", "In Games, tap the Game data folder card and choose a folder. The default is " + d + ".");
        step(list, t, 3, "Copy the .pk3 files", "Copy them into the main folder inside it:\n" + d + "/main\npak0.pk3 and sp_pak1 to sp_pak4 (single player), mp_pak0 to mp_pak5 (multiplayer).");
        step(list, t, 4, "Check the cards", "A game card says Ready when its files are found. If a file is missing, the card names it.");
        step(list, t, 5, "Co-op", "Co-op uses the RTCW 1.41 files. Its own data is built into the app and copied to " + d + "/coopmain.");

        section(list, t, "3. Play");
        step(list, t, 1, "Start a game", "Tap Play on a card. Each game has its own settings and its own button layout.");
        step(list, t, 2, "The top bar", "Keyboard, button editor, console and menu. It fades out after a few seconds; tap where it was to bring it back.");
        step(list, t, 3, "Move the buttons", "Open the button editor, drag a button, resize it or hide it. The grid button lines buttons up (they snap to it), and buttons never leave the screen. Settings lets you choose a floating or fixed analog stick or a square move pad, and a look pad. Button size and look sensitivity are in the editor. In Settings, Move and Look can be a pad: the left half and the right half of the screen, not drawn in the game. Leave the buttons small and the middle free for your finger.");
        step(list, t, 4, "Multiplayer and co-op", "The server button on the top bar finds games on your Wi-Fi, or lets you type an address.");
        step(list, t, 5, "Playing together", "This app and the Linux version use the same engine version, so Android and Linux players can join each other. The official rtcwcoop 1.0.2 and iortcw releases are older and cannot join.");

        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(t.bg);
        root.addView(Ui.glowView(this, t), new FrameLayout.LayoutParams(-1, Ui.dp(this, 460)));
        ScrollView sv = new ScrollView(this);
        sv.setVerticalScrollBarEnabled(false);
        sv.addView(list);
        root.addView(sv, new FrameLayout.LayoutParams(-1, -1));
        NavBar.attach(this, root, t, NavBar.GUIDE);
        setContentView(root);
    }

    private void open(String url) {
        try { startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url))); } catch (Throwable ignored) { }
    }

    private void section(LinearLayout l, Ui.Theme t, String name) {
        TextView s = Ui.text(this, name.toUpperCase(java.util.Locale.ROOT), 11, t.sub, true);
        s.setLetterSpacing(0.12f);
        s.setPadding(Ui.dp(this, 4), Ui.dp(this, 22), 0, Ui.dp(this, 10));
        l.addView(s);
    }

    /** A store card: logo on the left, name and address, opens the store page. */
    private void store(LinearLayout list, Ui.Theme t, int logo, String name, String host, final String url) {
        LinearLayout card = new LinearLayout(this);
        card.setGravity(Gravity.CENTER_VERTICAL);
        card.setPadding(Ui.dp(this, 14), Ui.dp(this, 12), Ui.dp(this, 16), Ui.dp(this, 12));
        card.setBackground(Ui.glass(this, t, Ui.R_CARD));
        if (logo != 0) {
            android.widget.ImageView iv = new android.widget.ImageView(this);
            iv.setImageResource(logo);
            iv.setScaleType(android.widget.ImageView.ScaleType.FIT_CENTER);
            card.addView(iv, new LinearLayout.LayoutParams(Ui.dp(this, 56), Ui.dp(this, 56)));
        }
        LinearLayout txt = new LinearLayout(this);
        txt.setOrientation(LinearLayout.VERTICAL);
        txt.setPadding(Ui.dp(this, logo != 0 ? 16 : 4), 0, 0, 0);
        txt.addView(Ui.text(this, name, 17, t.text, true));
        TextView h = Ui.text(this, host, 13, t.sub, false);
        h.setPadding(0, Ui.dp(this, 2), 0, 0);
        txt.addView(h);
        card.addView(txt, new LinearLayout.LayoutParams(0, -2, 1));
        card.addView(Ui.icon(this, R.drawable.ic_play, t.acc, 22), new LinearLayout.LayoutParams(Ui.dp(this, 22), Ui.dp(this, 22)));
        card.setOnClickListener(v -> open(url));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.bottomMargin = Ui.dp(this, Ui.GAP);
        list.addView(card, lp);
    }

    /** One numbered step inside a card. */
    private void step(LinearLayout list, Ui.Theme t, int n, String title, String body) {
        LinearLayout card = new LinearLayout(this);
        card.setGravity(Gravity.CENTER_VERTICAL);
        card.setPadding(Ui.dp(this, 16), Ui.dp(this, 14), Ui.dp(this, 16), Ui.dp(this, 14));
        card.setBackground(Ui.glass(this, t, Ui.R_CARD));
        TextView num = Ui.text(this, String.valueOf(n), 14, t.acc, true);
        num.setGravity(Gravity.CENTER);
        num.setBackground(Ui.round(this, (t.acc & 0x00FFFFFF) | 0x2E000000, 13));
        card.addView(num, new LinearLayout.LayoutParams(Ui.dp(this, 26), Ui.dp(this, 26)));
        LinearLayout txt = new LinearLayout(this);
        txt.setOrientation(LinearLayout.VERTICAL);
        txt.setPadding(Ui.dp(this, 14), 0, 0, 0);
        txt.addView(Ui.text(this, title, 15, t.text, true));
        TextView tv = Ui.text(this, body, 13, t.sub, false);
        tv.setPadding(0, Ui.dp(this, 3), 0, 0);
        txt.addView(tv);
        card.addView(txt, new LinearLayout.LayoutParams(0, -2, 1));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.bottomMargin = Ui.dp(this, Ui.GAP);
        list.addView(card, lp);
    }
}

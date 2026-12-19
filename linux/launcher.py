#!/usr/bin/env python3
"""WolfCore Engine launcher for Linux (GTK 3, installed by default on Linux Mint).

Same design as the Android app: a Games page with one card per game, a Settings page and a Guide page.
"""
import json, os, shlex, subprocess, webbrowser

import gi
gi.require_version("Gtk", "3.0")
from gi.repository import Gdk, GdkPixbuf, GLib, Gtk

HERE = os.path.dirname(os.path.abspath(__file__))      # platform/
ROOT = os.environ.get("WOLFCORE_DIR") or os.path.dirname(HERE)
CONF_DIR = os.path.join(os.path.expanduser("~"), ".config", "wolfcore")
CONF = os.path.join(CONF_DIR, "launcher.json")
LOG = os.path.join(CONF_DIR, "engine.log")
REPO = "https://github.com/SSXL-Dev/WolfCore-Engine"
try:
    VERSION = open(os.path.join(HERE, "VERSION")).read().strip()
except OSError:
    VERSION = ""

# key, name, subtitle, file the game needs, colour of its card
MOVE_NAMES = ["Analog stick (floating)", "Analog stick (fixed)", "Square pad"]
LOOK_NAMES = ["Drag anywhere", "Square pad"]

GAMES = [
    ("sp", "Single Player", "RTCW campaign", "pak0.pk3", "#4ADE80"),
    ("mp", "Multiplayer", "RTCW online", "mp_pak0.pk3", "#F87171"),
    ("coop", "Co-op", "RTCW Coop \u00b7 coopmain", "pak0.pk3", "#60A5FA"),
]
ACCENTS = [("Amber", "#F59E0B"), ("Sky Blue", "#38BDF8"), ("Lime Green", "#84CC16"),
           ("Violet", "#A78BFA"), ("Crimson", "#F43F5E"), ("Teal", "#14B8A6")]
THEMES = {   # bg, card, field, line, text, sub, on-accent
    "AMOLED": ("#000000", "#0A0F14", "#131A21", "#1C252E", "#F1F6FA", "#8A99A8", "#1A1100"),
    "Dark":   ("#0E1419", "#151C23", "#1D2630", "#2A3541", "#E8EEF4", "#93A1AF", "#1A1100"),
    "Light":  ("#F2F7FB", "#FFFFFF", "#E8F0F6", "#D3E0EA", "#0E1A24", "#5A6B7B", "#FFFFFF"),
}


def css(theme, accent):
    bg, card, field, line, text, sub, on = THEMES[theme]
    acc = accent
    out = """
window, .page {{ background: {bg}; }}
label {{ color: {text}; }}
.sub {{ color: {sub}; font-size: 13px; }}
.h1 {{ font-size: 26px; font-weight: bold; }}
.sec {{ color: {sub}; font-size: 12px; font-weight: bold; }}
.side {{ background: {card}; border-right: 1px solid {line}; }}
.card {{ background: {card}; border: 1px solid {line}; border-radius: 18px; padding: 18px; }}
.name {{ font-size: 18px; font-weight: bold; }}
.small {{ font-size: 12px; font-weight: bold; }}
.ok {{ color: {acc}; }}
.bad {{ color: #EF6A5E; }}
button {{ box-shadow: none; background-image: none; }}
button.nav {{ background: transparent; border: none; border-radius: 16px; padding: 12px 16px; }}
button.nav label {{ color: {sub}; font-weight: bold; font-size: 14px; }}
button.nav.on {{ background: alpha({acc}, 0.18); }}
button.nav.on label {{ color: {acc}; }}
button.nav image {{ color: {sub}; }}
button.nav.on image {{ color: {acc}; }}
.card.game:hover {{ border-color: {acc}; }}
.card.note {{ border-color: alpha({acc}, 0.4); }}
.card.note .name {{ color: {acc}; font-size: 15px; }}
.chipok {{ color: {acc}; background: alpha({acc}, 0.16); border-radius: 12px; padding: 3px 10px; }}
.chipbad {{ color: #EF6A5E; background: alpha(#EF6A5E, 0.16); border-radius: 12px; padding: 3px 10px; }}
button.play {{ background: {acc}; border: none; border-radius: 24px; padding: 10px 30px; }}
button.play label {{ color: {on}; font-weight: bold; font-size: 14px; }}
button.soft, button.chip {{ background: {field}; border: 1px solid {line}; border-radius: 16px; padding: 6px 16px; }}
button.chip.on {{ border-color: {acc}; }}
button.chip.on label {{ color: {acc}; font-weight: bold; }}
button.sw {{ border-radius: 20px; min-width: 40px; min-height: 40px; padding: 0; border: 3px solid {card}; }}
button.sw.on {{ border-color: {text}; }}
entry {{ background: {field}; color: {text}; border: 1px solid {line}; border-radius: 12px; padding: 8px 12px; min-height: 22px; }}
switch:checked {{ background: {acc}; }}
.num {{ background: alpha({acc}, 0.18); border-radius: 18px; min-width: 36px; min-height: 36px; }}
.num label {{ color: {acc}; font-weight: bold; font-size: 15px; }}
""".format(bg=bg, card=card, field=field, line=line, text=text, sub=sub, on=on, acc=acc)
    for i, (_, c) in enumerate(ACCENTS):
        out += "button.sw%d {background: %s;}\n" % (i, c)
    for key, _, _, _, c in GAMES:
        out += ".g-%s {border-top: 4px solid %s;}\n.gc-%s label {color: %s;}\n" % (key, c, key, c)
    return out.encode()


def load_conf():
    try:
        with open(CONF) as f:
            return json.load(f)
    except Exception:
        return {}


def save_conf(c):
    try:
        os.makedirs(CONF_DIR, exist_ok=True)
        with open(CONF, "w") as f:
            json.dump(c, f)
    except OSError:
        pass


def has_file(folder, name):
    try:
        return any(n.lower() == name for n in os.listdir(os.path.join(ROOT, folder)))
    except OSError:
        return False


def lab(text, *classes, xalign=0.0, wrap=False):
    l = Gtk.Label(label=text, xalign=xalign)
    for c in classes:
        l.get_style_context().add_class(c)
    if wrap:
        l.set_line_wrap(True)
        l.set_max_width_chars(60)
    return l


def with_class(w, *classes):
    for c in classes:
        w.get_style_context().add_class(c)
    return w


def pic(name, size):
    p = os.path.join(HERE, name)
    if os.path.exists(p):
        return Gtk.Image.new_from_pixbuf(GdkPixbuf.Pixbuf.new_from_file_at_scale(p, size, size, True))
    return Gtk.Box()


class App(Gtk.Window):
    def __init__(self):
        super().__init__(title="WolfCore Engine")
        self.conf = load_conf()
        self.proc = None
        self.page = "games"
        self.status_text = ""
        self.provider = Gtk.CssProvider()
        Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(), self.provider, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
        self.set_default_size(1040, 600)      # wide, like a desktop window
        self.set_size_request(860, 520)
        self.set_position(Gtk.WindowPosition.CENTER)
        icon = os.path.join(HERE, "icon.png")
        if os.path.exists(icon):
            self.set_icon_from_file(icon)
        self.root = None
        self.build()

    # ---- settings values
    def theme(self):
        t = self.conf.get("theme", "AMOLED")
        return t if t in THEMES else "AMOLED"

    def accent_index(self):
        i = self.conf.get("accent", 0)
        return i if isinstance(i, int) and 0 <= i < len(ACCENTS) else 0

    def set_conf(self, **kw):
        self.conf.update(kw)
        save_conf(self.conf)

    # ---- layout
    def build(self):
        self.provider.load_from_data(css(self.theme(), ACCENTS[self.accent_index()][1]))
        if self.root is not None:
            self.remove(self.root)
        self.root = Gtk.Box()
        self.add(self.root)

        side = with_class(Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6), "side")
        side.set_size_request(230, -1)
        side.set_border_width(18)
        head = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        head.pack_start(pic("icon.png", 84), False, False, 0)
        head.pack_start(lab("WolfCore Engine", "name", xalign=0.5), False, False, 0)
        head.pack_start(lab("Return to Castle Wolfenstein", "sub", xalign=0.5), False, False, 0)
        side.pack_start(head, False, False, 14)
        self.navs = {}
        theme = Gtk.IconTheme.get_default()
        for key, text, icon in (("games", "Games", "applications-games-symbolic"),
                                ("settings", "Settings", "preferences-system-symbolic"),
                                ("guide", "Guide", "help-about-symbolic")):
            b = with_class(Gtk.Button(), "nav")
            inner = Gtk.Box(spacing=12)
            if theme.has_icon(icon):
                inner.pack_start(Gtk.Image.new_from_icon_name(icon, Gtk.IconSize.LARGE_TOOLBAR), False, False, 0)
            inner.pack_start(Gtk.Label(label=text, xalign=0.0), True, True, 0)
            b.add(inner)
            b.connect("clicked", lambda _b, k=key: self.show_page(k))
            side.pack_start(b, False, False, 0)
            self.navs[key] = b
        side.pack_end(lab("SSXL-Dev \u00b7 v" + VERSION if VERSION else "SSXL-Dev", "sub", xalign=0.5), False, False, 0)
        self.root.pack_start(side, False, False, 0)

        self.stack = Gtk.Stack()
        self.stack.set_transition_type(Gtk.StackTransitionType.CROSSFADE)
        self.stack.add_named(self.wrap(self.games_page()), "games")
        self.stack.add_named(self.wrap(self.settings_page()), "settings")
        self.stack.add_named(self.wrap(self.guide_page()), "guide")
        self.root.pack_start(self.stack, True, True, 0)
        self.root.show_all()
        self.show_page(self.page)

    def wrap(self, content):
        sc = Gtk.ScrolledWindow()
        sc.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        with_class(content, "page")
        content.set_border_width(28)
        holder = with_class(Gtk.Box(), "page")
        holder.set_halign(Gtk.Align.CENTER)
        holder.pack_start(content, True, True, 0)
        sc.add(holder)

        def fit(_w, alloc):
            target = max(520, min(1100, alloc.width - 4))
            if holder.get_size_request()[0] != target:
                GLib.idle_add(holder.set_size_request, target, -1)
        sc.connect("size-allocate", fit)
        return sc

    def show_page(self, key):
        self.page = key
        self.stack.set_visible_child_name(key)
        for k, b in self.navs.items():
            ctx = b.get_style_context()
            (ctx.add_class if k == key else ctx.remove_class)("on")

    def page_box(self, title, sub):
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=14)
        box.pack_start(lab(title, "h1"), False, False, 0)
        box.pack_start(lab(sub, "sub"), False, False, 0)
        return box

    def card(self, parent, spacing=8):
        c = with_class(Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=spacing), "card")
        parent.pack_start(c, False, False, 0)
        return c

    # ---- pages
    def games_page(self):
        box = self.page_box("Games", "Pick a game and press Play")
        c = self.card(box)
        row = Gtk.Box(spacing=12)
        left = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        left.pack_start(lab("Game files folder", "name"), False, False, 0)
        p = lab(os.path.join(ROOT, "main"), "sub")
        p.set_ellipsize(3)
        p.set_selectable(True)
        left.pack_start(p, False, False, 0)
        row.pack_start(left, True, True, 0)
        b = with_class(Gtk.Button(label="Open folder"), "soft")
        b.set_valign(Gtk.Align.CENTER)
        b.connect("clicked", lambda *_: self.open_folder())
        row.pack_end(b, False, False, 0)
        found = has_file("main", "pak0.pk3") or has_file("main", "mp_pak0.pk3")
        chip = lab("Game files found" if found else "Game files missing", "small", "chipok" if found else "chipbad")
        chip.set_valign(Gtk.Align.CENTER)
        row.pack_end(chip, False, False, 6)
        c.pack_start(row, False, False, 0)
        c.pack_start(lab("Copy your own RTCW files (pak0.pk3 ...) into the main folder. They are not included.", "sub"), False, False, 0)

        n = with_class(Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=3), "card", "note")
        n.pack_start(lab("Network protocol", "name"), False, False, 0)
        n.pack_start(lab("This version uses a newer protocol than rtcwcoop 1.0.2 and the other official releases, so it cannot play with them. To play together across Android, Linux and Windows, everyone needs WolfCore Engine.", "sub", wrap=True), False, False, 0)
        box.pack_start(n, False, False, 0)

        box.pack_start(lab("GAMES", "sec"), False, False, 6)
        cards = Gtk.Box(spacing=16, homogeneous=True)
        for key, name, sub, need, color in GAMES:
            ok = has_file("main", need)
            c = with_class(Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6), "card", "game", "g-" + key)
            c.pack_start(pic("art/game_icon_%s.png" % key, 160), False, False, 8)
            c.pack_start(lab(name, "name", xalign=0.5), False, False, 0)
            c.pack_start(lab(sub, "sub", xalign=0.5), False, False, 0)
            st = lab("READY" if ok else "MISSING " + need.upper(), "small", "ok" if ok else "bad", xalign=0.5)
            c.pack_start(st, False, False, 4)
            b = with_class(Gtk.Button(label="Play"), "play")
            b.set_halign(Gtk.Align.CENTER)
            b.connect("clicked", lambda _b, k=key: self.play(k))
            c.pack_start(b, False, False, 6)
            cards.pack_start(c, True, True, 0)
        box.pack_start(cards, False, False, 0)
        self.status = lab(self.status_text, "sub")
        box.pack_start(self.status, False, False, 6)
        return box

    def settings_page(self):
        box = self.page_box("Settings", "Display, engine and look of this launcher")

        box.pack_start(lab("DISPLAY", "sec"), False, False, 6)
        c = self.card(box, 10)
        row = Gtk.Box(spacing=10)
        row.pack_start(lab("Fullscreen (desktop size)", "name"), True, True, 0)
        self.sw_full = Gtk.Switch()
        self.sw_full.set_active(self.conf.get("fullscreen", True))
        self.sw_full.set_valign(Gtk.Align.CENTER)
        self.sw_full.connect("notify::active", lambda s, _p: self.set_conf(fullscreen=s.get_active()))
        row.pack_end(self.sw_full, False, False, 0)
        c.pack_start(row, False, False, 0)
        row = Gtk.Box(spacing=10)
        row.pack_start(lab("Window size", "name"), True, True, 0)
        self.en_size = Gtk.Entry()
        self.en_size.set_width_chars(11)
        self.en_size.set_text(self.conf.get("size", "1280x720"))
        self.en_size.connect("changed", lambda e: self.set_conf(size=e.get_text()))
        row.pack_end(self.en_size, False, False, 0)
        c.pack_start(row, False, False, 0)
        c.pack_start(lab("Used when fullscreen is off, for example 1280x720.", "sub"), False, False, 0)

        # the same touch options as the Android app; off by default on a desktop
        box.pack_start(lab("TOUCH CONTROLS", "sec"), False, False, 6)
        c = self.card(box, 10)
        row = Gtk.Box(spacing=10)
        left = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        left.pack_start(lab("On-screen touch controls", "name"), False, False, 0)
        left.pack_start(lab("For touchscreens. Off by default; the choices below are saved with your settings.", "sub"), False, False, 0)
        row.pack_start(left, True, True, 0)
        self.sw_touch = Gtk.Switch()
        self.sw_touch.set_active(self.conf.get("touch", False))
        self.sw_touch.set_valign(Gtk.Align.CENTER)
        row.pack_end(self.sw_touch, False, False, 0)
        c.pack_start(row, False, False, 0)
        opts = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        c.pack_start(opts, False, False, 0)

        row = Gtk.Box(spacing=10)
        row.pack_start(lab("Button opacity", "name"), True, True, 0)
        sc = Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL, 15, 100, 5)
        sc.set_value(self.conf.get("opacity", 85))
        sc.set_size_request(220, -1)
        sc.set_draw_value(True)
        sc.connect("value-changed", lambda w: self.set_conf(opacity=int(w.get_value())))
        row.pack_end(sc, False, False, 0)
        opts.pack_start(row, False, False, 0)

        row = Gtk.Box(spacing=10)
        row.pack_start(lab("Vibration", "name"), True, True, 0)
        sw = Gtk.Switch()
        sw.set_active(self.conf.get("vibration", True))
        sw.set_valign(Gtk.Align.CENTER)
        sw.connect("notify::active", lambda w, _p: self.set_conf(vibration=w.get_active()))
        row.pack_end(sw, False, False, 0)
        opts.pack_start(row, False, False, 0)

        for key, title, names in (("move", "Move control", MOVE_NAMES), ("look", "Look control", LOOK_NAMES)):
            opts.pack_start(lab(title, "name"), False, False, 0)
            r = Gtk.Box(spacing=8)
            for i, n in enumerate(names):
                b = with_class(Gtk.Button(label=n), "chip")
                if i == self.conf.get(key, 0):
                    with_class(b, "on")
                b.connect("clicked", lambda _b, k=key, i=i: self.set_look(**{k: i}))
                r.pack_start(b, False, False, 0)
            opts.pack_start(r, False, False, 0)

        row = Gtk.Box(spacing=10)
        row.pack_start(lab("Invert look (Y axis)", "name"), True, True, 0)
        sw = Gtk.Switch()
        sw.set_active(self.conf.get("invert", False))
        sw.set_valign(Gtk.Align.CENTER)
        sw.connect("notify::active", lambda w, _p: self.set_conf(invert=w.get_active()))
        row.pack_end(sw, False, False, 0)
        opts.pack_start(row, False, False, 0)

        def touch_changed(w, _p=None):
            self.set_conf(touch=w.get_active())
            opts.set_sensitive(w.get_active())
        self.sw_touch.connect("notify::active", touch_changed)
        opts.set_sensitive(self.sw_touch.get_active())

        box.pack_start(lab("ENGINE", "sec"), False, False, 6)
        c = self.card(box, 8)
        c.pack_start(lab("Startup commands", "name"), False, False, 0)
        self.en_args = Gtk.Entry()
        self.en_args.set_placeholder_text("+set com_maxfps 125")
        self.en_args.set_text(self.conf.get("args", ""))
        self.en_args.connect("changed", lambda e: self.set_conf(args=e.get_text()))
        c.pack_start(self.en_args, False, False, 0)
        c.pack_start(lab("Extra engine arguments, added to every game you start.", "sub"), False, False, 0)

        box.pack_start(lab("APPEARANCE", "sec"), False, False, 6)
        c = self.card(box, 10)
        c.pack_start(lab("Mode", "name"), False, False, 0)
        row = Gtk.Box(spacing=8)
        for t in THEMES:
            b = with_class(Gtk.Button(label=t), "chip")
            if t == self.theme():
                with_class(b, "on")
            b.connect("clicked", lambda _b, t=t: self.set_look(theme=t))
            row.pack_start(b, False, False, 0)
        c.pack_start(row, False, False, 0)
        c.pack_start(lab("Accent colour", "name"), False, False, 6)
        row = Gtk.Box(spacing=10)
        for i, (name, _) in enumerate(ACCENTS):
            b = with_class(Gtk.Button(), "sw", "sw%d" % i)
            b.set_tooltip_text(name)
            if i == self.accent_index():
                with_class(b, "on")
            b.connect("clicked", lambda _b, i=i: self.set_look(accent=i))
            row.pack_start(b, False, False, 0)
        c.pack_start(row, False, False, 0)

        box.pack_start(lab("SYSTEM", "sec"), False, False, 6)
        c = self.card(box, 8)
        row = Gtk.Box(spacing=12)
        left = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        left.pack_start(lab("Applications menu", "name"), False, False, 0)
        left.pack_start(lab("Adds WolfCore Engine to the Games section of your menu", "sub"), False, False, 0)
        row.pack_start(left, True, True, 0)
        b = with_class(Gtk.Button(label="Add shortcut"), "soft")
        b.set_valign(Gtk.Align.CENTER)
        b.connect("clicked", lambda *_: self.add_shortcut())
        row.pack_end(b, False, False, 0)
        c.pack_start(row, False, False, 0)

        box.pack_start(lab("ABOUT", "sec"), False, False, 6)
        c = self.card(box, 8)
        row = Gtk.Box(spacing=12)
        left = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        left.pack_start(lab("WolfCore Engine " + VERSION, "name"), False, False, 0)
        left.pack_start(lab("Developed by SSXL-Dev", "sub"), False, False, 0)
        row.pack_start(left, True, True, 0)
        for text, fn in (("Project page", lambda *_: webbrowser.open(REPO)), ("Open log", lambda *_: self.open_log())):
            b = with_class(Gtk.Button(label=text), "soft")
            b.set_valign(Gtk.Align.CENTER)
            b.connect("clicked", fn)
            row.pack_end(b, False, False, 0)
        c.pack_start(row, False, False, 0)
        return box

    def guide_page(self):
        box = self.page_box("Guide", "How to get the game and start playing")
        steps = [
            ("Get the game", "WolfCore Engine does not contain any game data. You need your own copy of Return to Castle Wolfenstein, from Steam or GOG."),
            ("Find the Main folder", "Install it on a PC and open its install folder. The files you need are in its Main folder."),
            ("Copy the .pk3 files", "Copy them into the main folder next to this launcher:\n%s\npak0.pk3 and sp_pak1 to sp_pak4 (single player), mp_pak0 to mp_pak5 (multiplayer)." % os.path.join(ROOT, "main")),
            ("Check the cards", "In Games, a card says READY when its files are found. If a file is missing, the card names it."),
            ("Co-op", "Co-op uses the RTCW 1.41 files. Its own data is included and is put in the coopmain folder on every start."),
            ("Playing together", "This build uses the same engine version as the Android app, so Linux and Android players can join each other. The official rtcwcoop 1.0.2 is older and cannot join."),
        ]
        for i, (t, d) in enumerate(steps, 1):
            c = with_class(Gtk.Box(spacing=14), "card")
            n = with_class(Gtk.Box(), "num")
            n.set_valign(Gtk.Align.START)
            n.set_center_widget(lab(str(i), xalign=0.5))
            c.pack_start(n, False, False, 0)
            col = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=3)
            col.pack_start(lab(t, "name"), False, False, 0)
            col.pack_start(lab(d, "sub", wrap=True), False, False, 0)
            c.pack_start(col, True, True, 0)
            box.pack_start(c, False, False, 0)
        return box

    # ---- actions
    def set_look(self, **kw):
        self.set_conf(**kw)
        self.build()

    def open_folder(self):
        os.makedirs(os.path.join(ROOT, "main"), exist_ok=True)
        subprocess.Popen(["xdg-open", os.path.join(ROOT, "main")])

    def add_shortcut(self):
        script = os.path.join(ROOT, "bin", "install-shortcut.sh")
        try:
            r = subprocess.run([script], capture_output=True, text=True, timeout=20)
            self.message(r.stdout.strip() or "Done.")
        except Exception as e:
            self.message("Could not add the shortcut: %s" % e)

    def open_log(self):
        os.makedirs(CONF_DIR, exist_ok=True)
        if not os.path.exists(LOG):
            open(LOG, "a").close()
        subprocess.Popen(["xdg-open", LOG])

    def message(self, text):
        d = Gtk.MessageDialog(transient_for=self, modal=True, message_type=Gtk.MessageType.INFO,
                              buttons=Gtk.ButtonsType.OK, text=text)
        d.run()
        d.destroy()

    def play(self, key):
        if self.proc is not None and self.proc.poll() is None:
            self.message("A game is already running.")
            return
        need = next(g[3] for g in GAMES if g[0] == key)
        if not has_file("main", need):
            self.message("%s is missing.\nCopy your own RTCW game files into:\n%s" % (need, os.path.join(ROOT, "main")))
            return
        args = []
        if self.conf.get("fullscreen", True):
            args += ["+set", "r_fullscreen", "1", "+set", "r_mode", "-2"]
        else:
            w, _, h = self.conf.get("size", "1280x720").lower().partition("x")
            if not (w.strip().isdigit() and h.strip().isdigit()):
                w, h = "1280", "720"
            args += ["+set", "r_fullscreen", "0", "+set", "r_mode", "-1",
                     "+set", "r_customwidth", w.strip(), "+set", "r_customheight", h.strip()]
        try:
            args += shlex.split(self.conf.get("args", ""))
        except ValueError:
            self.message("The startup commands have an unclosed quote.")
            return
        os.makedirs(CONF_DIR, exist_ok=True)
        logf = open(LOG, "w")
        self.proc = subprocess.Popen([os.path.join(ROOT, "wolfcore.sh"), key] + args, cwd=ROOT,
                                     stdout=logf, stderr=subprocess.STDOUT)
        self.status_text = "Running..."
        self.status.set_text(self.status_text)
        self.iconify()
        GLib.timeout_add(1000, self.watch)

    def watch(self):
        if self.proc is None or self.proc.poll() is None:
            return True
        code = self.proc.returncode
        self.proc = None
        self.status_text = "Game closed." if code == 0 else "The game stopped (code %s). Settings > Open log shows why." % code
        self.build()
        self.deiconify()
        self.present()
        return False


if __name__ == "__main__":
    win = App()
    win.connect("destroy", Gtk.main_quit)
    win.show_all()
    Gtk.main()

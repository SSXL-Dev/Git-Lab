#!/usr/bin/env python3
"""WolfCore Engine launcher for Linux (GTK 3, installed by default on Linux Mint).

The same design and the same settings as the Android app, laid out wide for a desktop window:
Games, Settings and Guide pages, one settings page per game, one card per game.
"""
import glob, json, os, shlex, subprocess, sys, webbrowser

import gi
gi.require_version("Gtk", "3.0")
from gi.repository import Gdk, GdkPixbuf, GLib, Gtk, Pango

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import servers

HERE = os.path.dirname(os.path.abspath(__file__))      # platform/
ROOT = os.environ.get("WOLFCORE_DIR") or os.path.dirname(HERE)
CONF_DIR = os.path.join(os.path.expanduser("~"), ".config", "wolfcore")
CONF = os.path.join(CONF_DIR, "launcher.json")
LOG = os.path.join(CONF_DIR, "engine.log")
BRIDGE = os.path.join(CONF_DIR, "bridge")     # the engine writes "menu" or "game" to state here and reads one "connect" line from cmd
REPO = "https://github.com/SSXL-Dev/WolfCore-Engine"
START = os.path.join(ROOT, "WolfCore-Engine")
try:
    VERSION = open(os.path.join(HERE, "VERSION")).read().strip()
except OSError:
    VERSION = ""

NOTICE = ("This version uses a newer protocol than rtcwcoop 1.0.2 and the other official releases, so it cannot play with them. "
          "To play together across Android, Linux and Windows, everyone needs WolfCore Engine.")
MOVE_NAMES = ["Analog stick (appears where you click)", "Analog stick (fixed place)", "Square pad"]
LOOK_NAMES = ["Drag anywhere", "Square pad"]
DETAIL_NAMES = ["High", "Medium", "Low", "Lowest"]
FPS_MIN, FPS_MAX = 30, 333

# key, name, game title, subtitle, file the game needs, colour of its card
STORE_LINKS = {
    "Steam": "https://store.steampowered.com/app/9010/Return_to_Castle_Wolfenstein/",
    "GOG": "https://www.gog.com/en/game/return_to_castle_wolfenstein",
}
GAMES = [
    ("sp", "Single Player", "RTCW Single Player", "RTCW campaign", "pak0.pk3", "#4ADE80"),
    ("mp", "Multiplayer", "RTCW Multiplayer", "RTCW online", "mp_pak0.pk3", "#F87171"),
    ("coop", "Co-op", "RTCW Coop", "RTCW Coop \u00b7 coopmain", "pak0.pk3", "#60A5FA"),
]
# one look on every system: dark, with a violet accent
ACCENT = "#A78BFA"
THEME = ("#000000", "#0D141B", "#18212A", "#2C3844", "#F5F9FC", "#A3B1BF", "#120B24")   # bg, card, field, line, text, sub, on-accent


def rgb(hexcol):
    h = hexcol.lstrip("#")
    return int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16)


def css():
    bg, card, field, line, text, sub, on = THEME
    acc = ACCENT
    glow = ACCENT
    if glow:
        r, g, b = rgb(glow)
        glowcss = "linear-gradient(to bottom, rgba(%d,%d,%d,0.30), rgba(%d,%d,%d,0.0) 420px)" % (r, g, b, r, g, b)
    else:
        glowcss = "none"
    out = """
window {{ background: {bg}; }}
.pagebg {{ background-color: {bg}; background-image: {glowcss}; }}
.pagebg viewport, .page {{ background: transparent; }}
label {{ color: {text}; }}
.sub {{ color: {sub}; font-size: 13px; }}
.h1 {{ font-size: 26px; font-weight: bold; }}
.sec {{ color: {sub}; font-size: 12px; font-weight: bold; letter-spacing: 2px; }}
.navbar {{ background: {card}; border: 1px solid {line}; border-radius: 40px; padding: 8px; }}
.card {{ background: {card}; border: 1px solid {line}; border-radius: 24px; padding: 18px; }}
.tile {{ background: {field}; border-radius: 18px; padding: 14px; }}
.title {{ font-family: "Noto Serif", "DejaVu Serif", serif; font-size: 32px; }}
.name {{ font-size: 17px; font-weight: bold; }}
.gname {{ font-size: 21px; font-weight: bold; }}
.small {{ font-size: 12px; font-weight: bold; }}
.ok {{ color: {acc}; }}
.bad {{ color: #EF6A5E; }}
button {{ box-shadow: none; background-image: none; outline: none; transition: all 150ms ease; }}
button:focus {{ outline: none; box-shadow: none; }}
button.tab {{ background: transparent; border: none; border-radius: 32px; min-height: 56px; padding: 0 24px; }}
button.tab:hover {{ background: alpha({text}, 0.06); }}
button.tab.on {{ background: alpha({acc}, 0.20); }}
button.storecard {{ background-color: {card}; border: 1px solid {line}; border-radius: 24px; padding: 16px 18px; }}
button.storecard:hover {{ border-color: {acc}; }}
.card.game:hover {{ border-color: {acc}; }}
.card.note {{ border-color: alpha({acc}, 0.45); }}
.card.note .name {{ color: {acc}; font-size: 15px; }}
.chipok {{ color: #4ADE80; background: {field}; border-radius: 18px; padding: 8px 16px; font-size: 14px; font-weight: bold; }}
.chipbad {{ color: #EF6A5E; background: {field}; border-radius: 18px; padding: 8px 16px; font-size: 14px; font-weight: bold; }}
button.play {{ background-color: {acc}; border: none; border-radius: 28px; padding: 12px 28px; min-height: 24px; }}
button.play:hover {{ background-color: shade({acc}, 1.12); }}
button.play:active {{ background-color: shade({acc}, 0.9); }}
button.play label {{ color: {on}; font-weight: bold; font-size: 16px; }}
button.chip {{ background-color: {field}; border: 1px solid {line}; border-radius: 20px; padding: 8px 20px; min-height: 22px; }}
button.soft {{ background-color: alpha({acc}, 0.16); border: none; border-radius: 24px; padding: 9px 22px; min-height: 22px; }}
button.soft label {{ color: {acc}; font-weight: bold; font-size: 14px; }}
button.soft:hover {{ background-color: alpha({acc}, 0.26); }}
button.chip:hover, button.round:hover {{ border-color: alpha({acc}, 0.65); background-color: alpha({acc}, 0.08); }}
button.soft:active, button.chip:active, button.round:active {{ background-color: alpha({acc}, 0.30); }}
button.round {{ background-color: {field}; border: 1px solid transparent; border-radius: 26px; padding: 0; min-width: 50px; min-height: 50px; }}
button.chip.on {{ border-color: {acc}; }}
button.chip.on label {{ color: {acc}; font-weight: bold; }}
button.sw {{ border-radius: 20px; min-width: 40px; min-height: 40px; padding: 0; border: 3px solid {card}; }}
button.sw.on {{ border-color: {text}; }}
entry {{ background: {field}; color: {text}; border: 1px solid {line}; border-radius: 12px; padding: 8px 12px; min-height: 22px; }}
switch {{ background-color: {field}; border: 1px solid {line}; border-radius: 15px; min-width: 48px; min-height: 26px; }}
switch slider {{ background-color: #C9D2DB; background-image: none; border: none; border-radius: 12px; min-width: 22px; min-height: 22px; margin: 1px; box-shadow: none; }}
switch:checked {{ background-color: {acc}; border-color: {acc}; }}
switch:checked slider {{ background-color: {on}; }}
switch:disabled {{ opacity: 0.45; }}
scale trough {{ background: {field}; min-height: 6px; border-radius: 3px; }}
scale highlight {{ background: {acc}; border-radius: 3px; }}
scale slider {{ background: {acc}; border: none; min-width: 18px; min-height: 18px; border-radius: 9px; }}
window.floating {{ background: transparent; }}
.floatbar {{ background: alpha(#000000, 0.62); border: 1px solid alpha(#FFFFFF, 0.22); border-radius: 26px; padding: 4px; }}
button.srv {{ background-color: {acc}; border: none; border-radius: 22px; padding: 7px 20px; min-height: 22px; }}
button.srv:hover {{ background-color: shade({acc}, 1.12); }}
button.srv label {{ color: {on}; font-weight: bold; font-size: 14px; }}
button.found {{ background-color: {field}; border: 1px solid {line}; border-radius: 16px; padding: 10px 14px; }}
button.found:hover {{ border-color: {acc}; background-color: alpha({acc}, 0.08); }}
.num {{ background: alpha({acc}, 0.18); border-radius: 18px; min-width: 36px; min-height: 36px; }}
.num label {{ color: {acc}; font-weight: bold; font-size: 15px; }}
""".format(bg=bg, card=card, field=field, line=line, text=text, sub=sub, on=on, acc=acc, glowcss=glowcss)
    for key, _, _, _, _, c in GAMES:
        out += ".g-%s {border-top: 4px solid %s;}\n" % (key, c)
        out += "button.play.p-%s {background-color: %s;}\nbutton.play.p-%s:hover {background-color: shade(%s, 1.12);}\nbutton.play.p-%s:active {background-color: shade(%s, 0.88);}\nbutton.round.r-%s:hover {border-color: %s; background-color: alpha(%s, 0.14);}\n" % (key, c, key, c, key, c, key, c, c)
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


_ICONS = {}


def icon_pixbuf(name, size):
    """The Android icons as PNGs (scripts/make_desktop_icons.py): art/ic_<name>.png."""
    key = (name, size)
    if key not in _ICONS:
        p = os.path.join(HERE, "art", "ic_%s.png" % name)
        _ICONS[key] = GdkPixbuf.Pixbuf.new_from_file_at_scale(p, size, size, True) if os.path.exists(p) else None
    return _ICONS[key]


def icon_image(name, size):
    pb = icon_pixbuf(name, size)
    return Gtk.Image.new_from_pixbuf(pb) if pb is not None else Gtk.Box()


def float_window(popup=True):
    """A borderless window that stays above the game (a POPUP on X11, which also sits above a fullscreen game)."""
    x11 = "X11" in type(Gdk.Display.get_default()).__name__
    w = Gtk.Window(type=Gtk.WindowType.POPUP if (popup and x11) else Gtk.WindowType.TOPLEVEL)
    w.set_decorated(False)
    w.set_keep_above(True)
    w.set_skip_taskbar_hint(True)
    scr = w.get_screen()
    vis = scr.get_rgba_visual()
    if vis is not None:
        w.set_visual(vis)
    w.set_app_paintable(True)
    with_class(w, "floating")
    return w


class ServersButton:
    """The one button over the game, like the Servers button of the Android app: only in the main menu and the pause menu."""

    def __init__(self, on_click):
        w = float_window()
        self._w = w
        bar = with_class(Gtk.Box(), "floatbar")
        b = with_class(Gtk.Button(label="\u2630  Servers"), "srv")
        b.connect("clicked", lambda *_: on_click())
        bar.pack_start(b, False, False, 0)
        w.add(bar)
        w.set_accept_focus(False)

    def show_top(self):
        w = self._w
        w.show_all()
        try:
            disp = Gdk.Display.get_default()
            mon = disp.get_primary_monitor() or disp.get_monitor(0)
            g = mon.get_geometry()
            width = w.get_preferred_width()[1] or 150
            w.move(g.x + (g.width - width) // 2, g.y + 10)
        except Exception:
            pass

    def hide_it(self):
        self._w.hide()

    def close(self):
        self._w.destroy()


class ServersWindow(Gtk.Window):
    """Join by address, servers found on this network, recent servers. Joining writes one connect line for the engine."""

    def __init__(self, app):
        super().__init__(type=Gtk.WindowType.TOPLEVEL)
        self.app = app
        self.set_title("Servers")
        self.set_default_size(480, 600)
        self.set_position(Gtk.WindowPosition.CENTER)
        self.set_keep_above(True)
        self.set_skip_taskbar_hint(True)
        outer = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        outer.set_border_width(20)
        self.add(outer)
        outer.pack_start(lab("Servers", "h1"), False, False, 0)
        outer.pack_start(lab("Join a game from the menu", "sub"), False, False, 0)

        outer.pack_start(lab("JOIN BY ADDRESS", "sec"), False, False, 6)
        row = Gtk.Box(spacing=10)
        self.entry = Gtk.Entry()
        self.entry.set_placeholder_text("192.168.1.20:27960")
        recent = app.recent()
        if recent:
            self.entry.set_text(recent[0])
        self.entry.connect("activate", lambda *_: self.join(self.entry.get_text()))
        row.pack_start(self.entry, True, True, 0)
        go = with_class(Gtk.Button(label="Join"), "play", "p-" + app.game_key)
        go.connect("clicked", lambda *_: self.join(self.entry.get_text()))
        row.pack_start(go, False, False, 0)
        outer.pack_start(row, False, False, 0)
        mine = servers.local_addresses()
        if mine:
            outer.pack_start(lab("Your address: %s  (port 27960 unless you changed it)" % ", ".join(mine), "sub", wrap=True), False, False, 0)

        self.status = lab("ON THIS NETWORK", "sec")
        outer.pack_start(self.status, False, False, 6)
        sc = Gtk.ScrolledWindow()
        sc.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        self.found = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        sc.add(self.found)
        outer.pack_start(sc, True, True, 0)
        if recent:
            outer.pack_start(lab("RECENT", "sec"), False, False, 6)
            for r in recent[:3]:
                outer.pack_start(self.item(r, "Joined before", r), False, False, 0)
        bottom = Gtk.Box()
        close = with_class(Gtk.Button(label="Close"), "soft")
        close.connect("clicked", lambda *_: self.destroy())
        bottom.pack_end(close, False, False, 0)
        outer.pack_start(bottom, False, False, 4)
        self.n = 0
        self.show_all()
        self.present()
        self.status.set_text("ON THIS NETWORK  \u00b7  searching...")
        servers.scan(lambda f: GLib.idle_add(self.add_found, f), lambda: GLib.idle_add(self.scan_done))

    def item(self, title, sub, addr):
        b = with_class(Gtk.Button(), "found")
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        box.pack_start(lab(title, "name"), False, False, 0)
        box.pack_start(lab(sub, "sub"), False, False, 0)
        b.add(box)
        b.connect("clicked", lambda *_: self.join(addr))
        return b

    def add_found(self, f):
        self.n += 1
        title = f["host"] or f["address"]
        sub = "%s%d/%d  \u00b7  %s" % (f["map"] + "  \u00b7  " if f["map"] else "", f["clients"], f["max"], f["address"])
        self.found.pack_start(self.item(title, sub, f["address"]), False, False, 0)
        self.found.show_all()
        return False

    def scan_done(self):
        self.status.set_text("ON THIS NETWORK  \u00b7  " + ("nobody found" if self.n == 0 else "%d found" % self.n))
        return False

    def join(self, raw):
        addr = servers.clean_address(raw)
        if not addr:
            self.status.set_text("WRITE AN ADDRESS FIRST")
            return
        self.app.send_connect(addr)
        self.destroy()


class App(Gtk.Window):
    def __init__(self):
        super().__init__(title="WolfCore Engine")
        self.conf = load_conf()
        self.proc = None
        self.srv_button = None
        self.srv_window = None
        self.game_key = "mp"
        self.page = "games"
        self.status_text = ""
        self.provider = Gtk.CssProvider()
        Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(), self.provider, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
        self.set_default_size(1100, 640)      # wide, like a desktop window
        self.set_size_request(900, 540)
        self.set_position(Gtk.WindowPosition.CENTER)
        icon = os.path.join(HERE, "icon.png")
        if os.path.exists(icon):
            self.set_icon_from_file(icon)
        self.root = None
        self.build()

    # ---- settings values
    def set_conf(self, **kw):
        self.conf.update(kw)
        save_conf(self.conf)

    def gconf(self, key, name, default):
        return self.conf.get("%s_%s" % (key, name), default)

    def set_g(self, key, name, value):
        self.set_conf(**{"%s_%s" % (key, name): value})

    # ---- layout
    def build(self):
        self.provider.load_from_data(css())
        keep = self.scroll_position()
        if self.root is not None:
            self.remove(self.root)
        self.root = Gtk.Overlay()
        self.add(self.root)

        self.stack = Gtk.Stack()
        self.stack.set_transition_type(Gtk.StackTransitionType.CROSSFADE)
        self.stack.add_named(self.wrap(self.games_page()), "games")
        self.stack.add_named(self.wrap(self.settings_page()), "settings")
        self.stack.add_named(self.wrap(self.guide_page()), "guide")
        for g in GAMES:
            self.stack.add_named(self.wrap(self.game_page(g)), "game:" + g[0])
        self.root.add(self.stack)

        # the floating bar at the bottom, the same three icons as the Android app
        bar = with_class(Gtk.Box(spacing=6, homogeneous=True), "navbar")
        bar.set_size_request(520, -1)
        bar.set_halign(Gtk.Align.CENTER)
        bar.set_valign(Gtk.Align.END)
        bar.set_margin_bottom(22)
        self.navs = {}
        for key, icon, tip in (("games", "play", "Games"), ("settings", "gear", "Settings"), ("guide", "info", "Guide")):
            b = with_class(Gtk.Button(), "tab")
            img = icon_image(icon + "_sub", 28)
            b.add(img)
            b.set_tooltip_text(tip)
            b.connect("clicked", lambda _b, k=key: self.show_page(k))
            bar.pack_start(b, True, True, 0)
            self.navs[key] = (b, icon, img)
        self.root.add_overlay(bar)
        self.root.show_all()
        self.show_page(self.page)
        self.restore_scroll(keep)

    def scroll_position(self):
        """Scroll offset of the page on screen, so a change redraws in place instead of jumping to the top."""
        try:
            sc = self.stack.get_visible_child()
            return (self.page, sc.get_vadjustment().get_value())
        except Exception:
            return None

    def restore_scroll(self, keep):
        if not keep or keep[0] != self.page:
            return
        def go():
            try:
                self.stack.get_visible_child().get_vadjustment().set_value(keep[1])
            except Exception:
                pass
            return False
        GLib.idle_add(go)

    def wrap(self, content):
        sc = with_class(Gtk.ScrolledWindow(), "pagebg")
        sc.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        with_class(content, "page")
        content.set_border_width(28)
        holder = with_class(Gtk.Box(), "page")
        holder.set_halign(Gtk.Align.CENTER)
        column = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        column.pack_start(content, True, True, 0)
        column.pack_start(Gtk.Box(), False, False, 60)       # room for the floating bar
        holder.pack_start(column, True, True, 0)
        sc.add(holder)

        def fit(_w, alloc):
            target = max(520, min(1020, alloc.width - 4))
            if holder.get_size_request()[0] != target:
                GLib.idle_add(holder.set_size_request, target, -1)
        sc.connect("size-allocate", fit)
        return sc

    def show_page(self, key):
        self.page = key
        self.stack.set_visible_child_name(key)
        base = "games" if key.startswith("game:") else key
        for k, (b, icon, img) in self.navs.items():
            ctx = b.get_style_context()
            on = k == base
            (ctx.add_class if on else ctx.remove_class)("on")
            pb = icon_pixbuf(icon + ("_acc" if on else "_sub"), 28)
            if pb is not None:
                img.set_from_pixbuf(pb)

    def page_box(self, title, sub, back=False):
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12)
        head = Gtk.Box(spacing=14)
        if back:
            b = with_class(Gtk.Button(label="\u2190"), "round")
            b.set_valign(Gtk.Align.CENTER)
            b.connect("clicked", lambda *_: self.show_page("games"))
            head.pack_start(b, False, False, 0)
        col = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        col.pack_start(lab(title, "h1"), False, False, 0)
        col.pack_start(lab(sub, "sub"), False, False, 0)
        head.pack_start(col, True, True, 0)
        box.pack_start(head, False, False, 0)
        return box

    def section(self, box, text):
        box.pack_start(lab(text.upper(), "sec"), False, False, 8)

    def card(self, parent, spacing=12):
        c = with_class(Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=spacing), "card")
        parent.pack_start(c, False, False, 0)
        return c

    def row(self, card, title, sub=None, widget=None, action=None, below=False):
        r = Gtk.Box(spacing=12)
        left = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        left.pack_start(lab(title, "name"), False, False, 0)
        if sub:
            left.pack_start(lab(sub, "sub", wrap=True), False, False, 0)
        r.pack_start(left, True, True, 0)
        if widget is not None and below:
            widget.set_halign(Gtk.Align.START)
            left.pack_start(widget, False, False, 6)
        elif widget is not None:
            widget.set_valign(Gtk.Align.CENTER)
            r.pack_end(widget, False, False, 0)
        if action:
            b = with_class(Gtk.Button(label=action[0]), "soft")
            b.set_valign(Gtk.Align.CENTER)
            b.connect("clicked", action[1])
            r.pack_end(b, False, False, 0)
        card.pack_start(r, False, False, 0)
        return r

    def switch(self, getter, setter):
        sw = Gtk.Switch()
        sw.set_active(getter)
        sw.connect("notify::active", lambda w, _p: setter(w.get_active()))
        return sw

    def scale(self, lo, hi, step, value, setter, unit=""):
        sc = Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL, lo, hi, step)
        sc.set_value(value)
        sc.set_size_request(260, -1)
        sc.set_draw_value(True)
        sc.set_value_pos(Gtk.PositionType.LEFT)
        sc.connect("format-value", lambda _w, v: "%d%s" % (v, unit))
        sc.connect("value-changed", lambda w: setter(int(w.get_value())))
        return sc

    def chips(self, names, current, pick):
        r = Gtk.Box(spacing=8)
        for i, n in enumerate(names):
            b = with_class(Gtk.Button(label=n), "chip")
            if i == current:
                with_class(b, "on")
            b.connect("clicked", lambda _b, i=i: pick(i))
            r.pack_start(b, False, False, 0)
        return r

    # ---- pages
    def games_page(self):
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=14)
        head = Gtk.Box(spacing=18)
        head.pack_start(pic("art/app_icon.png", 70), False, False, 0)
        col = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        col.set_valign(Gtk.Align.CENTER)
        col.pack_start(lab("WolfCore Engine", "title"), False, False, 0)
        col.pack_start(lab("Return to Castle Wolfenstein", "sub"), False, False, 0)
        head.pack_start(col, False, False, 0)
        box.pack_start(head, False, False, 6)

        found = has_file("main", "pak0.pk3") or has_file("main", "mp_pak0.pk3")
        c = with_class(Gtk.Box(spacing=16), "card")
        tile = with_class(Gtk.Box(), "tile")
        tile.pack_start(icon_image("folder_acc", 26), False, False, 0)
        tile.set_valign(Gtk.Align.CENTER)
        c.pack_start(tile, False, False, 0)
        info = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        info.set_valign(Gtk.Align.CENTER)
        info.pack_start(lab("Game data folder", "name"), False, False, 0)
        p = lab(os.path.join(ROOT, "main"), "sub")
        p.set_ellipsize(Pango.EllipsizeMode.MIDDLE)
        p.set_selectable(True)
        info.pack_start(p, False, False, 0)
        c.pack_start(info, True, True, 0)
        chip = lab("Ready" if found else "Missing", "chipok" if found else "chipbad")
        chip.set_valign(Gtk.Align.CENTER)
        c.pack_end(chip, False, False, 0)
        ob = with_class(Gtk.Button(label="Open folder"), "soft")
        ob.set_valign(Gtk.Align.CENTER)
        ob.connect("clicked", lambda *_: self.open_folder())
        c.pack_end(ob, False, False, 0)
        box.pack_start(c, False, False, 0)

        n = with_class(Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=4), "card", "note")
        n.pack_start(lab("Network protocol", "name"), False, False, 0)
        n.pack_start(lab(NOTICE, "sub", wrap=True), False, False, 0)
        box.pack_start(n, False, False, 0)

        self.section(box, "Games")
        for key, name, _title, sub, need, color in GAMES:
            ok = has_file("main", need)
            c = with_class(Gtk.Box(spacing=18), "card", "game", "g-" + key)
            c.pack_start(pic("art/card_%s.png" % key, 88), False, False, 0)
            col = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=3)
            col.set_valign(Gtk.Align.CENTER)
            col.pack_start(lab(name, "gname"), False, False, 0)
            col.pack_start(lab(sub, "sub"), False, False, 0)
            col.pack_start(lab("READY" if ok else "NEEDS " + need.upper(), "small", "ok" if ok else "bad"), False, False, 0)
            c.pack_start(col, True, True, 0)
            b = with_class(Gtk.Button(), "play", "p-" + key)
            inner = Gtk.Box(spacing=10)
            inner.pack_start(icon_image("play_dark", 20), False, False, 0)
            inner.pack_start(Gtk.Label(label="Play"), False, False, 0)
            b.add(inner)
            b.set_valign(Gtk.Align.CENTER)
            b.connect("clicked", lambda _b, k=key: self.play(k))
            c.pack_end(b, False, False, 0)
            sl = with_class(Gtk.Button(), "round", "r-" + key)
            sl.add(icon_image("sliders_acc", 26))
            sl.set_valign(Gtk.Align.CENTER)
            sl.set_tooltip_text("Settings of this game")
            sl.connect("clicked", lambda _b, k=key: self.show_page("game:" + k))
            c.pack_end(sl, False, False, 0)
            box.pack_start(c, False, False, 0)
        self.status = lab(self.status_text, "sub")
        box.pack_start(self.status, False, False, 6)
        return box

    def game_page(self, g):
        key, _name, title, _sub, _need, _color = g
        box = self.page_box(title, "Settings for this game only (%s)" % key, back=True)

        self.section(box, "Video")
        c = self.card(box)
        self.row(c, "Show FPS counter", None, self.switch(self.gconf(key, "showfps", False), lambda v: self.set_g(key, "showfps", v)))
        fps = self.gconf(key, "fps", 0)
        fpsbox = Gtk.Box(spacing=14)
        sc = self.scale(FPS_MIN, FPS_MAX, 1, fps or 60, lambda v: self.set_g(key, "fps", v), " FPS")
        sc.set_sensitive(fps != 0)

        def auto_toggled(on):
            self.set_g(key, "fps", 0 if on else int(sc.get_value()))
            sc.set_sensitive(not on)
        fpsbox.pack_start(lab("Engine default", "sub"), False, False, 0)
        fpsbox.pack_start(self.switch(fps == 0, auto_toggled), False, False, 0)
        fpsbox.pack_start(sc, False, False, 0)
        self.row(c, "FPS limit", "A steady 30 or 60 usually feels smoother than a higher number the computer cannot hold.", fpsbox)
        self.row(c, "Field of view", None, self.scale(70, 120, 1, self.gconf(key, "fov", 90), lambda v: self.set_g(key, "fov", v), "\u00b0"))
        self.row(c, "Texture detail", None, self.chips(DETAIL_NAMES, self.gconf(key, "detail", 0), lambda i: self.set_look_g(key, "detail", i)))

        self.section(box, "Sound")
        c = self.card(box)
        self.row(c, "Sound volume", None, self.scale(0, 100, 1, self.gconf(key, "vol", 100), lambda v: self.set_g(key, "vol", v), " %"))
        self.row(c, "Music volume", None, self.scale(0, 100, 1, self.gconf(key, "music", 60), lambda v: self.set_g(key, "music", v), " %"))

        self.section(box, "Advanced")
        c = self.card(box, 8)
        c.pack_start(lab("Startup commands", "name"), False, False, 0)
        en = Gtk.Entry()
        en.set_placeholder_text("+set cg_gibs 0")
        en.set_text(self.gconf(key, "startup", ""))
        en.connect("changed", lambda e: self.set_g(key, "startup", e.get_text()))
        c.pack_start(en, False, False, 0)
        c.pack_start(lab("Engine commands that run each time this game starts.", "sub"), False, False, 0)
        return box

    def settings_page(self):
        box = self.page_box("Settings", "Controls, game data and support")

        # the same touch options as the Android app; off by default on a desktop
        self.section(box, "Touch controls")
        c = self.card(box)
        touch_on = self.conf.get("touch", False)
        self.row(c, "On-screen touch controls", "For touchscreens. Off by default on a PC. The choices below are saved with your settings.",
                 self.switch(touch_on, lambda v: (self.set_conf(touch=v), opts.set_sensitive(v))))
        opts = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12)
        c.pack_start(opts, False, False, 0)
        self.row(opts, "Button opacity", None, self.scale(15, 100, 5, self.conf.get("opacity", 70), lambda v: self.set_conf(opacity=v), " %"))
        self.row(opts, "Vibration", "A short tick when you press a button",
                 self.switch(self.conf.get("vibration", True), lambda v: self.set_conf(vibration=v)))
        self.row(opts, "Move control", None, self.chips(MOVE_NAMES, self.conf.get("move", 0), lambda i: self.set_look(move=i)), below=True)
        self.row(opts, "Look control", None, self.chips(LOOK_NAMES, self.conf.get("look", 0), lambda i: self.set_look(look=i)), below=True)
        self.row(opts, "Invert look (Y axis)", None, self.switch(self.conf.get("invert", False), lambda v: self.set_conf(invert=v)))
        opts.set_sensitive(touch_on)

        self.section(box, "Display")
        c = self.card(box)
        self.row(c, "Fullscreen (desktop size)", None, self.switch(self.conf.get("fullscreen", True), lambda v: self.set_conf(fullscreen=v)))
        en = Gtk.Entry()
        en.set_width_chars(11)
        en.set_text(self.conf.get("size", "1280x720"))
        en.connect("changed", lambda e: self.set_conf(size=e.get_text()))
        self.row(c, "Window size", "Used when fullscreen is off, for example 1280x720.", en)

        self.section(box, "Game data")
        c = self.card(box)
        found = has_file("main", "pak0.pk3") or has_file("main", "mp_pak0.pk3")
        self.row(c, "Game data location",
                 "%s\n%s (put the .pk3 files in the main folder)" % (ROOT, "Game files found" if found else "Game files not found"),
                 None, ("Open folder", lambda *_: self.open_folder()))

        self.section(box, "System")
        c = self.card(box)
        self.row(c, "Applications menu", "Adds WolfCore Engine to the Games section of your menu",
                 None, ("Add shortcut", lambda *_: self.add_shortcut()))

        self.section(box, "Support")
        c = self.card(box)
        self.row(c, "Crash logs", "One engine.log with everything the last game printed", None, ("Show", lambda *_: self.show_log()))
        self.row(c, "Reset game config",
                 "Use this if the game shows a black screen. Deletes the saved engine settings, keeps your saves and launcher settings.",
                 None, ("Reset", lambda *_: self.reset_config()))
        self.row(c, "Project Page", "Source code, releases and bug reports on GitHub", None, ("Open", lambda *_: webbrowser.open(REPO)))
        self.row(c, "WolfCore Engine " + VERSION, "Developed by SSXL-Dev", None, ("Open", lambda *_: webbrowser.open("https://github.com/SSXL-Dev")))
        return box

    def guide_page(self):
        box = self.page_box("Guide", "How to get the game and start playing")
        main = os.path.join(ROOT, "main")
        steps = [
            ("Get the game", "WolfCore Engine does not contain any game data. You need your own copy of Return to Castle Wolfenstein, from Steam or GOG."),
            ("Install it on a PC", "Install the game with Steam or GOG, then open its install folder. The files you need are in its main folder."),
            ("Copy the .pk3 files", "Copy them into the main folder next to this launcher:\n%s\npak0.pk3 and sp_pak1 to sp_pak4 (single player), mp_pak0 to mp_pak5 (multiplayer)." % main),
            ("Check the cards", "In Games, a card says READY when its files are found. If a file is missing, the card names it."),
            ("Co-op", "Co-op uses the RTCW 1.41 files. Its own data is included and is put in the coopmain folder when needed."),
            ("Playing together", NOTICE),
        ]
        self.section(box, "1. Get the game")
        box.pack_start(lab("WolfCore Engine does not contain any game data. You need your own copy of Return to Castle Wolfenstein from one of these stores:", "sub", wrap=True), False, False, 0)
        for img, title, url in (("store_steam", "Steam", "store.steampowered.com"), ("store_gog", "GOG", "gog.com")):
            b = with_class(Gtk.Button(), "storecard")
            row = Gtk.Box(spacing=16)
            row.pack_start(pic("art/%s.png" % img, 64), False, False, 0)
            col = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
            col.set_valign(Gtk.Align.CENTER)
            col.pack_start(lab(title, "gname"), False, False, 0)
            col.pack_start(lab(url, "sub"), False, False, 0)
            row.pack_start(col, True, True, 0)
            arrow = icon_image("play_acc", 22)
            arrow.set_valign(Gtk.Align.CENTER)
            row.pack_end(arrow, False, False, 0)
            b.add(row)
            link = STORE_LINKS[title]
            b.connect("clicked", lambda _b, u=link: webbrowser.open(u))
            box.pack_start(b, False, False, 0)
        for i, (t, d) in enumerate(steps[1:], 2):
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

    def set_look_g(self, key, name, value):
        self.set_g(key, name, value)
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

    def show_log(self):
        try:
            with open(LOG, "rb") as f:
                f.seek(0, 2)
                n = min(f.tell(), 60000)
                f.seek(-n, 2)
                text = f.read().decode("utf-8", "replace")
        except OSError:
            text = "No log yet.\n\nExpected file:\n" + LOG
        d = Gtk.Dialog(title="engine.log", transient_for=self, modal=True)
        d.set_default_size(820, 480)
        tv = Gtk.TextView()
        tv.set_editable(False)
        tv.set_monospace(True)
        tv.get_buffer().set_text(text)
        sc = Gtk.ScrolledWindow()
        sc.add(tv)
        d.get_content_area().pack_start(sc, True, True, 0)
        d.add_button("Copy", 1)
        d.add_button("Close", 2)
        d.show_all()
        if d.run() == 1:
            Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD).set_text(text, -1)
        d.destroy()

    def reset_config(self):
        d = Gtk.MessageDialog(transient_for=self, modal=True, message_type=Gtk.MessageType.QUESTION,
                              buttons=Gtk.ButtonsType.NONE, text="Reset game config?")
        d.format_secondary_text("The engine's saved settings are deleted and recreated on the next start. Saves are kept.")
        d.add_button("Cancel", Gtk.ResponseType.CANCEL)
        d.add_button("Reset", Gtk.ResponseType.OK)
        ok = d.run() == Gtk.ResponseType.OK
        d.destroy()
        if not ok:
            return
        n = 0
        home = os.path.expanduser("~")
        for base in (ROOT, os.path.join(home, ".wolf")):
            for folder in ("main", "coopmain"):
                for f in glob.glob(os.path.join(base, folder, "wolfconfig*.cfg")):
                    try:
                        os.remove(f)
                        n += 1
                    except OSError:
                        pass
        self.message("%d files removed" % n)

    def message(self, text):
        d = Gtk.MessageDialog(transient_for=self, modal=True, message_type=Gtk.MessageType.INFO,
                              buttons=Gtk.ButtonsType.OK, text=text)
        d.run()
        d.destroy()

    def game_args(self, key):
        """Engine arguments from the launcher settings of one game. Only values you changed are passed, so what you set in the game menus stays."""
        a = []

        def has(name):
            return "%s_%s" % (key, name) in self.conf
        fps = self.gconf(key, "fps", 0)
        if fps:
            a += ["+set", "com_maxfps", str(fps)]
        if has("showfps"):
            a += ["+set", "cg_drawFPS", "1" if self.gconf(key, "showfps", False) else "0"]
        if has("fov"):
            a += ["+set", "cg_fov", str(self.gconf(key, "fov", 90))]
        if has("detail"):
            a += ["+set", "r_picmip", str(self.gconf(key, "detail", 0))]
        if has("vol"):
            a += ["+set", "s_volume", "%.2f" % (self.gconf(key, "vol", 100) / 100.0)]
        if has("music"):
            a += ["+set", "s_musicvolume", "%.2f" % (self.gconf(key, "music", 60) / 100.0)]
        return a

    def play(self, key):
        if self.proc is not None and self.proc.poll() is None:
            self.message("A game is already running.")
            return
        need = next(g[4] for g in GAMES if g[0] == key)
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
        args += self.game_args(key)
        try:
            args += shlex.split(self.gconf(key, "startup", ""))
        except ValueError:
            self.message("The startup commands have an unclosed quote.")
            return
        os.makedirs(CONF_DIR, exist_ok=True)
        logf = open(LOG, "w")
        env = dict(os.environ)
        if key != "sp":
            self.bridge_open(key)
            env["WOLFCORE_BRIDGE"] = BRIDGE
        self.proc = subprocess.Popen([START, key] + args, cwd=ROOT, stdout=logf, stderr=subprocess.STDOUT, env=env)
        self.status_text = "Running..."
        self.status.set_text(self.status_text)
        self.hide()      # the launcher disappears while the game runs and comes back when it ends
        GLib.timeout_add(1000, self.watch)

    # ---- the Servers button over the game (multiplayer and co-op; the engine writes the menu state, see scripts/wolfcore_bridge.py)
    def recent(self):
        return [a for a in str(self.conf.get("recent_servers", "")).split() if a]

    def bridge_open(self, key):
        self.game_key = key
        os.makedirs(BRIDGE, exist_ok=True)
        for n in ("state", "cmd"):
            try:
                os.remove(os.path.join(BRIDGE, n))
            except OSError:
                pass
        self.srv_button = ServersButton(self.open_servers)
        self.srv_window = None
        self.bridge_timer = GLib.timeout_add(400, self.bridge_poll)

    def bridge_poll(self):
        if self.proc is None or self.srv_button is None:
            return False
        try:
            with open(os.path.join(BRIDGE, "state")) as f:
                menu = f.read().strip() == "menu"
        except OSError:
            menu = False
        if menu:
            self.srv_button.show_top()
        else:
            self.srv_button.hide_it()
        return True

    def bridge_close(self):
        if self.srv_window is not None:
            try:
                self.srv_window.destroy()
            except Exception:
                pass
            self.srv_window = None
        if self.srv_button is not None:
            self.srv_button.close()
            self.srv_button = None

    def open_servers(self):
        if self.srv_window is not None:
            try:
                self.srv_window.present()
                return
            except Exception:
                self.srv_window = None
        self.srv_window = ServersWindow(self)
        self.srv_window.connect("destroy", lambda *_: setattr(self, "srv_window", None))

    def send_connect(self, addr):
        try:
            with open(os.path.join(BRIDGE, "cmd"), "w") as f:
                f.write("connect " + addr + "\n")
        except OSError:
            return
        keep = [addr] + [a for a in self.recent() if a != addr]
        self.set_conf(recent_servers=" ".join(keep[:5]))

    def watch(self):
        if self.proc is None or self.proc.poll() is None:
            return True
        code = self.proc.returncode
        self.proc = None
        self.bridge_close()
        self.status_text = "Game closed." if code == 0 else "The game stopped (code %s). Settings > Crash logs shows why." % code
        self.build()
        self.show_all()
        self.present()
        return False


if __name__ == "__main__":
    win = App()
    win.connect("destroy", Gtk.main_quit)
    win.show_all()
    Gtk.main()

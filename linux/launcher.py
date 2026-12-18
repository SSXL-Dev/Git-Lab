#!/usr/bin/env python3
"""WolfCore Engine launcher for Linux (GTK 3, installed by default on Linux Mint)."""
import json, os, shlex, subprocess, sys

import gi
gi.require_version("Gtk", "3.0")
from gi.repository import Gdk, GdkPixbuf, GLib, Gtk

DIR = os.environ.get("WOLFCORE_DIR") or os.path.dirname(os.path.abspath(__file__))
CONF_DIR = os.path.join(os.path.expanduser("~"), ".config", "wolfcore")
CONF = os.path.join(CONF_DIR, "launcher.json")
LOG = os.path.join(CONF_DIR, "engine.log")
VERSION = open(os.path.join(DIR, "VERSION")).read().strip() if os.path.exists(os.path.join(DIR, "VERSION")) else ""

GAMES = [
    ("sp", "Single Player", "The original campaign", "pak0.pk3"),
    ("mp", "Multiplayer", "Online play", "mp_pak0.pk3"),
    ("coop", "Co-op", "The campaign for several players", "pak0.pk3"),
]

CSS = b"""
window { background: #05070b; }
label { color: #e8ecf4; }
.title { font-size: 24px; font-weight: bold; }
.sub { color: #8a93a6; font-size: 13px; }
.card { background: #101520; border: 1px solid #1c2433; border-radius: 18px; padding: 16px; }
.name { font-size: 17px; font-weight: bold; }
.ok { color: #f59e0b; font-weight: bold; font-size: 12px; }
.bad { color: #ef6a5e; font-weight: bold; font-size: 12px; }
button.play { background: #f59e0b; color: #1a1205; border-radius: 22px; padding: 8px 26px; font-weight: bold; border: none; }
button.play label { color: #1a1205; }
button.soft { background: #1a2130; border-radius: 16px; border: 1px solid #263149; padding: 6px 14px; }
entry { background: #0a0e16; color: #e8ecf4; border: 1px solid #263149; border-radius: 12px; padding: 6px 10px; }
"""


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
        return any(n.lower() == name for n in os.listdir(os.path.join(DIR, folder)))
    except OSError:
        return False


def label(text, css=None, xalign=0.0):
    l = Gtk.Label(label=text, xalign=xalign)
    if css:
        l.get_style_context().add_class(css)
    return l


class Launcher(Gtk.Window):
    def __init__(self):
        super().__init__(title="WolfCore Engine")
        self.conf = load_conf()
        self.proc = None
        self.set_default_size(460, 720)
        self.set_position(Gtk.WindowPosition.CENTER)
        icon = os.path.join(DIR, "icon.png")
        if os.path.exists(icon):
            self.set_icon_from_file(icon)

        scroll = Gtk.ScrolledWindow()
        scroll.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        self.add(scroll)
        self.box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=14)
        self.box.set_border_width(20)
        scroll.add(self.box)
        self.build()
        self.show_all()

    def card(self):
        c = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        c.get_style_context().add_class("card")
        self.box.pack_start(c, False, False, 0)
        return c

    def build(self):
        for ch in self.box.get_children():
            self.box.remove(ch)

        head = Gtk.Box(spacing=14)
        icon = os.path.join(DIR, "icon.png")
        if os.path.exists(icon):
            pb = GdkPixbuf.Pixbuf.new_from_file_at_size(icon, 64, 64)
            head.pack_start(Gtk.Image.new_from_pixbuf(pb), False, False, 0)
        col = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        col.pack_start(label("WolfCore Engine", "title"), False, False, 0)
        col.pack_start(label("Return to Castle Wolfenstein" + ("  ·  " + VERSION if VERSION else ""), "sub"), False, False, 0)
        head.pack_start(col, True, True, 0)
        self.box.pack_start(head, False, False, 4)

        # game folder
        c = self.card()
        row = Gtk.Box(spacing=10)
        left = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        left.pack_start(label("Game files folder", "name"), False, False, 0)
        p = label(os.path.join(DIR, "main"), "sub")
        p.set_ellipsize(3)
        left.pack_start(p, False, False, 0)
        row.pack_start(left, True, True, 0)
        b = Gtk.Button(label="Open folder")
        b.get_style_context().add_class("soft")
        b.connect("clicked", lambda *_: self.open_folder())
        row.pack_end(b, False, False, 0)
        c.pack_start(row, False, False, 0)
        c.pack_start(label("Copy your own RTCW files (pak0.pk3 ...) into the main folder.", "sub"), False, False, 0)

        self.box.pack_start(label("GAMES", "sub"), False, False, 0)
        for key, name, sub, need in GAMES:
            ok = has_file("main", need)
            c = self.card()
            row = Gtk.Box(spacing=10)
            left = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
            left.pack_start(label(name, "name"), False, False, 0)
            left.pack_start(label(sub, "sub"), False, False, 0)
            left.pack_start(label("READY" if ok else "MISSING " + need, "ok" if ok else "bad"), False, False, 0)
            row.pack_start(left, True, True, 0)
            b = Gtk.Button(label="Play")
            b.get_style_context().add_class("play")
            b.set_valign(Gtk.Align.CENTER)
            b.connect("clicked", lambda _b, k=key: self.play(k))
            row.pack_end(b, False, False, 0)
            c.pack_start(row, False, False, 0)

        # options
        self.box.pack_start(label("OPTIONS", "sub"), False, False, 0)
        c = self.card()
        row = Gtk.Box(spacing=10)
        row.pack_start(label("Fullscreen (desktop size)"), True, True, 0)
        self.sw_full = Gtk.Switch()
        self.sw_full.set_active(self.conf.get("fullscreen", True))
        self.sw_full.set_valign(Gtk.Align.CENTER)
        row.pack_end(self.sw_full, False, False, 0)
        c.pack_start(row, False, False, 0)
        row = Gtk.Box(spacing=10)
        row.pack_start(label("Window size"), True, True, 0)
        self.en_size = Gtk.Entry()
        self.en_size.set_width_chars(11)
        self.en_size.set_text(self.conf.get("size", "1280x720"))
        row.pack_end(self.en_size, False, False, 0)
        c.pack_start(row, False, False, 0)
        c.pack_start(label("Used when fullscreen is off, for example 1280x720.", "sub"), False, False, 0)
        c.pack_start(label("Extra engine arguments"), False, False, 4)
        self.en_args = Gtk.Entry()
        self.en_args.set_placeholder_text("+set com_maxfps 125")
        self.en_args.set_text(self.conf.get("args", ""))
        c.pack_start(self.en_args, False, False, 0)

        self.status = label("", "sub")
        self.box.pack_start(self.status, False, False, 0)
        self.box.pack_start(label("Log: " + LOG, "sub"), False, False, 0)
        self.box.show_all()

    def open_folder(self):
        os.makedirs(os.path.join(DIR, "main"), exist_ok=True)
        subprocess.Popen(["xdg-open", os.path.join(DIR, "main")])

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
            self.message("%s is missing.\nCopy your own RTCW game files into:\n%s" % (need, os.path.join(DIR, "main")))
            return
        args = []
        if self.sw_full.get_active():
            args += ["+set", "r_fullscreen", "1", "+set", "r_mode", "-2"]
        else:
            w, _, h = self.en_size.get_text().lower().partition("x")
            if not (w.strip().isdigit() and h.strip().isdigit()):
                w, h = "1280", "720"
            args += ["+set", "r_fullscreen", "0", "+set", "r_mode", "-1",
                     "+set", "r_customwidth", w.strip(), "+set", "r_customheight", h.strip()]
        try:
            args += shlex.split(self.en_args.get_text())
        except ValueError:
            self.message("The extra arguments have an unclosed quote.")
            return
        self.conf = {"fullscreen": self.sw_full.get_active(), "size": self.en_size.get_text(), "args": self.en_args.get_text()}
        save_conf(self.conf)
        os.makedirs(CONF_DIR, exist_ok=True)
        logf = open(LOG, "w")
        self.proc = subprocess.Popen([os.path.join(DIR, "wolfcore.sh"), key] + args, cwd=DIR, stdout=logf, stderr=subprocess.STDOUT)
        self.status.set_text("Running...")
        self.iconify()
        GLib.timeout_add(1000, self.watch)

    def watch(self):
        if self.proc is None or self.proc.poll() is None:
            return True
        code = self.proc.returncode
        self.proc = None
        self.deiconify()
        self.present()
        self.build()
        self.status.set_text("Game closed." if code == 0 else "The game stopped (code %s). See the log below." % code)
        return False


if __name__ == "__main__":
    Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(), (lambda p: (p.load_from_data(CSS), p)[1])(Gtk.CssProvider()),
                                             Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
    win = Launcher()
    win.connect("destroy", Gtk.main_quit)
    Gtk.main()

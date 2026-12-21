#!/usr/bin/env python3
"""Turns the Android vector icons (android/.../res/drawable/ic_*.xml) into PNGs for the Linux and Windows launchers,
so the desktop icons are the very same shapes as on Android. Needs rsvg-convert. Output: linux/art/ic_<name>_<colour>.png"""
import os, re, subprocess, sys, xml.etree.ElementTree as ET

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SRC = os.path.join(ROOT, "android/app/src/main/res/drawable")
OUT = os.path.join(ROOT, "linux/art")
A = "{http://schemas.android.com/apk/res/android}"
COLORS = {"acc": "#A78BFA", "sub": "#A3B1BF", "dark": "#120B24"}
WANT = {"play": ("acc", "sub", "dark"), "gear": ("acc", "sub"), "info": ("acc", "sub"), "folder": ("acc",), "sliders": ("acc",)}


def svg(name, color):
    root = ET.parse(os.path.join(SRC, "ic_%s.xml" % name)).getroot()
    parts = []
    for p in root.findall("path"):
        d = p.get(A + "pathData")
        fill = p.get(A + "fillColor", "#00000000")
        stroke = p.get(A + "strokeColor")
        attrs = 'd="%s"' % d
        attrs += ' fill="%s"' % (color if fill.upper() not in ("#00000000",) else "none")
        if stroke:
            attrs += ' stroke="%s" stroke-width="%s" stroke-linecap="round" stroke-linejoin="round"' % (color, p.get(A + "strokeWidth", "1"))
        parts.append("<path %s/>" % attrs)
    return '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="96" height="96">%s</svg>' % "".join(parts)


for name, cols in WANT.items():
    for c in cols:
        out = os.path.join(OUT, "ic_%s_%s.png" % (name, c))
        subprocess.run(["rsvg-convert", "-w", "96", "-h", "96", "-o", out], input=svg(name, COLORS[c]).encode(), check=True)
        print("wrote", out)


# ---- pictures with rounded corners (the desktop launchers cannot round an image themselves)
def rounded(src, dst, size, radius_ratio):
    from PIL import Image, ImageDraw
    im = Image.open(src).convert("RGBA").resize((size, size), Image.LANCZOS)
    k = 4
    mask = Image.new("L", (size * k, size * k), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, size * k - 1, size * k - 1), int(size * k * radius_ratio), fill=255)
    mask = mask.resize((size, size), Image.LANCZOS)
    im.putalpha(mask)
    im.save(dst)
    print("wrote", dst)


for key in ("sp", "mp", "coop"):
    rounded(os.path.join(OUT, "game_icon_%s.png" % key), os.path.join(OUT, "card_%s.png" % key), 168, 0.2)
rounded(os.path.join(ROOT, "docs/icon.png"), os.path.join(OUT, "app_icon.png"), 132, 0.22)
for n in ("steam", "gog"):
    rounded(os.path.join(ROOT, "android/app/src/main/res/drawable-nodpi/store_%s.png" % n), os.path.join(OUT, "store_%s.png" % n), 128, 0.2)

#!/usr/bin/env python3
"""Bakes the launcher's Inter font into scripts/desktop/wc_font.h for the in-game menu (run once; needs Pillow)."""
import os
from PIL import Image, ImageDraw, ImageFont

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SIZE = 36
out = ["/* Made by scripts/make_menu_font.py from Inter (SIL Open Font License). 4 bits per pixel. */",
       "#define WC_FONT_SIZE %d" % SIZE,
       "typedef struct { short w, h, left, top, adv; int at; } wcGlyph_t;"]
for index, name in enumerate(("Regular", "Bold")):
    font = ImageFont.truetype(os.path.join(root, "rust/launcher/ui/fonts/Inter-%s.otf" % name), SIZE)
    ascent = font.getmetrics()[0]
    data, glyphs = [], []
    for code in range(32, 127):
        ch = chr(code)
        x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        at = len(data)
        if w and h:
            im = Image.new("L", (w, h))
            ImageDraw.Draw(im).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
            px = [(p + 8) // 17 for p in im.tobytes()]
            px += [0] * (len(px) & 1)
            data += [px[i] << 4 | px[i + 1] for i in range(0, len(px), 2)]
        glyphs.append("{%d,%d,%d,%d,%d,%d}" % (w, h, x0, ascent + y0, round(font.getlength(ch)), at))
    out.append("static const wcGlyph_t wcGlyphs%d[95] = {\n%s };" % (index, ",\n".join(
        ",".join(glyphs[i:i + 6]) for i in range(0, 95, 6))))
    out.append("static const unsigned char wcBits%d[] = {\n%s };" % (index, ",\n".join(
        ",".join(str(v) for v in data[i:i + 32]) for i in range(0, len(data), 32))))
open(os.path.join(root, "scripts/desktop/wc_font.h"), "w").write("\n".join(out) + "\n")

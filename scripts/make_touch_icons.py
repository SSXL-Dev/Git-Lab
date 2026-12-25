#!/usr/bin/env python3
"""Cuts the on-screen touch buttons out of the two sheets in art/ (4 x 5 round buttons, transparent background),
and puts every picture in the exact middle of its circle.

usage: make_touch_icons.py            (from anywhere; needs Pillow and numpy)

art/touch_helmet.png -> assets/touch/        (every button; the soldiers wear a helmet)
art/touch_bare.png   -> assets/touch/bare/   (only the soldier buttons, without a helmet)
The game shows the bare ones while the player has no armor.
"""
import os
import warnings
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "android", "app", "src", "main", "assets", "touch")

# row by row, as they sit on both sheets
NAMES = [
    "analog", "analog_bg", "chat", "weap_alt",
    "jump", "kick", "lean_l", "lean_r",
    "load", "menu", "next_weap", "prev_weap",
    "reload", "run", "save", "score",
    "shoot", "tduck", "use", "zoom",
]
SOLDIERS = ["jump", "lean_l", "lean_r", "run", "tduck"]     # also listed in TouchOverlay.java


def spans(line):
    """(start, end) of every stretch of a projection (1 = something solid there)."""
    out, start = [], None
    for i, v in enumerate(list(line) + [0]):
        if v and start is None:
            start = i
        elif not v and start is not None:
            if i - start > 100:
                out.append((start, i))
            start = None
    return out


def boxes(sheet):
    """The bounding box of each button, row by row, found from the transparency."""
    solid = sheet.getchannel("A").point(lambda v: 255 if v > 32 else 0)
    w = solid.size[0]
    found = []
    for top, bottom in spans(solid.getprojection()[1]):
        for left, right in spans(solid.crop((0, top, w, bottom)).getprojection()[0]):
            found.append((left, top, right, bottom))
    if len(found) != len(NAMES):
        raise SystemExit("expected %d buttons, found %d" % (len(NAMES), len(found)))
    for left, top, right, bottom in found:      # a button is round: a clipped or merged one is not
        if abs((right - left) - (bottom - top)) > 6:
            raise SystemExit("button at %d,%d is %d x %d, not round" % (left, top, right - left, bottom - top))
    return found


def smooth(button, size):
    """Enlarges a button and gives it a clean, anti-aliased round edge (the sheets have a thin, ragged one)."""
    inset = 1.5 * size / button.width                   # drop the ragged outermost pixels
    big = button.resize((size, size), Image.LANCZOS)
    mask = Image.new("L", (size * 4, size * 4), 0)      # drawn 4x larger, then shrunk: smooth edge
    ImageDraw.Draw(mask).ellipse((inset * 4, inset * 4, (size - inset) * 4 - 1, (size - inset) * 4 - 1), fill=255)
    big.putalpha(ImageChops.darker(big.getchannel("A"), mask.resize((size, size), Image.LANCZOS)))
    return big


def picture_mask(button):
    """Where the picture is (the bright pixels inside the ring, widened) and its bounding box."""
    size = button.width
    inside = Image.new("L", (size, size), 0)
    ImageDraw.Draw(inside).ellipse((size * .06, size * .06, size * .94, size * .94), fill=255)
    bright = button.convert("L").point(lambda v: 255 if v > 95 else 0)
    bright = ImageChops.darker(bright, inside)
    wide = ImageChops.darker(bright.filter(ImageFilter.MaxFilter(size // 20 | 1)), inside)
    return np.asarray(wide) > 0, bright.getbbox()


def centred(buttons):
    """All buttons share one disc with its ring: it is rebuilt from the pixels that no picture covers. Then only
    each picture (what differs from that disc) is laid on a clean copy of it, in the middle."""
    masks = {n: picture_mask(b) for n, b in buttons.items()}
    pixels = {n: np.asarray(b, dtype=np.float32) for n, b in buttons.items()}
    free = np.stack([np.where(masks[n][0][..., None], np.nan, pixels[n]) for n in buttons])
    with warnings.catch_warnings():                 # some pixels are covered on every button: filled below
        warnings.simplefilter("ignore", RuntimeWarning)
        disc = np.nanmedian(free, axis=0)
    size = disc.shape[0]
    y, x = np.indices((size, size))
    radius = np.hypot(x - size / 2 + .5, y - size / 2 + .5).astype(int)
    hole = np.isnan(disc[..., 0])
    rings = np.unique(radius[~hole])
    for c in range(4):                              # filled from the rest of the same ring, or its neighbours
        colour = [disc[..., c][(radius == r) & ~hole].mean() for r in rings]
        disc[..., c][hole] = np.interp(radius[hole], rings, colour)
    out = {}
    for n in buttons:
        mask, (left, top, right, bottom) = masks[n]
        difference = np.abs(pixels[n][..., :3] - disc[..., :3]).mean(axis=2)
        alpha = np.where(mask, np.clip((difference - 10) / 25, 0, 1), 0)[..., None]
        dx, dy = round((size - left - right) / 2), round((size - top - bottom) / 2)
        alpha = np.roll(alpha, (dy, dx), axis=(0, 1))
        moved = np.roll(pixels[n], (dy, dx), axis=(0, 1))
        done = disc * (1 - alpha) + moved * alpha
        done[..., 3] = pixels[n][..., 3]
        out[n] = Image.fromarray(np.clip(done, 0, 255).astype(np.uint8), "RGBA")
    return out


def main():
    os.makedirs(os.path.join(OUT, "bare"), exist_ok=True)
    sets = []
    for file in ("touch_helmet.png", "touch_bare.png"):
        sheet = Image.open(os.path.join(ROOT, "art", file)).convert("RGBA")
        sets.append({name: smooth(sheet.crop(box), 320) for name, box in zip(NAMES, boxes(sheet)) if name != "analog_bg"})
        if file == "touch_helmet.png":      # the ring of the stick, with its arrows: stays as drawn
            ring = smooth(sheet.crop(boxes(sheet)[NAMES.index("analog_bg")]), 480)
            ring.save(os.path.join(OUT, "touch_analog_bg.png"), optimize=True)
    helmet = centred(sets[0])
    bare = centred(dict(sets[1]))
    for images, out, names in ((helmet, OUT, list(helmet)), (bare, os.path.join(OUT, "bare"), SOLDIERS)):
        for name in names:
            images[name].save(os.path.join(out, "touch_%s.png" % name), optimize=True)
        print("%d buttons written to %s" % (len(names), out))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Cuts the on-screen touch buttons out of the two sheets in art/ (4 x 5 round buttons, transparent background),
and puts every picture in the exact middle of its circle.

usage: make_touch_icons.py            (from anywhere; needs Pillow and numpy)

art/touch_helmet.png -> assets/touch/        (every button; the soldiers wear a helmet)
art/touch_bare.png   -> assets/touch/bare/   (only the soldier buttons, without a helmet)
The game shows the bare ones while the player has no armor.

art/touch_bullet.jpg and art/touch_hand.jpg (one button each, on black) give the pictures of fire and use.
The sheet's crosshair becomes the scope button, shown instead of weap_alt while the weapon has a scope.
"""
import os
import warnings
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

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


def plain(disc):
    """The disc with its inside redrawn as a smooth shade: the sheet's shadows must not show under a new picture."""
    size = disc.shape[0]
    y, x = (np.indices((size, size)) - size / 2 + .5) / size
    radius = np.hypot(x, y)
    terms = np.stack([x ** i * y ** j for i in range(7) for j in range(7 - i)], axis=-1)
    inner = radius < .43
    out = disc.copy()
    blend = np.clip((.43 - radius) / .03, 0, 1)
    for c in range(3):
        use = inner.copy()
        for _ in range(4):          # fit, drop what is off (the shadows), fit again
            fit = np.linalg.lstsq(terms[use], disc[..., c][use], rcond=None)[0]
            smooth_shade = terms @ fit
            use = inner & (np.abs(disc[..., c] - smooth_shade) < 4)
        out[..., c] = disc[..., c] * (1 - blend) + smooth_shade * blend
    return out


def single(file, disc):
    """The picture of a one-button image, laid in the middle of the sheets' disc, so every button looks alike."""
    image = Image.open(os.path.join(ROOT, "art", file)).convert("RGB")
    box = image.convert("L").point(lambda v: 255 if v > 20 else 0).getbbox()      # the disc on black
    size = disc.shape[0]
    button = image.crop(box).resize((size, size), Image.LANCZOS)
    inside = Image.new("L", (size, size), 0)
    ImageDraw.Draw(inside).ellipse((size * .11, size * .11, size * .89, size * .89), fill=255)
    bright = ImageChops.darker(button.convert("L").point(lambda v: 255 if v > 100 else 0), inside)
    left, top, right, bottom = bright.getbbox()
    near = np.asarray(bright.filter(ImageFilter.MaxFilter(5))) > 0
    light = np.asarray(button.convert("L"), dtype=np.float32)
    alpha = np.where(near, np.clip((light - 45) / 80, 0, 1), 0)
    shift = (round((size - top - bottom) / 2), round((size - left - right) / 2))
    alpha = np.roll(alpha, shift, axis=(0, 1))[..., None]
    moved = np.roll(np.asarray(button, dtype=np.float32), shift, axis=(0, 1))
    done = disc.copy()
    done[..., :3] = disc[..., :3] * (1 - alpha) + moved * alpha
    return Image.fromarray(np.clip(done, 0, 255).astype(np.uint8), "RGBA")


def word(text, disc, scale=4):
    """A button with a word on the same disc, in the launcher's font and the pictures' light shade."""
    size = disc.shape[0]
    font = ImageFont.truetype(os.path.join(ROOT, "rust", "launcher", "ui", "fonts", "Inter-Bold.otf"), int(size / scale))
    letters = Image.new("L", (size, size), 0)
    ImageDraw.Draw(letters).text((size / 2, size / 2), text, font=font, fill=255, anchor="mm")
    alpha = np.asarray(letters, dtype=np.float32)[..., None] / 255
    shade = np.linspace(245, 185, size)[:, None, None] * np.array([0.97, 1.0, 1.02])
    done = disc.copy()
    done[..., :3] = disc[..., :3] * (1 - alpha) + shade * alpha
    return Image.fromarray(np.clip(done, 0, 255).astype(np.uint8), "RGBA")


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
    return out, disc


def main():
    os.makedirs(os.path.join(OUT, "bare"), exist_ok=True)
    sets = []
    for file in ("touch_helmet.png", "touch_bare.png"):
        sheet = Image.open(os.path.join(ROOT, "art", file)).convert("RGBA")
        sets.append({name: smooth(sheet.crop(box), 320) for name, box in zip(NAMES, boxes(sheet)) if name != "analog_bg"})
        if file == "touch_helmet.png":      # the ring of the stick, with its arrows: stays as drawn
            ring = smooth(sheet.crop(boxes(sheet)[NAMES.index("analog_bg")]), 480)
            ring.save(os.path.join(OUT, "touch_analog_bg.png"), optimize=True)
    helmet, disc = centred(sets[0])
    bare, _ = centred(dict(sets[1]))
    helmet["scope"] = helmet["shoot"]
    disc = plain(disc)
    helmet["shoot"] = single("touch_bullet.jpg", disc)
    helmet["use"] = single("touch_hand.jpg", disc)
    helmet["skip"] = word("SKIP", disc)
    helmet["cancel"] = word("CANCEL", disc, 5.6)
    for images, out, names in ((helmet, OUT, list(helmet)), (bare, os.path.join(OUT, "bare"), SOLDIERS)):
        for name in names:
            images[name].save(os.path.join(out, "touch_%s.png" % name), optimize=True)
        print("%d buttons written to %s" % (len(names), out))


if __name__ == "__main__":
    main()

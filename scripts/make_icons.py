#!/usr/bin/env python3
"""Generate every app image from art/logo.jpg (run from the repository root).

  * adaptive launcher icon: blurred, darkened copy of the logo as background, the whole logo as a rounded
    tile inside the safe zone as foreground
  * legacy launcher icons (mipmap-*)
  * the logo shown in the app header (res/drawable-nodpi/game_icon.png)
  * docs/icon.png and docs/logo.jpg for the README

The three game icons (game_icon_sp/mp/coop.png) are separate artwork and are not touched.
"""
import os
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter

RES = "android/app/src/main/res"
art = Image.open("art/logo.jpg").convert("RGB")          # 1024 x 1024
os.makedirs(f"{RES}/drawable-nodpi", exist_ok=True)


def rounded(img, size, radius_div=5):
    """img resized to size x size with rounded corners (antialiased)."""
    tile = img.resize((size, size), Image.LANCZOS).convert("RGBA")
    mask = Image.new("L", (size * 4, size * 4), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, size * 4 - 1, size * 4 - 1), radius=size * 4 // radius_div, fill=255)
    tile.putalpha(mask.resize((size, size), Image.LANCZOS))
    return tile


# adaptive icon, 108 dp at xxxhdpi = 432 px
LAYER = 432
bg = art.resize((LAYER, LAYER), Image.LANCZOS).filter(ImageFilter.GaussianBlur(10))
bg = ImageEnhance.Brightness(bg).enhance(0.55).convert("RGBA")
fg = Image.new("RGBA", (LAYER, LAYER), (0, 0, 0, 0))
TILE = 288
fg.paste(rounded(art, TILE, 6), ((LAYER - TILE) // 2, (LAYER - TILE) // 2), rounded(art, TILE, 6))
bg.save(f"{RES}/drawable-nodpi/ic_launcher_bg.png", optimize=True)
fg.save(f"{RES}/drawable-nodpi/ic_launcher_fg.png", optimize=True)

# legacy launcher icons
for folder, px in (("mdpi", 48), ("hdpi", 72), ("xhdpi", 96), ("xxhdpi", 144), ("xxxhdpi", 192)):
    os.makedirs(f"{RES}/mipmap-{folder}", exist_ok=True)
    rounded(art, px, 5).save(f"{RES}/mipmap-{folder}/ic_launcher.png", optimize=True)

# app header logo and README images
art.resize((256, 256), Image.LANCZOS).save(f"{RES}/drawable-nodpi/game_icon.png", optimize=True)
os.makedirs("docs", exist_ok=True)
rounded(art, 192, 5).save("docs/icon.png", optimize=True)
art.resize((640, 640), Image.LANCZOS).save("docs/logo.jpg", quality=88, optimize=True)
print("icons written")

#!/usr/bin/env python3
"""Generate every app image from art/logo.jpg (run from the repository root).

  * launcher icons: the square picture with sharp edges (also linux/art/app_icon.png for the computers)
  * the logo shown in the app header (res/drawable-nodpi/game_icon.png)
  * docs/icon.png for the README

The three game icons (game_icon_sp/mp/coop.png) are separate artwork and are not touched.
"""
import os
from PIL import Image

RES = "android/app/src/main/res"
art = Image.open("art/logo.jpg").convert("RGB")          # 1024 x 1024
os.makedirs(f"{RES}/drawable-nodpi", exist_ok=True)


# adaptive icon, 108 dp at xxxhdpi = 432 px. The picture fills the whole layer, mirrored outwards at the sides, so the
# launcher can cut it to any shape without showing a second frame inside it.
import numpy as np
LAYER, ART = 432, 344
inner = np.asarray(art.resize((ART, ART), Image.LANCZOS))
edge = (LAYER - ART) // 2
Image.fromarray(np.pad(inner, ((edge, edge), (edge, edge), (0, 0)), mode="reflect")).save(
    f"{RES}/drawable-nodpi/ic_launcher_bg.png", optimize=True)
Image.new("RGBA", (LAYER, LAYER), (0, 0, 0, 0)).save(f"{RES}/drawable-nodpi/ic_launcher_fg.png", optimize=True)

# legacy launcher icons: square with sharp edges
for folder, px in (("mdpi", 48), ("hdpi", 72), ("xhdpi", 96), ("xxhdpi", 144), ("xxxhdpi", 192)):
    os.makedirs(f"{RES}/mipmap-{folder}", exist_ok=True)
    art.resize((px, px), Image.LANCZOS).save(f"{RES}/mipmap-{folder}/ic_launcher.png", optimize=True)

# the computers use the same square picture
art.resize((256, 256), Image.LANCZOS).save("linux/art/app_icon.png", optimize=True)

# app header logo and README images
art.resize((256, 256), Image.LANCZOS).save(f"{RES}/drawable-nodpi/game_icon.png", optimize=True)
os.makedirs("docs", exist_ok=True)
art.resize((192, 192), Image.LANCZOS).save("docs/icon.png", optimize=True)
print("icons written")

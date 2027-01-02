#!/usr/bin/env python3
"""
Builds libCheatMenu.so with the NDK settings of SA:COOP's own build. Copied into the upstream checkout as cheatm/:

    python cheatm/build.py
"""
import concurrent.futures as futures
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import build  # noqa: E402

SHARED = ["src/android/shared/platform/elf/Elf.cpp", "src/android/shared/game/Game.cpp",
          "src/android/shared/game/Script.cpp", "src/android/shared/ui/Ui.cpp", "src/android/shared/ui/font/Font.cpp",
          "src/android/shared/ui/widgets/Widgets.cpp", "src/common/lib/log/Log.cpp", "src/common/lib/util/Util.cpp",
          "src/common/lib/i18n/I18n.cpp"]

FONTS = Path(os.environ.get("CHEATM_FONTS", ROOT / "grinch/resource/common/fonts")).resolve()
for font in ("text.ttf", "title.ttf"):
    if not (FONTS / font).is_file():
        sys.exit(f"{font} not found in {FONTS}: set CHEATM_FONTS to Cheat-Menu's resource/common/fonts")

TARGET = {
    "out": "libCheatMenu.so",
    "sources": SHARED + build.glob("cheatm/src", "**/*.cpp") + build.glob("cheatm/imgui", "*.cpp"),
    "includes": ["src", "src/android", "cheatm/src", "cheatm/imgui", "third_party/aml"],
    "defines": ["-DCOOP_ANDROID", f'-DCHEATM_DATA="{(ROOT / "cheatm" / "data").as_posix()}"',
                f'-DCHEATM_FONTS="{FONTS.as_posix()}"'],
    "libs": ["-llog", "-ldl", "-lm"],
    "ldflags": ["-static-libstdc++", "-Wl,--exclude-libs,ALL", "-Wl,--no-undefined"],
}

with futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:
    ok = build.build_target("cheatm", TARGET, False, pool)
print("BUILD OK" if ok else "BUILD FAILED")
sys.exit(0 if ok else 1)

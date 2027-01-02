#!/usr/bin/env python3
"""Builds libControls.so: java/ into classes.dex, then the library with the dex inside. Needs ANDROID_HOME and ANDROID_NDK."""
import os
import platform
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
OUT = ROOT / "build"
NDK = Path(os.environ["ANDROID_NDK"])
SDK = Path(os.environ["ANDROID_HOME"])
HOST = {"Linux": "linux-x86_64", "Windows": "windows-x86_64", "Darwin": "darwin-x86_64"}[platform.system()]


def run(*cmd):
    print(" ".join(map(str, cmd)), flush=True)
    subprocess.run([str(c) for c in cmd], check=True)


def newest(folder, name):
    found = sorted(folder.glob(f"*/{name}"), key=lambda p: [int(x) for x in p.parent.name.replace("android-", "").split(".") if x.isdigit()])
    if not found:
        sys.exit(f"{name} not found under {folder}")
    return found[-1]


(OUT / "classes").mkdir(parents=True, exist_ok=True)
android = newest(SDK / "platforms", "android.jar")
d8 = newest(SDK / "build-tools", "d8.bat" if HOST.startswith("windows") else "d8")
run("javac", "--release", "8", "-classpath", android, "-d", OUT / "classes", *ROOT.glob("java/**/*.java"))
run(d8, "--min-api", "26", "--lib", android, "--output", OUT, *(OUT / "classes").rglob("*.class"))

FONTS = Path(os.environ.get("SA_FONTS", ROOT.parent / "upstream/src/android-launcher/assets/fonts")).resolve()
for font in ("sa-gothic.ttf", "sa-menu.ttf", "sa-text.ttf"):
    if not (FONTS / font).is_file():
        sys.exit(f"{font} not found in {FONTS}: set SA_FONTS to the SA:COOP launcher's assets/fonts")

clang = NDK / "toolchains/llvm/prebuilt" / HOST / "bin" / ("clang++.exe" if HOST.startswith("windows") else "clang++")
run(clang, "--target=aarch64-linux-android28", "-std=c++20", "-O2", "-fPIC", "-shared", "-fvisibility=hidden",
    "-Wall", "-I", ROOT / "third_party/aml", f'-DHID_DEX="{(OUT / "classes.dex").as_posix()}"', ROOT / "src/Main.cpp", ROOT / "src/Keys.cpp",
    f'-DFONT_DIR="{FONTS.as_posix()}"', "-static-libstdc++", "-Wl,--no-undefined", "-Wl,-z,max-page-size=16384", "-s", "-llog", "-ldl", "-o", OUT / "libControls.so")
print("BUILD OK")

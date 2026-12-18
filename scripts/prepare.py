#!/usr/bin/env python3
"""Apply WolfCore Engine to a checkout of rtcwcoop.

usage: prepare.py <rtcwcoop-dir> <touch-dir> [<iortcw-dir>]

  <iortcw-dir> (optional): checkout of iortcw/iortcw; adds the single player and multiplayer engines

  * generates one CMake source list per engine (sources_coop / sources_sp / sources_mp.cmake) from its Makefile
  * applies the Android patches to every engine (scripts/patch_engine.py)
  * copies the SDL Java glue from <rtcwcoop-dir>/3rdparty/SDL
  * packs media/sp_pak_coop1 into the APK assets as sp_pak_coop1.pk3
"""
import os, shutil, subprocess, sys, zipfile

engine, touch = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
iortcw = os.path.abspath(sys.argv[3]) if len(sys.argv) > 3 else None
main = os.path.join(touch, "android/app/src/main")

# 1. source lists (one CMake file per engine) + the patches every engine gets
engines = [("COOP", engine, "coopmain", "coop")]
if iortcw:
    engines += [("SP", os.path.join(iortcw, "SP"), "main", "sp"), ("MP", os.path.join(iortcw, "MP"), "main", "mp")]
for pfx, root, mod, name in engines:
    subprocess.run([sys.executable, "-I", os.path.join(touch, "scripts/gen_sources.py"),
                    root, os.path.join(main, f"cpp/sources_{name}.cmake"), pfx, mod], check=True)
    subprocess.run([sys.executable, "-I", os.path.join(touch, "scripts/patch_engine.py"), root], check=True)

# 2. SDL Java glue
sdl_java = os.path.join(engine, "3rdparty/SDL/android-project/app/src/main/java/org/libsdl/app")
if not os.path.isdir(sdl_java):
    sys.exit(f"SDL Java sources not found: {sdl_java}")
dst = os.path.join(main, "java/org/libsdl/app")
shutil.rmtree(dst, ignore_errors=True)
shutil.copytree(sdl_java, dst)


# 4. rtcwcoop bug: weapon fire sound + brass only play in the GT_COOP_CLASSES game type,
#    so in normal coop the guns are silent. Play them in every game type.
cgw = os.path.join(engine, "code/cgame/cg_weapons.c")
src = open(cgw).read()
old = "if ( !( cent->currentState.eFlags & EF_ZOOMING ) && cg_gameType.integer == GT_COOP_CLASSES ) {"
if old not in src:
    sys.exit("cg_weapons.c patch point not found")
open(cgw, "w").write(src.replace(old, "if ( !( cent->currentState.eFlags & EF_ZOOMING ) ) {", 1))

# 7. the coop mod data (sp_pak_coop1.pk3) is built from the same checkout as the engine, so the
#    menus always match the ui code, and is bundled in the app (the app installs it into coopmain).
import zipfile
pk3_src = os.path.join(engine, "media/sp_pak_coop1")
if not os.path.isdir(pk3_src):
    sys.exit("media/sp_pak_coop1 not found")
pk3_dir = os.path.join(main, "assets/coop")
os.makedirs(pk3_dir, exist_ok=True)
with zipfile.ZipFile(os.path.join(pk3_dir, "sp_pak_coop1.pk3"), "w", zipfile.ZIP_DEFLATED) as z:
    for dp, dn, fn in os.walk(pk3_src):
        dn[:] = [d for d in dn if ".svn" not in d and d != ".git"]
        for f in sorted(fn):
            full = os.path.join(dp, f)
            z.write(full, os.path.relpath(full, pk3_src).replace(os.sep, "/"))

# (5, 6, 8, 9: quit, touch menu cursor, crash report, stale pid -> scripts/patch_engine.py, run above)
# (the coop mod pk3 files are NOT bundled: the user puts bin.pk3 and sp_pak_coop1.pk3 in .RTCW/coopmain)
print("WolfCore Engine applied")

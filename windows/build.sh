#!/usr/bin/env bash
# Build the three engines for Windows (64-bit) with mingw-w64 and assemble the folder that is shipped as a zip.
#
# usage: build.sh <rtcwcoop-dir> <iortcw-dir> <out-dir> <version>
#
# Needs: gcc-mingw-w64-x86-64, g++-mingw-w64-x86-64, binutils-mingw-w64-x86-64, make, zip, python3.
# SDL2 and OpenAL come with the engine sources (code/libs/win64).
set -euo pipefail

COOP="$(cd "$1" && pwd)"; IORTCW="$(cd "$2" && pwd)"; VERSION="$4"
mkdir -p "$3"; OUT="$(cd "$3" && pwd)"
HERE="$(cd "$(dirname "$0")" && pwd)"
JOBS="$(nproc)"
CROSS=x86_64-w64-mingw32

# Layout (like the Linux zip): only WolfCore-Engine.exe sits in the root, the engines are hidden in bin\.
#   WolfCore-Engine.exe   the way in (launcher window, or a game directly)
#   main\ coopmain\       game folders (the game libraries are put in them, the player adds the .pk3 files)
#   bin\                  the three engines, their renderers, SDL2 and OpenAL, wolfcore.bat, a backup of the game libraries
#   platform\             the launcher window and its pictures
find "$OUT" -mindepth 1 -delete
mkdir -p "$OUT/main" "$OUT/coopmain" "$OUT/bin/backup/main" "$OUT/bin/backup/coopmain" "$OUT/platform/art"

# rtcwcoop: the weapon fire sound and the brass only play in GT_COOP_CLASSES (same fix as on Android and Linux)
python3 - "$COOP/code/cgame/cg_weapons.c" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
old = "if ( !( cent->currentState.eFlags & EF_ZOOMING ) && cg_gameType.integer == GT_COOP_CLASSES ) {"
if old not in s:
    sys.exit("cg_weapons.c patch point not found")
open(p, "w").write(s.replace(old, "if ( !( cent->currentState.eFlags & EF_ZOOMING ) ) {", 1))
PY

# $1 = source dir, $2 = game folder name ("main" or "coopmain"), $3 = "bridge" to add the launcher bridge
build_engine() {
  local dir="$1" base="$2"
  local opts=(PLATFORM=mingw32 ARCH=x86_64 BUILD_CLIENT=1 BUILD_SERVER=0 BUILD_GAME_SO=1 BUILD_GAME_QVM=0 BUILD_BASEGAME=1
              BUILD_STANDALONE=0 BUILD_RENDERER_REND2=0 USE_RENDERER_DLOPEN=1 USE_OPENAL=1 USE_OPENAL_DLOPEN=1 USE_CURL=0
              USE_INTERNAL_LIBS=1)
  # the launcher bridge (Servers button over the game): added to the multiplayer and co-op engines only; if it is
  # skipped or the build fails with it, the engine is built again without it
  local bridge=0
  if [ "${3:-}" = bridge ] && python3 "$HERE/../scripts/wolfcore_bridge.py" "$dir/code/qcommon/common.c" "$dir/code/client"; then bridge=1; fi
  # -w hides the warnings of the engine sources (old code, nothing to fix here); if that ever fails, build normally
  compile() { LDFLAGS="-static-libgcc" make -C "$dir" -j"$JOBS" release "${opts[@]}" CC="$CROSS-gcc -w" CXX="$CROSS-g++ -w" \
      || LDFLAGS="-static-libgcc" make -C "$dir" -j"$JOBS" release "${opts[@]}"; }
  if ! compile; then
    [ "$bridge" = 1 ] || exit 1
    echo "::warning::build failed with the launcher bridge, building without it"
    mv "$dir/code/qcommon/common.c.orig" "$dir/code/qcommon/common.c"; touch "$dir/code/qcommon/common.c"
    compile
  fi
  local br
  br="$(ls -d "$dir"/build/release-mingw32-* | head -1)"
  find "$br" -maxdepth 1 -type f \( -name '*.exe' -o -name 'renderer_*.dll' \) -exec cp {} "$OUT/bin/" \;
  find "$br/$base" -maxdepth 1 -type f -name '*.dll' -exec cp {} "$OUT/$base/" \; -exec cp {} "$OUT/bin/backup/$base/" \;
}

build_engine "$IORTCW/SP" main
build_engine "$IORTCW/MP" main bridge
build_engine "$COOP" coopmain bridge

( cd "$COOP/media/sp_pak_coop1" && zip -qur "$OUT/coopmain/sp_pak_coop1.pk3" ./ -x "*.svn*" -x "*.git*" )
cp "$OUT/coopmain/sp_pak_coop1.pk3" "$OUT/bin/backup/coopmain/"

# SDL2 and OpenAL (shipped with the engine sources), next to the engines
cp "$COOP/code/libs/win64/SDL264.dll" "$COOP/code/libs/win64/OpenAL64.dll" "$OUT/bin/"

# WolfCore-Engine.exe: a tiny program that opens the launcher window; if it cannot be built, a .bat does the same
WORK="$(mktemp -d)"
cp "$HERE/launcher.c" "$HERE/launcher.rc" "$HERE/WolfCore-Engine.ico" "$WORK/"
if ( cd "$WORK" \
     && { "$CROSS-windres" launcher.rc -O coff -o icon.o || rm -f icon.o; } \
     && "$CROSS-gcc" -O2 -s -mwindows -static -o WolfCore-Engine.exe launcher.c $( [ -f icon.o ] && echo icon.o ) ); then
  cp "$WORK/WolfCore-Engine.exe" "$OUT/WolfCore-Engine.exe"
else
  echo "::warning::WolfCore-Engine.exe could not be built, shipping WolfCore-Engine.bat instead"
  printf '@echo off\r\ncall "%%~dp0bin\\wolfcore.bat" %%*\r\n' > "$OUT/WolfCore-Engine.bat"
fi
rm -rf "$WORK"

install -m 0644 "$HERE/wolfcore.bat" "$OUT/bin/wolfcore.bat"
install -m 0644 "$HERE/README.txt" "$OUT/README.txt"
install -m 0644 "$HERE/../LICENSE" "$OUT/LICENSE"
install -m 0644 "$HERE/launcher.ps1" "$OUT/platform/launcher.ps1"
install -m 0644 "$HERE/../docs/icon.png" "$OUT/platform/icon.png"
cp "$HERE"/../linux/art/*.png "$OUT/platform/art/"
echo "$VERSION" > "$OUT/platform/VERSION"
echo "Put your RTCW game files here (pak0.pk3, sp_pak1.pk3 ... mp_pak0.pk3 ...)." > "$OUT/main/PUT_YOUR_GAME_FILES_HERE.txt"
find "$OUT" -maxdepth 2 | sort

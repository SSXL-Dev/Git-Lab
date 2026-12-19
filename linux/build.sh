#!/usr/bin/env bash
# Build the three engines for Linux and assemble the folder that is shipped as a zip.
#
# usage: build.sh <rtcwcoop-dir> <iortcw-dir> <out-dir> <version>
#
# Needs: gcc, make, zip, libsdl2-dev, libopenal-dev, libgl-dev (the other libraries are built from the engine sources).
set -euo pipefail

COOP="$(cd "$1" && pwd)"; IORTCW="$(cd "$2" && pwd)"; VERSION="$4"
mkdir -p "$3"; OUT="$(cd "$3" && pwd)"   # absolute: the pk3 step changes directory
HERE="$(cd "$(dirname "$0")" && pwd)"
JOBS="$(nproc)"

# Layout (like the official iortcw / rtcwcoop packages and Source games): the engines sit next to the game folders.
#   main/ coopmain/   game folders (the game libraries are put in them, the player adds the .pk3 files)
#   bin/              SDL2 / OpenAL fallback libraries, the shortcut script, a backup of the game libraries
#   platform/         the launcher window and its pictures
find "$OUT" -mindepth 1 -delete
mkdir -p "$OUT/main" "$OUT/coopmain" "$OUT/bin/sdl2" "$OUT/bin/openal" "$OUT/bin/backup/main" "$OUT/bin/backup/coopmain" "$OUT/platform/art"

# rtcwcoop bug (the same fix as in the Android build): the weapon fire sound and the brass only play in the
# GT_COOP_CLASSES game type, so in normal co-op the guns are silent. Play them in every game type.
python3 - "$COOP/code/cgame/cg_weapons.c" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
old = "if ( !( cent->currentState.eFlags & EF_ZOOMING ) && cg_gameType.integer == GT_COOP_CLASSES ) {"
if old not in s:
    sys.exit("cg_weapons.c patch point not found")
open(p, "w").write(s.replace(old, "if ( !( cent->currentState.eFlags & EF_ZOOMING ) ) {", 1))
PY

# $1 = source dir, $2 = game folder name ("main" or "coopmain")
build_engine() {
  local dir="$1" base="$2"
  make -C "$dir" -j"$JOBS" release \
    BUILD_CLIENT=1 BUILD_SERVER=0 BUILD_GAME_SO=1 BUILD_GAME_QVM=0 BUILD_BASEGAME=1 BUILD_STANDALONE=0 \
    BUILD_RENDERER_REND2=0 USE_RENDERER_DLOPEN=1 USE_OPENAL=1 USE_INTERNAL_LIBS=1
  local br
  br="$(ls -d "$dir"/build/release-linux-* | head -1)"
  # the client and the renderer library go next to the launcher
  find "$br" -maxdepth 1 -type f \( -name 'iowolf*' -o -name 'rtcwcoop*' -o -name 'renderer_*.so' \) \
    ! -name '*.o' ! -name '*.d' -exec cp {} "$OUT/" \;
  # the game libraries go into the game folder, with a backup copy (see wolfcore)
  find "$br/$base" -maxdepth 1 -type f -name '*.so' -exec cp {} "$OUT/$base/" \; -exec cp {} "$OUT/bin/backup/$base/" \;
}

build_engine "$IORTCW/SP" main
build_engine "$IORTCW/MP" main
build_engine "$COOP" coopmain

# co-op mod data, built from the same checkout as the engine (as create_pk3.sh does)
( cd "$COOP/media/sp_pak_coop1" && zip -qur "$OUT/coopmain/sp_pak_coop1.pk3" ./ -x "*.svn*" -x "*.git*" )

# runtime libraries the app falls back to when the system has none (copied from the build machine)
for lib in libSDL2-2.0.so.0; do cp -L "$(ldconfig -p | awk -v l="$lib" '$1==l && /x86-64/ {print $NF; exit}')" "$OUT/bin/sdl2/"; done
for lib in libopenal.so.1; do cp -L "$(ldconfig -p | awk -v l="$lib" '$1==l && /x86-64/ {print $NF; exit}')" "$OUT/bin/openal/"; done

# launchers, launcher window, text
install -m 0755 "$HERE/wolfcore" "$OUT/wolfcore"
install -m 0755 "$HERE/wolfcore.sh" "$OUT/wolfcore.sh"
install -m 0644 "$HERE/README.txt" "$OUT/README.txt"
install -m 0644 "$HERE/../LICENSE" "$OUT/LICENSE"
install -m 0755 "$HERE/install-shortcut.sh" "$OUT/bin/install-shortcut.sh"
install -m 0755 "$HERE/launcher.py" "$OUT/platform/launcher.py"
install -m 0644 "$HERE/../docs/icon.png" "$OUT/platform/icon.png"
cp "$HERE"/art/*.png "$OUT/platform/art/"
echo "$VERSION" > "$OUT/platform/VERSION"
echo "Put your RTCW game files here (pak0.pk3, sp_pak1.pk3 ... mp_pak0.pk3 ...)." > "$OUT/main/PUT_YOUR_GAME_FILES_HERE.txt"
find "$OUT" -maxdepth 2 | sort

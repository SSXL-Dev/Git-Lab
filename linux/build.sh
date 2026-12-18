#!/usr/bin/env bash
# Build the three engines for Linux and assemble the folder that is shipped as a zip.
#
# usage: build.sh <rtcwcoop-dir> <iortcw-dir> <out-dir> <version>
#
# Needs: gcc, make, zip, libsdl2-dev, libopenal-dev, libgl-dev (the other libraries are built from the engine sources).
set -euo pipefail

COOP="$(cd "$1" && pwd)"; IORTCW="$(cd "$2" && pwd)"; OUT="$3"; VERSION="$4"
HERE="$(cd "$(dirname "$0")" && pwd)"
JOBS="$(nproc)"

rm -rf "$OUT"; mkdir -p "$OUT/gamelibs/main" "$OUT/gamelibs/coopmain" "$OUT/libs/sdl2" "$OUT/libs/openal"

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
  # the game libraries are copied into the game folder at start (see wolfcore.sh)
  find "$br/$base" -maxdepth 1 -type f -name '*.so' -exec cp {} "$OUT/gamelibs/$base/" \;
}

build_engine "$IORTCW/SP" main
build_engine "$IORTCW/MP" main
build_engine "$COOP" coopmain

# co-op mod data, built from the same checkout as the engine (as create_pk3.sh does)
( cd "$COOP/media/sp_pak_coop1" && zip -qur "$OUT/gamelibs/coopmain/sp_pak_coop1.pk3" ./ -x "*.svn*" -x "*.git*" )

# runtime libraries the app falls back to when the system has none (copied from the build machine)
for lib in libSDL2-2.0.so.0; do cp -L "$(ldconfig -p | awk -v l="$lib" '$1==l && /x86-64/ {print $NF; exit}')" "$OUT/libs/sdl2/"; done
for lib in libopenal.so.1; do cp -L "$(ldconfig -p | awk -v l="$lib" '$1==l && /x86-64/ {print $NF; exit}')" "$OUT/libs/openal/"; done

# launcher, scripts, text
install -m 0755 "$HERE/wolfcore.sh" "$OUT/wolfcore.sh"
install -m 0755 "$HERE/launcher.py" "$OUT/launcher.py"
install -m 0755 "$HERE/install-shortcut.sh" "$OUT/install-shortcut.sh"
install -m 0644 "$HERE/README.txt" "$OUT/README.txt"
install -m 0644 "$HERE/../docs/icon.png" "$OUT/icon.png"
install -m 0644 "$HERE/../LICENSE" "$OUT/LICENSE"
echo "$VERSION" > "$OUT/VERSION"
mkdir -p "$OUT/main"
echo "Put your RTCW game files here (pak0.pk3, sp_pak1.pk3 ... mp_pak0.pk3 ...)." > "$OUT/main/PUT_YOUR_GAME_FILES_HERE.txt"
ls -la "$OUT" "$OUT/gamelibs/main" "$OUT/gamelibs/coopmain"

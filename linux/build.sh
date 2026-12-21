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

# Layout (like Source games): only the two launchers sit in the root, the engines are hidden in bin/.
#   WolfCore-Engine, WolfCore-Engine.sh   the way in (launcher window, or a game directly)
#   main/ coopmain/   game folders (the game libraries are put in them, the player adds the .pk3 files)
#   bin/              the three engines and their renderers, SDL2 / OpenAL fallbacks, the shortcut script, a backup of the game libraries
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

# $1 = source dir, $2 = game folder name ("main" or "coopmain"), $3 = "bridge" to add the launcher bridge
build_engine() {
  local dir="$1" base="$2"
  local opts=(BUILD_CLIENT=1 BUILD_SERVER=0 BUILD_GAME_SO=1 BUILD_GAME_QVM=0 BUILD_BASEGAME=1 BUILD_STANDALONE=0
              BUILD_RENDERER_REND2=0 USE_RENDERER_DLOPEN=1 USE_OPENAL=1 USE_INTERNAL_LIBS=1)
  # the launcher bridge (Servers button over the game): added to the multiplayer and co-op engines only; if it is
  # skipped or the build fails with it, the engine is built again without it
  local bridge=0
  if [ "${3:-}" = bridge ] && python3 "$HERE/../scripts/wolfcore_bridge.py" "$dir/code/qcommon/common.c" "$dir/code/client"; then bridge=1; fi
  # -w hides the warnings of the engine sources (old code, nothing to fix here); if that ever fails, build normally
  compile() { make -C "$dir" -j"$JOBS" release "${opts[@]}" CC="gcc -w" CXX="g++ -w" \
      || make -C "$dir" -j"$JOBS" release "${opts[@]}"; }
  if ! compile; then
    [ "$bridge" = 1 ] || exit 1
    echo "::warning::build failed with the launcher bridge, building without it"
    mv "$dir/code/qcommon/common.c.orig" "$dir/code/qcommon/common.c"; touch "$dir/code/qcommon/common.c"
    compile
  fi
  local br
  br="$(ls -d "$dir"/build/release-linux-* | head -1)"
  # the client and the renderer library go into bin/
  find "$br" -maxdepth 1 -type f \( -name 'iowolf*' -o -name 'rtcwcoop*' -o -name 'renderer_*.so' \) \
    ! -name '*.o' ! -name '*.d' -exec cp {} "$OUT/bin/" \;
  # the game libraries go into the game folder, with a backup copy (see WolfCore-Engine)
  find "$br/$base" -maxdepth 1 -type f -name '*.so' -exec cp {} "$OUT/$base/" \; -exec cp {} "$OUT/bin/backup/$base/" \;
}

build_engine "$IORTCW/SP" main
build_engine "$IORTCW/MP" main bridge
build_engine "$COOP" coopmain bridge

# co-op mod data, built from the same checkout as the engine (as create_pk3.sh does)
( cd "$COOP/media/sp_pak_coop1" && zip -qur "$OUT/coopmain/sp_pak_coop1.pk3" ./ -x "*.svn*" -x "*.git*" )

# runtime libraries the app falls back to when the system has none (copied from the build machine)
for lib in libSDL2-2.0.so.0; do cp -L "$(ldconfig -p | awk -v l="$lib" '$1==l && /x86-64/ {print $NF; exit}')" "$OUT/bin/sdl2/"; done
for lib in libopenal.so.1; do cp -L "$(ldconfig -p | awk -v l="$lib" '$1==l && /x86-64/ {print $NF; exit}')" "$OUT/bin/openal/"; done

# launchers, launcher window, text
install -m 0755 "$HERE/WolfCore-Engine" "$OUT/WolfCore-Engine"
install -m 0755 "$HERE/WolfCore-Engine.sh" "$OUT/WolfCore-Engine.sh"
install -m 0644 "$HERE/README.txt" "$OUT/README.txt"
install -m 0644 "$HERE/../LICENSE" "$OUT/LICENSE"
install -m 0755 "$HERE/install-shortcut.sh" "$OUT/bin/install-shortcut.sh"
install -m 0755 "$HERE/launcher.py" "$OUT/platform/launcher.py"
install -m 0644 "$HERE/servers.py" "$OUT/platform/servers.py"
install -m 0644 "$HERE/../docs/icon.png" "$OUT/platform/icon.png"
cp "$HERE"/art/*.png "$OUT/platform/art/"
echo "$VERSION" > "$OUT/platform/VERSION"
echo "Put your RTCW game files here (pak0.pk3, sp_pak1.pk3 ... mp_pak0.pk3 ...)." > "$OUT/main/PUT_YOUR_GAME_FILES_HERE.txt"
find "$OUT" -maxdepth 2 | sort

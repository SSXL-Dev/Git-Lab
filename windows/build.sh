#!/usr/bin/env bash
# Build the three engines for Windows (64-bit) with mingw-w64 and assemble the folder that is shipped as a zip.
#
# usage: build.sh <rtcwcoop-dir> <iortcw-dir> <out-dir> <version>
#
# Needs: mingw-w64, make, zip, python3. SDL2 and OpenAL come with the engine sources (code/libs/win64).
set -euo pipefail

COOP="$(cd "$1" && pwd)"; IORTCW="$(cd "$2" && pwd)"; VERSION="$4"
mkdir -p "$3"; OUT="$(cd "$3" && pwd)"
HERE="$(cd "$(dirname "$0")" && pwd)"
JOBS="$(nproc)"

# same layout as the Linux zip: the engines sit next to the game folders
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

# $1 = source dir, $2 = game folder name ("main" or "coopmain")
build_engine() {
  local dir="$1" base="$2"
  LDFLAGS="-static-libgcc" make -C "$dir" -j"$JOBS" release \
    PLATFORM=mingw32 ARCH=x86_64 \
    BUILD_CLIENT=1 BUILD_SERVER=0 BUILD_GAME_SO=1 BUILD_GAME_QVM=0 BUILD_BASEGAME=1 BUILD_STANDALONE=0 \
    BUILD_RENDERER_REND2=0 USE_RENDERER_DLOPEN=1 USE_OPENAL=1 USE_OPENAL_DLOPEN=1 USE_CURL=0 USE_INTERNAL_LIBS=1
  local br
  br="$(ls -d "$dir"/build/release-mingw32-* | head -1)"
  find "$br" -maxdepth 1 -type f \( -name '*.exe' -o -name 'renderer_*.dll' \) -exec cp {} "$OUT/" \;
  find "$br/$base" -maxdepth 1 -type f -name '*.dll' -exec cp {} "$OUT/$base/" \; -exec cp {} "$OUT/bin/backup/$base/" \;
}

build_engine "$IORTCW/SP" main
build_engine "$IORTCW/MP" main
build_engine "$COOP" coopmain

( cd "$COOP/media/sp_pak_coop1" && zip -qur "$OUT/coopmain/sp_pak_coop1.pk3" ./ -x "*.svn*" -x "*.git*" )
cp "$OUT/coopmain/sp_pak_coop1.pk3" "$OUT/bin/backup/coopmain/"

# SDL2 and OpenAL (shipped with the engine sources)
cp "$COOP/code/libs/win64/SDL264.dll" "$COOP/code/libs/win64/OpenAL64.dll" "$OUT/"

install -m 0644 "$HERE/wolfcore.bat" "$OUT/wolfcore.bat"
install -m 0644 "$HERE/README.txt" "$OUT/README.txt"
install -m 0644 "$HERE/../LICENSE" "$OUT/LICENSE"
install -m 0644 "$HERE/launcher.ps1" "$OUT/platform/launcher.ps1"
install -m 0644 "$HERE/../docs/icon.png" "$OUT/platform/icon.png"
cp "$HERE"/../linux/art/*.png "$OUT/platform/art/"
echo "$VERSION" > "$OUT/platform/VERSION"
echo "Put your RTCW game files here (pak0.pk3, sp_pak1.pk3 ... mp_pak0.pk3 ...)." > "$OUT/main/PUT_YOUR_GAME_FILES_HERE.txt"
find "$OUT" -maxdepth 2 | sort

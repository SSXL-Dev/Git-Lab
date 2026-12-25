#!/usr/bin/env bash
# Build the three engines for Linux and assemble the folder that is shipped as a zip.
#
# usage: build.sh <rtcwcoop-dir> <iortcw-dir> <out-dir> <version>
#
# Needs: gcc, make, zip, libsdl2-dev, libopenal-dev, libgl-dev (the other libraries are built from the engine sources),
#        cargo, libfontconfig1-dev and libxkbcommon-dev for the launcher.
set -euo pipefail

COOP="$(cd "$1" && pwd)"; IORTCW="$(cd "$2" && pwd)"; VERSION="$4"
mkdir -p "$3"; OUT="$(cd "$3" && pwd)"   # absolute: the pk3 step changes directory
HERE="$(cd "$(dirname "$0")" && pwd)"
JOBS="$(nproc)"

# Layout of the zip (like Source games):
#   WolfCore-Engine      the launcher (Rust): a window, or "sp" | "mp" | "coop" to start a game directly
#   bin                  the three engines, their libraries, and one small file per game to start it from here
#   platform             README, LICENSE, VERSION
#   main coopmain        game folders (the game libraries are put in them, the player adds the .pk3 files)
find "$OUT" -mindepth 1 -delete
mkdir -p "$OUT/main" "$OUT/coopmain" "$OUT/bin/sdl2" "$OUT/bin/openal" "$OUT/platform"

# fixes every platform needs (game memory, co-op weapon sound)
for dir in "$IORTCW/SP" "$IORTCW/MP" "$COOP"; do python3 -I "$HERE/../scripts/fix_engine.py" "$dir"; done

# $1 = source dir, $2 = game folder name ("main" or "coopmain")
build_engine() {
  local dir="$1" base="$2"
  local opts=(BUILD_CLIENT=1 BUILD_SERVER=0 BUILD_GAME_SO=1 BUILD_GAME_QVM=0 BUILD_BASEGAME=1 BUILD_STANDALONE=0
              BUILD_RENDERER_REND2=0 USE_RENDERER_DLOPEN=1 USE_OPENAL=1 USE_INTERNAL_LIBS=1)
  # -w hides the warnings of the engine sources (old code, nothing to fix here); if that ever fails, build normally
  compile() { make -C "$dir" -j"$JOBS" release "${opts[@]}" CC="gcc -w" CXX="g++ -w" \
      || make -C "$dir" -j"$JOBS" release "${opts[@]}"; }
  compile
  local br
  br="$(ls -d "$dir"/build/release-linux-* | head -1)"
  # the client and the renderer library go into bin/
  find "$br" -maxdepth 1 -type f \( -name 'iowolf*' -o -name 'rtcwcoop*' -o -name 'renderer_*.so' \) \
    ! -name '*.o' ! -name '*.d' -exec cp {} "$OUT/bin/" \;
  # the game libraries go into the game folder
  find "$br/$base" -maxdepth 1 -type f -name '*.so' -exec cp {} "$OUT/$base/" \;
}

build_engine "$IORTCW/SP" main
build_engine "$IORTCW/MP" main
build_engine "$COOP" coopmain

# co-op mod data, built from the same checkout as the engine (as create_pk3.sh does)
( cd "$COOP/media/sp_pak_coop1" && zip -qur "$OUT/coopmain/sp_pak_coop1.pk3" ./ -x "*.svn*" -x "*.git*" )

# runtime libraries the app falls back to when the system has none (copied from the build machine)
for lib in libSDL2-2.0.so.0; do cp -L "$(ldconfig -p | awk -v l="$lib" '$1==l && /x86-64/ {print $NF; exit}')" "$OUT/bin/sdl2/"; done
for lib in libopenal.so.1; do cp -L "$(ldconfig -p | awk -v l="$lib" '$1==l && /x86-64/ {print $NF; exit}')" "$OUT/bin/openal/"; done

# the launcher, one file per game in bin/, and the text files
cargo build --release --locked --manifest-path "$HERE/../rust/launcher/Cargo.toml"
install -m 0755 "${CARGO_TARGET_DIR:-$HERE/../rust/launcher/target}/release/wolfcore-launcher" "$OUT/WolfCore-Engine"
for game in sp mp coop; do
  printf '#!/bin/sh\nexec "$(dirname "$(readlink -f "$0")")/../WolfCore-Engine" %s "$@"\n' "$game" > "$OUT/bin/$game.sh"
  chmod 0755 "$OUT/bin/$game.sh"
done
install -m 0644 "$HERE/README.txt" "$OUT/platform/README.txt"
install -m 0644 "$HERE/../LICENSE" "$OUT/platform/LICENSE"
echo "$VERSION" > "$OUT/platform/VERSION"
find "$OUT" -maxdepth 2 | sort

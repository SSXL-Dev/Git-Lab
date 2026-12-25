#!/usr/bin/env bash
# Build the three engines for Windows (64-bit) with mingw-w64 and assemble the folder that is shipped as a zip.
#
# usage: build.sh <rtcwcoop-dir> <iortcw-dir> <out-dir> <version>
#
# Needs: gcc-mingw-w64-x86-64, g++-mingw-w64-x86-64, binutils-mingw-w64-x86-64, make, zip, python3, rustup.
# SDL2 and OpenAL come with the engine sources (code/libs/win64).
set -euo pipefail

COOP="$(cd "$1" && pwd)"; IORTCW="$(cd "$2" && pwd)"; VERSION="$4"
mkdir -p "$3"; OUT="$(cd "$3" && pwd)"
HERE="$(cd "$(dirname "$0")" && pwd)"
JOBS="$(nproc)"
CROSS=x86_64-w64-mingw32

# Layout of the zip (like Source games):
#   WolfCore-Engine      the launcher (Rust): a window, or "sp" | "mp" | "coop" to start a game directly
#   bin                  the three engines, their libraries, and one small file per game to start it from here
#   platform             README, LICENSE, VERSION
#   main coopmain        game folders (the game libraries are put in them, the player adds the .pk3 files)
find "$OUT" -mindepth 1 -delete
mkdir -p "$OUT/main" "$OUT/coopmain" "$OUT/bin" "$OUT/platform"

# fixes every platform needs (game memory, co-op weapon sound)
for dir in "$IORTCW/SP" "$IORTCW/MP" "$COOP"; do python3 -I "$HERE/../scripts/fix_engine.py" "$dir"; done

# $1 = source dir, $2 = game folder name ("main" or "coopmain")
build_engine() {
  local dir="$1" base="$2"
  local opts=(PLATFORM=mingw32 ARCH=x86_64 BUILD_CLIENT=1 BUILD_SERVER=0 BUILD_GAME_SO=1 BUILD_GAME_QVM=0 BUILD_BASEGAME=1
              BUILD_STANDALONE=0 BUILD_RENDERER_REND2=0 USE_RENDERER_DLOPEN=1 USE_OPENAL=1 USE_OPENAL_DLOPEN=1 USE_CURL=0
              USE_INTERNAL_LIBS=1)
  # -w hides the warnings of the engine sources (old code, nothing to fix here); if that ever fails, build normally
  compile() { LDFLAGS="-static-libgcc" make -C "$dir" -j"$JOBS" release "${opts[@]}" CC="$CROSS-gcc -w" CXX="$CROSS-g++ -w" \
      || LDFLAGS="-static-libgcc" make -C "$dir" -j"$JOBS" release "${opts[@]}"; }
  compile
  local br
  br="$(ls -d "$dir"/build/release-mingw32-* | head -1)"
  find "$br" -maxdepth 1 -type f \( -name '*.exe' -o -name 'renderer_*.dll' \) -exec cp {} "$OUT/bin/" \;
  find "$br/$base" -maxdepth 1 -type f -name '*.dll' -exec cp {} "$OUT/$base/" \;
}

build_engine "$IORTCW/SP" main
build_engine "$IORTCW/MP" main
build_engine "$COOP" coopmain

( cd "$COOP/media/sp_pak_coop1" && zip -qur "$OUT/coopmain/sp_pak_coop1.pk3" ./ -x "*.svn*" -x "*.git*" )

# SDL2 and OpenAL (shipped with the engine sources), next to the engines
cp "$COOP/code/libs/win64/SDL264.dll" "$COOP/code/libs/win64/OpenAL64.dll" "$OUT/bin/"

# the launcher, one file per game in bin\, and the text files
rustup target add x86_64-pc-windows-gnu
CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER="$CROSS-gcc" RUSTFLAGS="-C target-feature=+crt-static" \
  cargo build --release --locked --target x86_64-pc-windows-gnu --manifest-path "$HERE/../rust/launcher/Cargo.toml"
cp "${CARGO_TARGET_DIR:-$HERE/../rust/launcher/target}/x86_64-pc-windows-gnu/release/wolfcore-launcher.exe" "$OUT/WolfCore-Engine.exe"
for game in sp mp coop; do
  printf '@echo off\r\nstart "" "%%~dp0..\\WolfCore-Engine.exe" %s %%*\r\n' "$game" > "$OUT/bin/$game.bat"
done
install -m 0644 "$HERE/README.txt" "$OUT/platform/README.txt"
install -m 0644 "$HERE/../LICENSE" "$OUT/platform/LICENSE"
echo "$VERSION" > "$OUT/platform/VERSION"
find "$OUT" -maxdepth 2 | sort

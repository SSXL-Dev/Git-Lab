#!/usr/bin/env bash
# WolfCore Engine for Linux: starts a game, or the launcher when no game is named.
#
#   ./wolfcore.sh               open the launcher window
#   ./wolfcore.sh sp|mp|coop    start single player, multiplayer or co-op directly (extra arguments go to the engine)
DIR="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
cd "$DIR" || exit 1
export WOLFCORE_DIR="$DIR"

# the app's own copies of SDL2 / OpenAL are used only when the system has none
if ! ldconfig -p 2>/dev/null | grep -q 'libSDL2-2.0.so.0'; then export LD_LIBRARY_PATH="$DIR/libs/sdl2:${LD_LIBRARY_PATH:-}"; fi
if ! ldconfig -p 2>/dev/null | grep -q 'libopenal.so.1'; then export LD_LIBRARY_PATH="$DIR/libs/openal:${LD_LIBRARY_PATH:-}"; fi

has_file() { find "$1" -maxdepth 1 -iname "$2" 2>/dev/null | grep -q .; }

# the game libraries and the co-op data live in gamelibs/ so replacing the main folder never removes them
sync_libs() {
  mkdir -p main coopmain
  cp -f gamelibs/main/*.so main/ 2>/dev/null
  cp -f gamelibs/coopmain/* coopmain/ 2>/dev/null
  chmod +x main/*.so coopmain/*.so 2>/dev/null
}

game="$1"
if [ -z "$game" ]; then
  if command -v python3 >/dev/null && python3 -c "import gi; gi.require_version('Gtk','3.0'); from gi.repository import Gtk" 2>/dev/null; then
    exec python3 "$DIR/launcher.py"
  fi
  echo "The launcher window needs python3-gi (sudo apt install python3-gi gir1.2-gtk-3.0)."
  echo "You can start a game directly:  ./wolfcore.sh sp    ./wolfcore.sh mp    ./wolfcore.sh coop"
  exit 1
fi
shift

case "$game" in
  sp)   exe="$(ls iowolfsp.* 2>/dev/null | head -1)"; need="pak0.pk3" ;;
  mp)   exe="$(ls iowolfmp.* 2>/dev/null | head -1)"; need="mp_pak0.pk3" ;;
  coop) exe="$(ls rtcwcoop.* 2>/dev/null | head -1)"; need="pak0.pk3" ;;
  *) echo "Unknown game '$game'. Use sp, mp or coop."; exit 2 ;;
esac
[ -n "$exe" ] || { echo "Engine for '$game' not found in $DIR"; exit 1; }
if ! has_file main "$need"; then
  echo "Missing $need in $DIR/main. Copy your own RTCW game files into that folder."
  exit 3
fi
sync_libs
chmod +x "$exe" 2>/dev/null
exec "./$exe" +set fs_basepath "$DIR" "$@"

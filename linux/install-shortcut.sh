#!/usr/bin/env bash
# Adds WolfCore Engine to the applications menu (Linux Mint: Menu > Games). Run once from this folder.
DIR="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
mkdir -p "$HOME/.local/share/applications"
cat > "$HOME/.local/share/applications/wolfcore-engine.desktop" <<DESK
[Desktop Entry]
Type=Application
Name=WolfCore Engine
Comment=Return to Castle Wolfenstein: single player, multiplayer and co-op
Exec="$DIR/wolfcore.sh"
Icon=$DIR/icon.png
Terminal=false
Categories=Game;ActionGame;
DESK
echo "Done. Look for WolfCore Engine in the Games section of your menu."

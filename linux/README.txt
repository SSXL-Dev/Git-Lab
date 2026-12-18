WolfCore Engine for Linux
=========================

Return to Castle Wolfenstein: single player, multiplayer and co-op, with a small launcher.
Tested target: Linux Mint 21 / 22 and Ubuntu 22.04 / 24.04, 64-bit (x86_64).

The game itself is NOT included. You need your own copy of RTCW.

1. Extract this zip anywhere.
2. Copy your game files (pak0.pk3, sp_pak1.pk3 ... and mp_pak0.pk3 ...) into the "main" folder.
   (If you already have a co-op folder, you can copy it here as "coopmain". The co-op data
   is included and is put in place on every start.)
3. Start ./wolfcore.sh (right click > Run, or double click if your file manager asks to run it).
   The launcher opens: pick Single Player, Multiplayer or Co-op and press Play.

Menu entry (optional): run ./install-shortcut.sh once, WolfCore Engine then shows up under Games.

From a terminal:
   ./wolfcore.sh sp       single player
   ./wolfcore.sh mp       multiplayer
   ./wolfcore.sh coop     co-op
   Extra engine arguments can follow, for example:  ./wolfcore.sh sp +set com_maxfps 125

If the launcher does not open: sudo apt install python3-gi gir1.2-gtk-3.0
If a script does not start: chmod +x wolfcore.sh

Your settings and saves are in ~/.wolf (the engines' normal folder).
The launcher log is in ~/.config/wolfcore/engine.log.

Built on iortcw (single player, multiplayer) and rtcwcoop (co-op). GPLv3, see LICENSE.
Project: https://github.com/SSXL-Dev/WolfCore-Engine

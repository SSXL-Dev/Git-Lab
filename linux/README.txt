WolfCore Engine for Linux
=========================

Return to Castle Wolfenstein: single player, multiplayer and co-op, with a launcher window.
For 64-bit Linux Mint 21 / 22 and Ubuntu 22.04 / 24.04.

The game itself is NOT included. You need your own copy of RTCW.

What is in this folder
  WolfCore-Engine.sh     start this (it calls ./WolfCore-Engine)
  WolfCore-Engine        opens the launcher window, or starts a game
  main/                  game folder of single player and multiplayer: put your .pk3 files here
  coopmain/              game folder of co-op (its data and libraries are already inside)
  bin/                   the three engines, SDL2 and OpenAL (used only if your system has none), the shortcut script
  platform/              the launcher window and its pictures
  README.txt, LICENSE

How to play
1. Extract the zip anywhere. It makes one folder, WolfCore-Engine.
2. Copy your game files (pak0.pk3, sp_pak1.pk3 ... and mp_pak0.pk3 ...) into the "main" folder.
3. Start WolfCore-Engine.sh (right click > Run, or run it from a terminal). The launcher opens:
   pick Single Player, Multiplayer or Co-op and press Play.

Menu entry (optional): Settings > Add shortcut in the launcher, or run bin/install-shortcut.sh.
WolfCore Engine then shows up under Games.

The launcher has the same pages and settings as the Android app: Games, Settings, Guide, and a settings page for every
game (the button next to Play). The touch controls settings are there too, switched off by default on a PC.
They are saved only: the desktop engine does not draw touch buttons yet.

From a terminal
   ./WolfCore-Engine sp       single player
   ./WolfCore-Engine mp       multiplayer
   ./WolfCore-Engine coop     co-op
   Extra engine arguments can follow, for example:  ./WolfCore-Engine sp +set com_maxfps 125

Playing together (IMPORTANT)
This build is made from the same engine sources as the Android app (WolfCore Engine), so
Linux, Windows and Android players can join each other. The official rtcwcoop 1.0.2 and iortcw releases use an
older protocol and cannot connect to it, and the other way round. Servers are started with sv_pure 0
(the game libraries are loaded from the folder), so pure servers of other builds will refuse this client.

If something does not work
- The launcher does not open: sudo apt install python3-gi gir1.2-gtk-3.0
- "Permission denied": chmod +x WolfCore-Engine WolfCore-Engine.sh
- A game closes at once: Settings > Crash logs in the launcher (or ~/.config/wolfcore/engine.log).

Your engine settings and saves are in ~/.wolf (the engines' normal folder).

Built on iortcw (single player, multiplayer) and rtcwcoop (co-op). GPLv3, see LICENSE.
Project: https://github.com/SSXL-Dev/WolfCore-Engine

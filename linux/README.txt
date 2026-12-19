WolfCore Engine for Linux
=========================

Return to Castle Wolfenstein: single player, multiplayer and co-op, with a launcher window.
For 64-bit Linux Mint 21 / 22 and Ubuntu 22.04 / 24.04.

The game itself is NOT included. You need your own copy of RTCW.

What is in this folder (the same idea as the official iortcw / rtcwcoop packages)
  wolfcore.sh          start this (it calls ./wolfcore)
  wolfcore             the launcher program
  iowolfsp.x86_64      single player engine          renderer_sp_opengl1_x86_64.so
  iowolfmp.x86_64      multiplayer engine            renderer_mp_opengl1_x86_64.so
  rtcwcoop.x86_64      co-op engine                  renderer_coop_opengl1_x86_64.so
  main/                game folder of single player and multiplayer: put your .pk3 files here
  coopmain/            game folder of co-op (its data and libraries are already inside)
  bin/                 SDL2 and OpenAL (used only if your system has none), shortcut script, backup of the game libraries
  platform/            the launcher window and its pictures
  README.txt, LICENSE

How to play
1. Extract the zip anywhere.
2. Copy your game files (pak0.pk3, sp_pak1.pk3 ... and mp_pak0.pk3 ...) into the "main" folder.
3. Start ./wolfcore.sh (right click > Run in a terminal, or run it from a terminal). The launcher opens: pick Single Player,
   Multiplayer or Co-op and press Play.

Menu entry (optional): Settings > Add shortcut in the launcher, or run bin/install-shortcut.sh.
WolfCore Engine then shows up under Games.

From a terminal
   ./wolfcore.sh sp       single player
   ./wolfcore.sh mp       multiplayer
   ./wolfcore.sh coop     co-op
   Extra engine arguments can follow, for example:  ./wolfcore.sh sp +set com_maxfps 125

Playing together (IMPORTANT)
This build is made from the same engine sources as the Android app (WolfCore Engine), so
Linux and Android players can join each other. The official rtcwcoop 1.0.2 and iortcw releases use an
older protocol and cannot connect to it, and the other way round. Servers are started with sv_pure 0
(the game libraries are loaded from the folder), so pure servers of other builds will refuse this client.

If something does not work
- The launcher does not open: sudo apt install python3-gi gir1.2-gtk-3.0
- "Permission denied": chmod +x wolfcore.sh wolfcore
- A game closes at once: Settings > Open log in the launcher (or ~/.config/wolfcore/engine.log).

Your settings and saves are in ~/.wolf (the engines' normal folder).

Built on iortcw (single player, multiplayer) and rtcwcoop (co-op). GPLv3, see LICENSE.
Project: https://github.com/SSXL-Dev/WolfCore-Engine

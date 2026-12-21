WolfCore Engine for Windows (64-bit)
====================================

Return to Castle Wolfenstein: single player, multiplayer and co-op, with a launcher window.
This is the same engine build as the Android and Linux versions.

The game itself is NOT included. You need your own copy of RTCW.

What is in this folder
  WolfCore-Engine.exe    start this: it opens the launcher window
  main\                  game folder of single player and multiplayer: put your .pk3 files here
  coopmain\              game folder of co-op (its data and libraries are already inside)
  bin\                   the three engines, SDL2 and OpenAL, backup of the game libraries
  platform\              the launcher window and its pictures
  README.txt, LICENSE

How to play
1. Unzip the file anywhere (not into a protected folder such as Program Files). It makes one folder, WolfCore-Engine.
2. Copy your game files (pak0.pk3, sp_pak1.pk3 ... and mp_pak0.pk3 ...) into the "main" folder.
3. Start WolfCore-Engine.exe. The launcher opens: pick Single Player, Multiplayer or Co-op and press Play.

The launcher has the same pages and settings as the Android app: Games, Settings, Guide, and a settings page for every
game (the button next to Play). The touch controls settings are there too, switched off by default on a PC.
They are saved only: the desktop engine does not draw touch buttons yet.

From a command prompt
   WolfCore-Engine.exe sp       single player
   WolfCore-Engine.exe mp       multiplayer
   WolfCore-Engine.exe coop     co-op
   Extra engine arguments can follow, for example:  WolfCore-Engine.exe sp +set com_maxfps 125

Playing together (IMPORTANT)
This build is made from the same engine sources as the Android app (WolfCore Engine), so
Windows, Linux and Android players can join each other. The official rtcwcoop 1.0.2 and iortcw releases use an
older protocol and cannot connect to it, and the other way round. Servers are started with sv_pure 0
(the game libraries are loaded from the folder), so pure servers of other builds will refuse this client.

If something does not work
- Windows SmartScreen warns about the program: it is not signed. Choose More info, then Run anyway.
- A game closes at once: Settings > Crash logs in the launcher (or %APPDATA%\wolfcore\engine.log).
- If WolfCore-Engine.bat is in the folder instead of the .exe, start that one; it does the same.

Settings of the launcher are kept in %APPDATA%\wolfcore\launcher.json.

Built on iortcw (single player, multiplayer) and rtcwcoop (co-op). GPLv3, see LICENSE.
Project: https://github.com/SSXL-Dev/WolfCore-Engine

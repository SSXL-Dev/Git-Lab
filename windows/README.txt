WolfCore Engine for Windows (64-bit)
====================================

Return to Castle Wolfenstein: single player, multiplayer and co-op in one folder.
This is the same engine build as the Android and Linux versions.

IMPORTANT - network protocol
  This build uses a newer network protocol than rtcwcoop 1.0.2 and the other
  official releases, so it cannot play with them. To play together across
  Android, Linux and Windows, everyone needs WolfCore Engine.

How to play
  1. Unzip this folder anywhere (not inside a protected folder like Program Files).
  2. Copy your own RTCW game files into the "main" folder:
       pak0.pk3, sp_pak1.pk3 ... sp_pak4.pk3   (single player)
       mp_pak0.pk3 ... mp_pak5.pk3             (multiplayer)
     The game data is NOT included. Buy it on Steam or GOG.
  3. Double-click wolfcore.bat. The launcher opens; pick a game and press Play.

Folders
  main\        game files for single player and multiplayer
  coopmain\    co-op data (sp_pak_coop1.pk3 is already inside)
  bin\         backup copies of the game libraries (restored automatically if missing)
  platform\    the launcher and its pictures

Command line
  wolfcore.bat sp|mp|coop [engine arguments]

Settings
  The launcher has the same settings as the Android app. Touch controls are
  there too but switched off by default on a PC. They are saved only: the
  desktop engine does not draw the touch buttons yet.
  Settings are kept in %APPDATA%\wolfcore\launcher.json and the last game log in
  %APPDATA%\wolfcore\engine.log.

Project page: https://github.com/SSXL-Dev/WolfCore-Engine

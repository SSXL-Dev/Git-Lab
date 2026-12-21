# Changelog

All notable changes to this project are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/), and versions follow [Semantic Versioning](https://semver.org/).

## [1.0.0] - 2026-12-20

First stable release for Android, Linux and Windows.

### Games
- Single player on the iortcw SP engine, multiplayer on the iortcw MP engine and co-op on the rtcwcoop engine. Each game is a separate engine with its own settings and its own button layout.
- Widescreen fix for all three: 4:3 menus in the centre, correct HUD proportions and a field of view that widens with the screen. The aspect ratio can also be set to plain 4:3 or stretched.
- Smart setup picks field of view, frame limit and texture detail from the screen and memory of the phone on the first start of each game. It has tested defaults for two phones (Condor GT60 PRO, Samsung Galaxy M14).
- Servers button (multiplayer and co-op): join by typing an address, pick a server found on the same Wi-Fi or hotspot, or a recent one. It also shows the address of this phone for friends who want to join you.

- Servers button on Linux and Windows too: one button at the top of the screen, shown only in the main menu and the pause menu of multiplayer and co-op. It opens the same window as on Android (join by address, servers found on the network, recent ones). The multiplayer and co-op engines got a small addition for it (`scripts/wolfcore_bridge.py`): when the launcher starts them they report whether a menu is open and accept one `connect` line; started any other way they do nothing. If the addition cannot be built, the engine is built without it and the button simply does not appear.
- Windows version (64-bit): the same three engines cross-compiled with mingw-w64, a PowerShell launcher in the same design and `WolfCore-Engine.exe` as the one way in, in one zip attached to the release. Keyboard and mouse only; the touch settings exist but are off by default.
- The Linux and Windows launchers now look like the Android app: a floating pill bar at the bottom with three icon tabs (games, settings, guide), horizontal game cards with rounded pictures and a Play button in each game's colour, a folder card with a Ready chip, and store cards in the guide. The icons come from the Android drawables (`scripts/make_desktop_icons.py`).
- One design on Android, Linux and Windows: the same pages, the same settings, a settings page for every game on the desktop too, one fixed look (dark with a violet accent, no mode or colour choices), smaller game cards on the phone, and changing a setting redraws the page in place instead of jumping back to the top.
- The Linux and Windows zips hold one folder, `WolfCore-Engine`, with `WolfCore-Engine(.exe)` and `WolfCore-Engine.sh` as the only way in; the engines are in `bin`.
- Touch button icons redrawn (`scripts/make_touch_icons.py`): one soldier figure with motion lines for run, jump, duck and lean; new kick, use, reload, grenade and other icons.
- Linux version (Linux Mint, Ubuntu, 64-bit): the same three engines built natively, a GTK launcher window and a start script, in one zip attached to the release. Keyboard and mouse only.

### Touch controls
- Movement: floating or fixed analog stick, or a square move pad (the left half of the screen). The further the stick is pushed, the faster the player moves, and while Run is held the speed is always full.
- Look: drag anywhere, or a look pad (the right half of the screen). Neither pad is drawn in the game.
- Buttons for fire, jump, duck, use, reload, run, lean, nade, weapon switch and menu, drawn in one style. Extra buttons per game: kick, zoom, goals, save and load for single player; score, chat, zoom and kick for multiplayer and co-op.
- Button editor: drag, resize (stepper), show or hide, snap to a grid, switch the type of the Move and Look controls, reset to the defaults of that game. Buttons stay inside the screen and clear of the camera cut-out. Size and look sensitivity are adjusted live.
- Top bar with keyboard, button editor, console and menu (and servers in multiplayer and co-op). It fades out after a few seconds and returns on a tap.
- Built-in keyboard with the full PC layout (Esc, F1-F12, digits, letters, Tab, Ctrl, Shift, Alt, arrows, Home, End, Del, PgUp, PgDn) instead of the phone keyboard. Every key sends a real key event.
- Menus use the touch position as an absolute cursor, also with the widescreen fix.

### App
- Home screen with a card for each game (ready or missing files), the game data folder and per-game settings. On the first start a card explains why the app needs access to files and takes you to the system screen to grant it.
- Appearance page: mode (AMOLED, Dark, Light, Auto), accent colour and background, each with its own icon. It restyles itself on every pick.
- Guide page with Steam and GOG cards to get the game, install steps and play tips.
- Built-in folder browser for the game data location, with shortcuts and a marker on folders that hold the game files.
- Bottom navigation between Games, Settings and Guide with a sliding highlight.
- FPS limit from the engine default up to 333, a texture detail setting, field of view and aspect ratio per game.
- Engine settings and button layouts are kept in `.RTCW/config`, next to the game files, and survive an uninstall. A deleted file is recreated with its defaults on the next start.
- One `engine.log` with Java errors, native crash traces (`WCCRASH`) and engine output.

### Fixes found while testing
- Co-op on Adreno GPUs (tested on the Galaxy M14): the loading screen froze while the map loaded. The engine now waits for the GPU after each texture upload on those GPUs (`r_wcTexFinish`).
- Opening Settings or selecting the Move or Look control in the button editor crashed after choosing a Look control type: the type shared a preference key with the look sensitivity.
- Video mode `-2` (desktop size) fell back to 640x480 after a video restart, so the picture sat in a corner and the cursor missed the buttons.

### Build
- GitHub Actions builds an `arm64-v8a` APK from pinned versions of rtcwcoop, iortcw, SDL2 and OpenAL Soft. Pushing a `v*` tag publishes a release. A second job builds the Linux zip and attaches it to the same release.

### Known issues
- A crash in the middle of a map, once seen after a map change at the end of the time limit, cause unknown. `+set timelimit 0` in Startup commands avoids that change.
- Some multiple-choice fields in the engine menus show empty.
- Render resolution below the screen size is not available.
- Only `arm64-v8a` is built.

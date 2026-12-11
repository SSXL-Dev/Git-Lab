# Changelog

All notable changes to this project are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/), and versions follow [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Changed
- The Guide is a full page like Settings, with Steam and GOG cards (logos and store links) for getting the game, install steps and play tips. The transparent window is gone.

- Settings no longer has a back arrow (the bottom bar replaces it). Guide, Appearance and the folder browser lost the system title bar. Switch cards put the switch on the right of the title.

- Smart setup knows two tested phones (Condor GT60 PRO, Samsung Galaxy M14) and uses their own defaults (60 FPS on both; Medium textures on the GT60 PRO, Low on the M14). The summary names the phone.

### Diagnostics
- Co-op build only: logs `WCDIAG` lines (every image created, the first 4000 surfaces drawn) with a `glFinish` after each, to find the Adreno 610 loading-screen freeze. To be removed once fixed.

## [0.1.0] - 2026-12-09

First public release.

### Games
- Single player on the iortcw SP engine, multiplayer on the iortcw MP engine and co-op on the rtcwcoop engine. Each game is a separate engine with its own settings.
- Widescreen fix for all three: 4:3 menus in the centre, correct HUD proportions, field of view that widens with the screen. Aspect ratio can also be set to plain 4:3 or stretched.
- Smart setup picks field of view, frame limit and texture detail from the screen and memory of the phone on the first start of each game.

### Touch controls
- Analog movement: the further the stick is pushed, the faster the player moves. While sprint is held the speed is always full.
- Servers button (multiplayer and co-op): join by typing an address, pick a server found on the same Wi-Fi or hotspot, or a recent one. It also shows the address of this phone for friends who want to join.
- Built-in keyboard with the full PC layout (Esc, F1-F12, digits, letters, Tab, Ctrl, Shift, Alt, arrows, Home, End, Del, PgUp, PgDn) instead of the phone keyboard. Every key sends a real key event, so binds work, and typing keys also send the character for the console and chat. Shift, Ctrl and Alt latch for the next key; holding repeats.
- Save and Load buttons in single player (quicksave and quickload).
- Floating joystick, free look and buttons for fire, jump, duck, use, reload, run, lean, nade, weapon switch and menu.
- Extra buttons per game: kick, zoom and goals for single player; score, chat, zoom and kick for multiplayer and co-op.
- In-game button editor (move, resize, hide, reset). Every game has its own layout file.
- Top bar with keyboard, button editor, console and menu buttons. It fades out after a few seconds and returns on a tap. Button size and look sensitivity are tuned live from the editor.
- Menus use the touch position as an absolute cursor, also with the widescreen fix.

### App
- Library with a card for each game, a ready/missing-files state and per-game settings.
- Appearance page (AMOLED, Dark, Light or Auto; accent colours; background glow) opened from the palette button at the top right of the library. It restyles itself on every pick.
- Guide window with numbered steps.
- FPS limit: engine default, or a slider from 30 to 333.
- Built-in folder browser for the game data location, with shortcuts and a marker on folders that hold the game files.
- Bottom navigation between Games, Settings and Guide.
- Settings for touch options, game data folder and crash logs, plus a reset for the engine config.
- Engine settings and button layouts are kept in `.RTCW/config`, next to the game files, and survive an uninstall. A deleted file is recreated with defaults on the next start.
- A single `engine.log` with Java errors, native crash traces (`WCCRASH`) and engine output.

### Build
- GitHub Actions builds an `arm64-v8a` APK from pinned versions of rtcwcoop, iortcw, SDL2 and OpenAL Soft. Pushing a `v*` tag publishes a release.

### Known issues
- A crash in the middle of a map after the screen freezes during loading, cause unknown.
- Some multiple-choice fields in the engine menus show empty.
- Render resolution below the screen size is disabled.

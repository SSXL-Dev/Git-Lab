# Changelog

All notable changes to this project are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/), and versions follow [Semantic Versioning](https://semver.org/).

## [1.0.0] - 2026-12-25

First release for Android, Linux and Windows.

### Games
- Single player on iortcw SP, multiplayer on iortcw MP, co-op on rtcwcoop.
- Widescreen fix: 4:3 menus in the centre and a field of view that widens with the screen.

### Android
- Touch controls with a stick or move pad, drag to look, and buttons you can move, resize (slider or two fingers) or hide on a grid that mirrors both sides; the Move and Look squares can be made wider or taller. The soldiers on the buttons wear a helmet while you have armor.
- Built-in PC keyboard; the chat button opens it and Enter sends.
- Crouch: tap to stay down, or hold.
- Per-game settings and a first-start automatic setup.

### Linux and Windows
- Settings and `engine.log` have one folder per game in `Documents/WolfCore-Engine`, as on Android.
- One small launcher with the three games. The engines lie next to it, as in the original game, so "Multiplayer" in the single player menu works.
- A servers menu drawn inside the game (F10): Host or Join, local or online, the same as on Android.

### Online
- Join by address, find games on your network, or save servers.
- Join by code or from a public list, and host your own match, through a relay server you run (`server/`).

### Known issues
- A rare crash after a map change at the end of the time limit in co-op; `+set timelimit 0` avoids it.
- Some multiple-choice fields in the engine menus show empty.
- Only `arm64-v8a` is built for Android.

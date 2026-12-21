# WolfCore Engine v1.0.0

The first stable release. It was tested on a small number of devices, so please report problems in Issues.

Return to Castle Wolfenstein on Android, Linux and Windows: single player, multiplayer and co-op in one app, with touch controls built for the game.

## Highlights

- **Three games, one app.** Single player and multiplayer run on iortcw, co-op runs on rtcwcoop. Each game keeps its own settings and button layout.
- **Widescreen that works.** 4:3 menus in the centre, correct HUD proportions and a field of view that grows with the screen.
- **Touch controls you can shape.** Floating or fixed analog stick, or a move pad. Drag-to-look or a look pad. Every button can be moved, resized, hidden or snapped to a grid.
- **Built-in PC keyboard.** Esc, F1-F12, arrows, Ctrl, Shift, Alt and more, sent as real key events.
- **Servers button.** Join by address, pick a server on your Wi-Fi or hotspot, or reuse a recent one. On Linux and Windows it shows at the top of the screen in the main menu and the pause menu of multiplayer and co-op.
- **Windows too.** `WolfCore-Engine-Windows-v1.0.0.zip` runs the same three games on 64-bit Windows with a launcher window. Keyboard and mouse.
- **Linux too.** `WolfCore-Engine-Linux-v1.0.0.zip` runs the same three games on Linux Mint and Ubuntu (64-bit) with a launcher window. Keyboard and mouse.
- **Smart setup.** Picks field of view, frame limit and texture detail for your phone on first start.
- **Your data stays with you.** Settings and layouts live in `.RTCW/config` next to the game files and survive an uninstall.

## Network protocol

WolfCore Engine uses a newer protocol than rtcwcoop 1.0.2 and the other official releases, so it cannot play with them. To play together across Android, Linux and Windows, everyone needs WolfCore Engine.

## Install

Android: download `WolfCore-Engine-Android-v1.0.0.apk` below and install it (arm64-v8a devices only). Linux and Windows: unzip and see `README.txt` inside.

1. Install the APK.
2. Open the app and grant file access when the card asks for it.
3. Pick the folder that contains your own copy of the game (`main` with the `pak0.pk3` files). The game data is not included.
4. Tap Play on a game card.

## Known issues

- A rare crash after a map change at the end of the time limit in co-op. Adding `+set timelimit 0` to Startup commands avoids it.
- Some multiple-choice fields in the engine menus show empty.
- Render resolution below the screen size is not available yet.
- Only `arm64-v8a` is built.

Full list of changes: [CHANGELOG.md](https://github.com/SSXL-Dev/WolfCore-Engine/blob/main/CHANGELOG.md)

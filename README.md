<p align="center">
  <img src="docs/icon.png" width="96" alt="WolfCore Engine">
</p>

<h1 align="center">WolfCore Engine</h1>

<p align="center">
  Return to Castle Wolfenstein on Android: single player, multiplayer and co-op,<br>
  each with its own engine, touch controls and settings.
</p>

<p align="center">
  <img src="docs/screenshots/sp-game.jpg" width="49%" alt="Single player">
  <img src="docs/screenshots/mp-game.jpg" width="49%" alt="Multiplayer">
</p>

WolfCore Engine is an Android app that runs the open source RTCW engines on your phone. It does not contain any game data: you need your own copy of RTCW (the `.pk3` files), the same way you would for the PC ports.

> **Status: 0.1.0, early release.** It runs and is playable, but it has only been tested on a small number of devices. See [Known issues](#known-issues) before you report something.

## What you get

| Game | Engine | Notes |
|---|---|---|
| **Single Player** | [iortcw](https://github.com/iortcw/iortcw) SP | The original campaign |
| **Multiplayer** | [iortcw](https://github.com/iortcw/iortcw) MP | Online play |
| **Co-op** | [rtcwcoop](https://github.com/rtcwcoop/rtcwcoop) | The campaign for several players |

The three games are separate engines inside one app. They do not share settings or button layouts, so changing one never breaks another.

- **Touch controls** with a floating joystick, free look, and buttons you can move, resize or hide in game. Each game keeps its own layout. Single player and the online modes get different extra buttons (kick, zoom, scoreboard, chat).
- **Widescreen fix.** Menus stay 4:3 in the middle of the screen, the HUD keeps the right proportions and the field of view widens to fit your phone. You can switch back to stretched or plain 4:3 per game.
- **Smart setup.** On the first start of each game the app looks at your screen and memory and picks a field of view, frame limit and texture detail. You can change everything afterwards.
- **Settings that stay.** Key binds, graphics and sound are saved in a normal folder next to your game files, so they survive an uninstall.
- **One log file** (`engine.log`) with Java errors, native crash traces and everything the engine prints, which makes bug reports easy.

## Requirements

- Android 7.0 (API 24) or newer
- An `arm64-v8a` device (any phone from the last several years)
- OpenGL ES 1.1 (every Android phone has it)
- Your own RTCW game files

## Install

1. Download `WolfCore-Engine-<version>.apk` from the [Releases](../../releases) page and install it. Allow installs from your browser or file manager if Android asks.
2. Copy the `.pk3` files of your RTCW copy into `/storage/emulated/0/.RTCW/Main` (see below). The app creates the folder structure on first start.
3. Open the app and press **Play** on a game. Android will ask for **All files access**, which the app needs to read a folder outside its own storage.

New builds are signed with the same key, so a new APK installs over the old one and keeps your settings.

### Game files

| Game | Files needed in `Main` |
|---|---|
| Single Player | `pak0.pk3`, `sp_pak1.pk3` to `sp_pak4.pk3` |
| Multiplayer | `pak0.pk3`, `mp_pak0.pk3` to `mp_pak5.pk3` (and `mp_bin.pk3`, `mp_pakmaps*.pk3` if you have them) |
| Co-op | The RTCW 1.41 point release files. The co-op mod itself is built into the app |


### Where things are saved

```
/storage/emulated/0/.RTCW/
├── Main/            your game files (pak0.pk3, sp_pak*.pk3, mp_pak*.pk3, ...)
├── coopmain/        co-op files the app creates
├── config/
│   ├── main/        wolfconfig.cfg (single player), wolfconfig_mp.cfg (multiplayer),
│   │                touch_sp.layout, touch_mp.layout
│   └── coopmain/    wolfconfig.coop.cfg, touch_coopmain.layout
└── engine.log       log of the runs, shared by all three games
```

- The `config` files are the master copy. Delete one and that game starts from its defaults the next time and writes a fresh file. Delete the whole folder to reset everything.
- Save games are written inside the app's private storage, so they are removed if you uninstall the app.

## Controls

| Control | Action |
|---|---|
| Left joystick | Move |
| Drag anywhere else | Look |
| Shoot | Fire |
| Jump / Duck | Jump / crouch |
| Use / Reload | Activate / reload |
| Run | Sprint |
| Lean (left / right) | Lean around corners |
| Nade | Alternate weapon or grenade |
| Prev / Next | Change weapon |
| Menu | Open the game menu |
| Single player extras | Kick, Zoom, Goals |
| Multiplayer and co-op extras | Score, Chat, Zoom, Kick |

The bar at the top centre has three buttons: **keyboard** (opens the on-screen keyboard for names and chat), **button editor** (drag, resize or hide buttons, Reset restores the defaults of that game) and **console**.

In the menus, touch works as a mouse: tap to click.

<p align="center">
  <img src="docs/screenshots/sp-menu.jpg" width="49%" alt="Single player menu with the widescreen fix">
  <img src="docs/screenshots/coop-menu.jpg" width="49%" alt="Co-op menu">
</p>

## Settings

Every game has its own settings page (the sliders icon on its card):

| Setting | What it does |
|---|---|
| Smart setup | Picks field of view, frame limit and texture detail for your phone |
| FPS counter, FPS limit | Show the frame rate, cap it at 30, 60, 90 or 120 |
| Aspect ratio | Widescreen fix (default), plain 4:3 with side bars, or stretched |
| Field of view | The 4:3 angle used by the widescreen fix |
| Texture detail | Low, medium or high |
| Sound, music volume | |
| Reset buttons | Back to the default buttons of that game |
| Startup commands | Engine commands that run on every start, for example `+set cg_gibs 0` |

The app settings cover appearance (mode, accent colour and background, also reachable from the button at the top right of the library), button opacity, vibration, the game data folder (picked with the built-in folder browser), crash logs and **Reset game config**.

<p align="center">
  <img src="docs/screenshots/game-settings.jpg" width="32%" alt="Game settings">
</p>

## Known issues

- The game can crash in the middle of a map after the screen freezes for a few seconds while the map loads. The cause is not found yet. If it happens, the lines starting with `WCCRASH` in `engine.log` are what I need.
- A few multiple-choice fields in the engine's own menus (graphics driver, sound quality, renderer) show empty. They do not affect play.
- Lowering the render resolution below the screen size is not available yet. It drew the picture in a corner on some phones, so it is switched off for now.
- Single player and multiplayer are newer than co-op and have seen less testing. Multiplayer with players on the PC version has not been tested.
- Only `arm64-v8a` is built.

## Reporting a problem

Open an [issue](../../issues/new/choose) and attach `engine.log` from `/storage/emulated/0/.RTCW`. Please say which game (SP, MP or co-op), your phone model and Android version.

## Building from source

The repository only holds the Android app and the scripts that adapt the upstream engines. GitHub Actions downloads the engines, applies the changes and builds the APK. See [docs/BUILDING.md](docs/BUILDING.md) for the details and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for how the pieces fit together.

## Credits

WolfCore Engine builds on the work of others:

- [iortcw](https://github.com/iortcw/iortcw) by the iortcw team: the single player and multiplayer engines
- [RTCW Coop](https://github.com/rtcwcoop/rtcwcoop) by the rtcwcoop team: the co-op engine and mod
- [SDL2](https://www.libsdl.org/) for window, input and Android integration
- [OpenAL Soft](https://github.com/kcat/openal-soft) for sound
- id Software, Gray Matter and Nerve Software, for Return to Castle Wolfenstein

## License

The code in this repository is released under the **GNU General Public License v3.0** (see [LICENSE](LICENSE)), the same license as the engines it is built on. SDL2 is under the zlib license and OpenAL Soft under the LGPL.

This is a fan project. It is not affiliated with or endorsed by id Software, Activision, Bethesda or any other rights holder. *Return to Castle Wolfenstein* and its artwork belong to their owners; no game data is distributed with this app.

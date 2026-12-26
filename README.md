<p align="center">
  <img src="docs/icon.png" width="96" alt="WolfCore Engine">
</p>

<h1 align="center">WolfCore Engine</h1>

<p align="center">
  Return to Castle Wolfenstein on Android, Linux and Windows:<br>
  single player, multiplayer and co-op, each with its own engine.
</p>

WolfCore Engine runs the open source RTCW engines on Android phones and on Linux and Windows computers. It does not contain any game data: you need your own copy of RTCW (the `.pk3` files), the same way you would for the PC ports.

Developed by **[SSXL-Dev](https://github.com/SSXL-Dev)**.

> **Status: 1.0.0, the first stable release.** It runs on Android, Linux and Windows, but it has only been tested on a small number of devices. See [Known issues](#known-issues) before you report something.

## What you get

| Game | Engine | Notes |
|---|---|---|
| **ioRTCW-SP** | [iortcw](https://github.com/iortcw/iortcw) SP | The original campaign |
| **ioRTCW-MP** | [iortcw](https://github.com/iortcw/iortcw) MP | Online play |
| **RTCW-COOP** | [rtcwcoop](https://github.com/rtcwcoop/rtcwcoop) | The campaign for several players |

The three games are separate engines inside one app. They do not share settings or button layouts, so changing one never breaks another.

- **Touch controls** with a floating or fixed analog stick (or a square move pad), free look (or a look pad), and buttons you can move, resize or hide in game. Pushing the stick further walks faster; holding Run sprints at full speed at any push. Each game keeps its own layout. Single player and the online modes get different extra buttons (kick, zoom, scoreboard, chat).
- **Widescreen fix.** Menus stay 4:3 in the middle of the screen, the HUD keeps the right proportions and the field of view widens to fit your phone. You can switch back to stretched or plain 4:3 per game.
- **Smart setup.** On the first start of each game the app looks at your screen and memory and picks a field of view, frame limit and texture detail. You can change everything afterwards.
- **Settings that stay.** Key binds, graphics and sound are saved in a normal folder next to your game files, so they survive an uninstall.
- **A log per game** (`engine.log`) with Java errors, native crash traces and everything the engine prints, which makes bug reports easy.

> **Network protocol.** WolfCore Engine uses a newer protocol than rtcwcoop 1.0.2 and the other official releases, so it cannot play with them. To play together across Android, Linux and Windows, everyone needs WolfCore Engine (it is the same engine on all three).

## Windows and Linux

`WolfCore-Engine-Windows.zip` and `WolfCore-Engine-Linux.zip` hold one folder, `WolfCore-Engine`:

```
WolfCore-Engine(.exe)          the launcher
ioWolfSP  ioWolfMP  RTCWCoop   the engines (opening one starts that game)
main/  coopmain/               game folders
Docs/                          README, LICENSE, VERSION
```

Unzip it, copy your own `.pk3` files into `main` (copy the files in, do not replace the folder) and start `WolfCore-Engine`. The window shows the three games; click one to play. Inside multiplayer and co-op, **F10** opens the servers menu. "Multiplayer" and "Single player" in the game's own menu switch games. Saves, settings and `engine.log` are in `Documents/WolfCore-Engine/<game>`, as on Android. Build scripts: [`linux/build.sh`](linux/build.sh), [`windows/build.sh`](windows/build.sh).

## Playing together

The servers menu is the same on Android and computers:

- **Host**: *Local* starts a map that others on your network can find; *Online* shares your match by code, private or public.
- **Join**: *Local* by address, from the games found on your network or your saved ones; *Online* with a code (`XXXXX-XXXXX-XXXXX`) or from the public list.

Online play needs a relay server that you run yourself: see [`server/`](server/README.md).

## Requirements

- Android 7.0 (API 24) or newer
- An `arm64-v8a` device (any phone from the last several years)
- OpenGL ES 1.1 (every Android phone has it)
- Your own RTCW game files

## Install on Android

1. Download `WolfCore-Engine-Android.apk` from the [Releases](../../releases) page and install it. Allow installs from your browser or file manager if Android asks.
2. Copy the `.pk3` files of your RTCW copy into `/storage/emulated/0/.RTCW/Main` (see below). The app creates the folder structure on first start.
3. Open the app. On the first start it asks for **All files access**, which it needs to read your game folder outside its own storage. Tap **Grant access**, allow it on the system screen and come back. Then press **Play** on a game.

New builds are signed with the same key, so a new APK installs over the old one and keeps your settings.

### Game files

| Game | Files needed in `Main` |
|---|---|
| ioRTCW-SP | `pak0.pk3`, `sp_pak1.pk3` to `sp_pak4.pk3` |
| ioRTCW-MP | `pak0.pk3`, `mp_pak0.pk3` to `mp_pak5.pk3` (and `mp_bin.pk3`, `mp_pakmaps*.pk3` if you have them) |
| RTCW-COOP | The RTCW 1.41 point release files. The co-op mod itself is built into the app |


### Where things are saved

```
/storage/emulated/0/.RTCW/
├── Main/            your game files (pak0.pk3, sp_pak*.pk3, mp_pak*.pk3, ...)
└── coopmain/        co-op files the app creates
```

Settings, button layouts and logs have one folder per game, the same on Android, Linux and Windows:

```
Documents/WolfCore-Engine/
├── ioRTCW-SP/   config/ (wolfconfig.cfg, touch.layout) and engine.log
├── ioRTCW-MP/   config/ (wolfconfig_mp.cfg, touch.layout) and engine.log
└── RTCW-COOP/   config/ (wolfconfig.coop.cfg, touch.layout) and engine.log
```

On computers the engine's own folders (`config/main` or `config/coopmain`) are inside each `config`.

- The `config` files are the master copy. Delete one and that game starts from its defaults the next time and writes a fresh file. Delete a game's `config` folder to reset that game.
- Save games are written inside the app's private storage, so they are removed if you uninstall the app.

## Controls

| Control | Action |
|---|---|
| Left square | Move (can be changed to a circle stick) |
| Right square | Look (can be changed to the whole screen) |
| Shoot | Fire |
| Jump / Duck | Jump / crouch |
| Use / Reload | Activate / reload |
| Run | Sprint |
| Lean (left / right) | Lean around corners |
| Nade | Alternate weapon or grenade |
| Prev / Next | Change weapon |
| Menu | Open the game menu (shown only while playing; Back closes the menu) |
| Single player extras | Kick, Zoom, Goals |
| Multiplayer and co-op extras | Score, Chat, Zoom, Kick |

The bar at the top centre has: **keyboard** (a full built-in keyboard with F-keys, arrows and Ctrl/Shift/Alt), **button editor** (drag, resize or hide buttons, Reset restores the defaults of that game), **console** and, in multiplayer and co-op, **servers**. The bar fades out after a few seconds; tap where it was to bring it back.

In the menus, touch works as a mouse: tap to click.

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

The app settings cover button opacity, vibration, the game data folder (picked with the built-in folder browser), crash logs and **Reset game config**.

## Known issues

- A crash was seen once in co-op when the map changed automatically at the end of the time limit. The cause is not found; `+set timelimit 0` in the Startup commands of the game avoids that change. If it happens, the lines starting with `WCCRASH` in `engine.log` are what is needed.
- On Adreno GPUs the engine waits for the GPU after each texture upload (co-op froze on the loading screen of a Galaxy M14 without it). Maps load a little slower there. `r_wcTexFinish 0` turns it off.
- A few multiple-choice fields in the engine's own menus (graphics driver, sound quality, renderer) show empty. They do not affect play.
- Lowering the render resolution below the screen size is not available yet. It drew the picture in a corner on some phones, so it is switched off for now.
- Single player and multiplayer are newer than co-op and have seen less testing. Multiplayer with players on the PC version has not been tested.
- Only `arm64-v8a` is built.

## Reporting a problem

Open an [issue](../../issues/new/choose) and attach `engine.log` (in `Documents/WolfCore-Engine/<game>`). Please say which game (SP, MP or co-op), your device and system version.

## Building from source

The repository holds the Android app, the desktop launcher, the relay server and the scripts that adapt the upstream engines. GitHub Actions downloads the engines, applies the changes and builds all three releases. See [docs/BUILDING.md](docs/BUILDING.md) for the details and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for how the pieces fit together.

## Credits

WolfCore Engine builds on the work of others:

- [iortcw](https://github.com/iortcw/iortcw) by the iortcw team: the single player and multiplayer engines
- [RTCW Coop](https://github.com/rtcwcoop/rtcwcoop) by the rtcwcoop team: the co-op engine and mod
- [SDL2](https://www.libsdl.org/) for window, input and Android integration
- [OpenAL Soft](https://github.com/kcat/openal-soft) for sound
- id Software, Gray Matter and Nerve Software, for Return to Castle Wolfenstein

## License

Copyright (C) 2026 SSXL-Dev. The code in this repository is released under the **GNU General Public License v3.0** (see [LICENSE](LICENSE)), the same license as the engines it is built on. SDL2 is under the zlib license and OpenAL Soft under the LGPL.

This is a fan project. It is not affiliated with or endorsed by id Software, Activision, Bethesda or any other rights holder. *Return to Castle Wolfenstein* and its artwork belong to their owners; no game data is distributed with this app.

# Architecture

## Overview

One APK contains three game engines. Each is built from its upstream sources into its own native library, all of them sharing SDL2 and OpenAL Soft:

| Game | Native library | Game modules | Engine home inside the app |
|---|---|---|---|
| Co-op | `libmain.so` (rtcwcoop) | `cgame/qagame/ui.coop.aarch64.so` | `files/WolfCore/coopmain` |
| Single Player | `libmain_sp.so` (iortcw SP) | `cgame/qagame/ui.sp.aarch64.so` | `files/WolfCore/main` |
| Multiplayer | `libmain_mp.so` (iortcw MP) | `cgame/qagame/ui.mp.aarch64.so` | `files/WolfCore/main` |

SDL's `SDLActivity` loads `SDL2`, `openal` and the library of the game being started (`MainActivity.getLibraries()`). Single player and multiplayer share the `main` folder, so their modules have different names and do not collide.

The engines expect the game modules as files in the game folder. The app links them there from the native library directory (`GameFiles.linkModules`), which needs `useLegacyPackaging` so that the `.so` files are real files.

## Repository layout

```
android/app/src/main/
├── cpp/            CMake build of the three engines + the JNI glue (android_glue.c)
├── java/com/wolfcore/engine/
│   ├── LibraryActivity      home screen: data folder, one card per game, first-start access card
│   ├── GameSettingsActivity per-game settings
│   ├── SettingsActivity     app settings, logs, reset
│   ├── GuideActivity        where to get the game, install steps
│   ├── FolderPickerActivity built-in folder browser
│   ├── NavBar, Glyph        bottom bar with the sliding pill, the round icons
│   ├── MainActivity         the game screen (extends SDLActivity)
│   ├── TouchOverlay         sticks, move and look pads, buttons, layout editor
│   ├── GameKeyboard         the built-in keyboard (F-keys, arrows, Ctrl/Shift/Alt)
│   ├── ServersDialog, ServerFinder   join by address or find games on the Wi-Fi
│   ├── GameFiles            folders, module links, autoexec.cfg
│   ├── ConfigSync           config folder <-> engine folder
│   ├── AutoTune             "Smart setup"
│   ├── LogCapture           engine.log
│   └── Prefs, Ui, Dlg, Fullscreen
└── res/, assets/touch/    icons and the button images
scripts/
├── prepare.py          entry point of the build preparation
├── gen_sources.py      source lists from each engine's Makefile
├── patch_engine.py     the Android patches
└── fix_engine.py       the patches every platform needs
rust/launcher/          desktop launcher of Linux and Windows (Rust + Slint)
scripts/desktop/        servers menu drawn by the engine on Linux and Windows (F10), copied in by fix_engine.py
linux/, windows/        build scripts and the README of each zip
server/                 relay server for online play
```

## Build preparation

`prepare.py` runs for each engine:

1. `gen_sources.py` reads the engine `Makefile` and writes `sources_<engine>.cmake`: the client, renderer, shared and game-module source lists with their defines and include paths.
2. `patch_engine.py` applies the Android changes below.

Then it copies the SDL Java glue and zips the co-op mod data (`sp_pak_coop1.pk3`) into the app's assets.

## Engine patches

All patches are small and anchored on exact text, so the build stops when upstream changes underneath them.

| Patch | Why |
|---|---|
| `_exit` on quit | `exit()` runs destructors of the sound and GL libraries and faults on Android |
| Absolute menu cursor | SDL's mouse is relative, which made menus behave like a touchpad. The touch position is sent as the cursor position, with an offset when the widescreen fix centres the 4:3 menu |
| Crash handler | On SIGSEGV prints the fault address and a backtrace to logcat as `WCCRASH`, and ends the process instead of hanging |
| Stale pid file | After a crash the engine would try to open a desktop dialog. The check is skipped |
| Video mode `-2` | SDL cannot report a desktop size on Android; the engine now falls back to the custom size instead of 640x480 |
| Co-op fire sound (rtcwcoop) | Weapon fire sound and brass only played in one game type |
| Analog movement | The stick sends a continuous forward and side value, so a light push walks slowly; holding Run (sprint) always moves at full speed |
| Console command file | The app can send console commands to a running game (join a server, save, load) through a small file the engine polls |
| Texture upload wait (rtcwcoop) | On Adreno GPUs the loading screen could freeze; the engine waits for the GPU after each texture upload (`r_wcTexFinish`, `-1` automatic, `0` off, `1` always) |

## Settings and files

The engine runs in the app's private folder. `ConfigSync` mirrors the engine's own config files (`wolfconfig*.cfg`, `rtcwkey`) to `Documents/WolfCore-Engine/<game>/config` (SP and MP share the engine folder `main`, so their files are told apart by name):

- before a game starts, `ensure()` treats the `config` folder as the master copy (a deleted file resets that game), then `pull()` copies it into the engine folder;
- while playing (every ~20 s), when the app is paused and when it is closed, `push()` copies the engine's files back.

`GameFiles.writeAutoexec` writes `autoexec.cfg` on every start with the technical settings that must always hold on a phone (video mode, sound backend, default binds, the widescreen setting) and, only when a value was changed in the app or no config exists yet, the user-tunable ones (FPS limit, texture detail, field of view, volume). That keeps what you change inside the game menus from being overwritten.

Touch layouts are text files, one per game (`touch.layout`), written to the same `config` folders. A missing file is recreated from `TouchOverlay.defaults(game)`.

## Widescreen fix

The engines already contain a widescreen mode (`cg_fixedAspect`): `2` keeps the menus 4:3 in the middle and stretches only the background bars, scales the HUD correctly and widens the field of view. The app sets it per game. Because the menu is then centred, `CL_WolfCoreApplyUiMouse` maps the finger position into the centred 4:3 area.

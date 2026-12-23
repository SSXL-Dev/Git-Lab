<h1 align="center">SA:COOP UI ReDesign</h1>

<p align="center">A cleaner, faster in-game interface for SA:COOP on GTA San Andreas Android.</p>

<p align="center">
  <img src="https://img.shields.io/badge/SA%3ACOOP-0.3.6.1-2563EB" alt="SA:COOP 0.3.6.1">
  <img src="https://img.shields.io/badge/GTA_SA-Android_2.11.311-F97316" alt="GTA SA Android 2.11.311">
  <img src="https://img.shields.io/badge/arch-arm64--v8a-22C55E" alt="arm64-v8a">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-64748B" alt="MIT license"></a>
</p>

<p align="center"><b>English</b> · <a href="README.ar.md">العربية</a></p>

<p align="center"><img src="screenshots/hud.jpg" alt="MENU and VEHICLES buttons at the top of the game screen"></p>

## Highlights

- **MENU and VEHICLES** side by side at the top: the mod window and the vehicle showroom, one tap each.
- **Tabs in every window**: jump between Main, Skins, Animations and Cheats without going back.
- **Player badge** from P1 to P4, showing how many players are in the game.
- **Consistent design**: rounded cards, clear active states, red buttons for actions that end a session.
- **English interface**.

Only the interface changes. Gameplay and networking come from the original mod.

## Screenshots

| Host a game | Join a game |
|:---:|:---:|
| <img src="screenshots/host.jpg" alt="Host a game"> | <img src="screenshots/join.jpg" alt="Join a game"> |
| **Skins** | **Animations** |
| <img src="screenshots/skins.jpg" alt="Skins"> | <img src="screenshots/animations.jpg" alt="Animations"> |

<p align="center"><b>Cheats</b><br><img src="screenshots/cheats.jpg" width="50%" alt="Cheats"></p>

## Build

1. Open the **Actions** tab.
2. Select **Build**, then **Run workflow**.
3. Download `libcoop.zip` from the **Releases** page. It contains `libcoop.so`.

## Install

1. Start the game once and wait for the classic main menu. This creates the `mods` folder with `libcoop.so` inside.
2. Close the game.
3. Replace the old `libcoop.so` in this folder with the new one:

```
Android/data/com.rockstargames.gtasa/mods/
```

4. Start the game.

A new SA:COOP APK or a mod update from the launcher brings back the original file. Copy `libcoop.so` again after it.

## Credits

Built on [SA:COOP Android](https://github.com/Karimov-Akbar/sa-coop-android) by [Karimov-Akbar](https://github.com/Karimov-Akbar), released under the MIT license. This is an unofficial interface redesign.

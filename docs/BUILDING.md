# Building

The repository does not contain the engine sources. The build fetches them at fixed versions, applies the Android changes from `scripts/` and compiles everything with the NDK.

## With GitHub Actions (recommended)

Push to `main` (or run the **Build the Engine** workflow by hand; it has three jobs: Android, Linux, Windows). The APK is attached to the run as `WolfCore-Engine-Android-v<version>.apk`.

A release is published automatically. The first push to `main` with a new `VERSION` builds the APK, creates the tag `v<version>` and a GitHub pre-release (beta) titled "WolfCore Engine v<version>" with `WolfCore-Engine-Android-v<version>.apk` attached. Later pushes with the same version do nothing. Pushing a `v*` tag by hand, or creating the release in the GitHub app first, also works: the workflow then attaches the APK to it.

Before a new version, update `VERSION`, `CHANGELOG.md`, `docs/RELEASE-v<version>.md` (the release notes) and the `run-name` line in `.github/workflows/build.yml`. A tag must equal `v` + the content of `VERSION`.

## Windows

`windows/build.sh <rtcwcoop-dir> <iortcw-dir> <out-dir> <version>` cross-compiles the three engines on Ubuntu with `gcc-mingw-w64-x86-64` and friends (`PLATFORM=mingw32 ARCH=x86_64`), copies SDL2 and OpenAL from `code/libs/win64` and assembles the zip folder. The `windows` job in the workflow attaches `WolfCore-Engine-Windows-v<version>.zip` to the release. `WolfCore-Engine.exe` is a small C program (`windows/launcher.c`) that opens the launcher; the launcher is `windows/launcher.ps1` (Windows PowerShell + WinForms, nothing to install).

## Linux

`linux/build.sh <rtcwcoop-dir> <iortcw-dir> <out-dir> <version>` builds the three engines with their own Makefiles (needs `build-essential libsdl2-dev libopenal-dev libgl-dev zip`; the build is made quiet with `-w`, the warnings come from the engine sources) and assembles the folder that is zipped. The `linux` job in the workflow does this on Ubuntu 22.04 and attaches `WolfCore-Engine-Linux-v<version>.zip` to the release. The Android patches are not used there; only the co-op weapon sound fix is applied.

## Pinned versions

| Component | Version | Set in |
|---|---|---|
| rtcwcoop | commit `4bd1b6a46e7ea5a5a3a6019deba2fae2bc4b46c5` | `RTCW_REF` |
| iortcw (SP and MP) | commit `438e7d413b5f7277187c35b032eb0ef9093ae778` | `IORTCW_REF` |
| SDL2 | `release-2.30.9` | `SDL_REF` |
| OpenAL Soft | `1.23.1` | `OPENAL_REF` |
| Android NDK | `26.1.10909125` | `NDK_VERSION` |
| CMake | `3.22.1` | `app/build.gradle` |
| Gradle / AGP | 8.7 / 8.5.2 | workflow, `android/build.gradle` |

All are in `.github/workflows/build.yml`. Patches in `scripts/patch_engine.py` look for exact text in the engine sources and stop the build if it is missing, so after changing a ref you will see right away which patch needs an update.

## By hand

You need JDK 17, the Android SDK (platform 34, build-tools 34.0.0), NDK 26.1.10909125, CMake 3.22.1, Gradle 8.7 and Python 3.

The layout is the same as in the workflow: the rtcwcoop checkout is the working directory, the other sources live in `3rdparty/` and this repository in `touch/`.

```bash
git clone https://github.com/rtcwcoop/rtcwcoop.git work && cd work
git checkout 4bd1b6a46e7ea5a5a3a6019deba2fae2bc4b46c5
git clone https://github.com/iortcw/iortcw.git 3rdparty/iortcw
git -C 3rdparty/iortcw checkout 438e7d413b5f7277187c35b032eb0ef9093ae778
git clone --depth 1 --branch release-2.30.9 https://github.com/libsdl-org/SDL.git 3rdparty/SDL
git clone --depth 1 --branch 1.23.1 https://github.com/kcat/openal-soft.git 3rdparty/openal-soft
git clone <this repository> touch

python3 touch/scripts/prepare.py . touch 3rdparty/iortcw
gradle -p touch/android assembleRelease \
  -PrtcwcoopDir="$PWD" -PiortcwDir="$PWD/3rdparty/iortcw" \
  -Psdl2Dir="$PWD/3rdparty/SDL" -PopenalDir="$PWD/3rdparty/openal-soft"
```

The APK ends up in `touch/android/app/build/outputs/apk/release/`.

`prepare.py` writes generated files into the working tree (`sources_*.cmake`, the SDL Java glue under `app/src/main/java/org`, the co-op pack under `app/src/main/assets/coop`). They are listed in `.gitignore` and must not be committed.

## Signing

`android/app/wolfcore.keystore` is a fixed key that is committed on purpose, so that every build is signed the same and a new APK installs over the old one. It is not a secret and it is not meant for store releases. If you publish your own fork, generate your own key.

## If publishing the release fails (HTTP 403)

The builds still finish and all three files stay downloadable from the run page (Artifacts). To get them onto a release: create the release by hand (Releases > Draft a new release, new tag `v<version>` as in the `VERSION` file) and re-run the workflow. It then only uploads the files to that release. If the 403 stays, check Settings > Rules (a rule on tags can block the bot) and Settings > Actions > General (Workflow permissions: Read and write).

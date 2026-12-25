# Contributing

Bug reports, testing on other phones and pull requests are all welcome.

## Reporting bugs

Use the bug report form in the Issues tab and attach `engine.log` (in `Documents/WolfCore-Engine/<game>`). A crash trace shows up as lines starting with `WCCRASH`. Please include the game (SP, MP or co-op), the phone model and the Android version.

## Pull requests

- Keep a change focused on one thing.
- The app is plain Java without third-party libraries, and the UI is built in code. Follow the style of the surrounding files.
- Changes to the engines are not made in this repository. They are small patches applied at build time by `scripts/patch_engine.py`. Each patch fails the build if its anchor text is not found, so an upstream update is noticed immediately.
- Describe how you tested the change and on which device. If you could not build it, say so.
- Add a line to `CHANGELOG.md` under "Unreleased".

## Building

See [docs/BUILDING.md](docs/BUILDING.md).

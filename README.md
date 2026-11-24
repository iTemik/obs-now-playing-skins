# Now Playing - Widget: OBS plugin (VK Music, Yandex Music, Spotify and more)

**English** | [Русский](README.ru.md)

Shows your viewers the cover, artist and title of the track that is playing, and gives you a control
dock in OBS: player picker and ⏮ ⏯ ⏭.

The plugin takes the track from Windows media sessions (System Media Transport Controls). Browsers
(Chrome, Edge, Firefox: VK Music, Yandex Music, Spotify in any tab) and the Spotify / Yandex Music apps
publish music there. Nothing needs to be installed in the browser.

```
browser / Spotify / Yandex Music ──► Windows media sessions ──► plugin in OBS
                    ▲                                              │
                    └──────────── ⏮ ⏯ ⏭ ◄────── "Music" dock ◄─────┤ (only you see it)
                                                                   └──► "Music: now playing" source (viewers see it)
```

The plugin runs a small read-only local server inside OBS (overlay page, track, cover). It listens on
`127.0.0.1`, cannot be reached from other computers, accepts no commands, and websites open in your
browser cannot read its data. Details: [SECURITY.md](SECURITY.md).

## Appearance

In the properties of the "Music: now playing" source:
- **Theme:** Classic, Vikings, Forest, Elven, Glass, Corporate, Police, Retrowave, Neon, Outline.
  The first eight have a detailed variant marked "+" (Classic+, Vikings+…): planks, knotwork, runes and a shield with
  axes for the vikings; a light bar and badge for police; a sun, hills and a moving grid for retrowave;
  ornaments and animation for the others. Neon is glowing magenta and cyan tubes; Outline is a frame
  and a round cover in the Palette color. Themes are CSS and SVG drawn in code, one folder per
  theme in `data/skins/` (a new folder is a new theme), with no third-party fonts or images.
- **Minimal** theme (right after Classic in the list): one short line "Artist — Title" that scrolls
  when it does not fit, a bit taller than the text, progress as a thin line along the bottom edge. No
  cover, "+" variant, shape or visualizer; colors from the classic palette.
- **Shape:** rectangle, square (cover fills the background) or circle (round cover, progress as a ring,
  text below).
- **3× sharpness:** the page is always rendered three times larger and scaled down, so it stays sharp
  when you enlarge the source.
- **Background opacity** 0–100 %: text and cover stay opaque.
- **Own colors** (accent, background, text) instead of the theme colors.
- **Palette** for the Classic, Minimal and Outline themes: a list with color tiles in the source
  properties, in hue order: red, orange, gold, light yellow, green, mint, teal, blue, purple, pink,
  silver, gray, dark. Gold, light yellow, mint and silver are light cards with dark text. Classic and
  Minimal use one flat color; Classic+ uses a gradient (teal into navy, blue into indigo).
- **Own skins:** `.css` files in the skins folder show up in the Theme list by themselves, no need to
  change the plugin. See [docs/SKINS.md](docs/SKINS.md) and the template `data/skins/_template.css`;
  any built-in skin's `skin.css` (for example `data/skins/neon/skin.css`) is a good starting point.
- **Audio visualizer** (on/off), moving to the sound, in five styles: spectrum bars (bass, mids,
  highs), mirrored bars (growing up and down from a center line), an LED matrix (columns of square
  cells lit from the bottom, green to yellow to red), a waveform line (pulse) and fire waves (three smooth glowing layers,
  crimson, magenta and yellow, rising with the spectrum). Placement follows the shape: right of the text in the rectangle, a strip above the text
  in the square, rays around the cover (like a sun) in the circle. The browser source cannot hear the
  sound itself, so the plugin listens to an OBS audio source (Desktop audio by default), computes the
  spectrum and sends it to the overlay at `/api/audio`. Desktop audio also contains the game and
  alerts; for music only, add an "Application Audio Capture" source for the browser or player and pick
  it in "Visualizer listens to" (it may stay muted in the mixer so the music is not heard twice).
- **Background image:** PNG, JPEG, GIF, WebP or BMP up to 10 MB; remove it with a button, choose the
  layout (fill, fit, stretch, tile), move and zoom it. The plugin reads only the chosen file and serves
  it to the overlay from memory at `/background?id=…`; the server accepts no file paths.

## Install

Download an archive from [Releases](https://github.com/iTemik/obs-now-playing-skins/releases) (or build it
yourself, see "Build"). Each archive has install guides `obs-now-playing-skins-INSTALL.txt` (English) and
`obs-now-playing-skins-INSTALL-ru.txt` (Russian).

| Archive | OBS | Extract into |
|---|---|---|
| `obs-now-playing-skins-<version>-windows-x64.zip` | 33 and newer | `C:\ProgramData\obs-studio\plugins` (portable OBS: the `plugins` folder in its folder) |
| `obs-now-playing-skins-<version>-windows-x64-legacy.zip` | 30–32 | `C:\Program Files\obs-studio` (portable OBS: its folder) |

Since OBS 33, plugins in `C:\Program Files\obs-studio\obs-plugins` are legacy: they still work but are
marked "Legacy" in the Plugin Manager, and OBS 34 will not load them
([obsproject.com/kb/legacy-plugin-locations](https://obsproject.com/kb/legacy-plugin-locations)).
New layout: `plugins\obs-now-playing-skins\obs-now-playing-skins.dll` and `plugins\obs-now-playing-skins\data\…`.

Guides: [`packaging/INSTALL.en.txt`](packaging/INSTALL.en.txt) (OBS 33+) and
[`packaging/INSTALL-legacy.en.txt`](packaging/INSTALL-legacy.en.txt) (OBS 30–32).

## How it works

- `src/smtc.cpp` reads `GlobalSystemMediaTransportControlsSessionManager` sessions once a second
  (C++/WinRT): title, artist, album, cover, status, position. Each session is a separate player with
  id `sys:<AppUserModelId>`; the dock buttons call `TryPlay/Pause/SkipNext…`.
- "Player" in the dock: "Auto" (the playing player; if several play, the one started last) or one
  specific app. "Hide…" removes ticked apps from "Auto" (for example the browser with YouTube). The
  choice and the hidden list are stored in `settings.json` in the plugin's settings folder.
- A browser gives Windows only one tab with media, so keep YouTube and music in different browsers.
- The source wraps the built-in OBS Browser Source showing `http://127.0.0.1:8765/overlay`.
  The look is defined in `data/web/` (the card: overlay.html, overlay.css, overlay.js, viz.js) and
  `data/skins/` (the themes).

## Build

### Windows: build and install archives

You need Visual Studio 2022 ("Desktop development with C++" + Windows 11 SDK) and CMake 3.28+.
On the first configure CMake downloads the OBS sources, obs-deps and Qt6 by itself.

```
cmake --preset windows-x64
cmake --build --preset windows-x64-package
```

This makes two archives in `release/` (see "Install"): `obs-now-playing-skins-<version>-windows-x64.zip` for
OBS 33+ and `obs-now-playing-skins-<version>-windows-x64-legacy.zip` for OBS 30–32. CPack builds the second one
from the install rules; `packaging/make-packages.cmake` builds the first one from the same files.
In VS Code (CMake Tools) pick the build preset "Windows x64: package".

Install straight into OBS without an archive, in the legacy layout (OBS closed, console as
administrator; for OBS 33+ prefer the archive):

```
cmake --install build_x64 --config RelWithDebInfo --prefix "C:/Program Files/obs-studio"
```

### Tests

The logic that does not need OBS (`src/core`: player state, JSON, HTTP server, audio analysis) and
the overlay page are covered by tests. Every test also fails if it leaks memory, and `perf` checks
the speed of the hot paths and that memory does not grow over a long run.

The tests are part of the plugin project: after configuring a preset they show up in VS Code
(CMake Tools, Testing view) and in Visual Studio (Test Explorer), and run with
`ctest --preset windows-x64`. Without OBS, Qt or the Windows SDK they also build on their own
(CMake and a C++17 compiler; Node.js for the page tests):

```
cmake -S tests -B build-tests
cmake --build build-tests --config Release
ctest --test-dir build-tests -C Release --output-on-failure
```

How to propose changes: [CONTRIBUTING.md](CONTRIBUTING.md). Repository settings:
[docs/MAINTAINING.md](docs/MAINTAINING.md). Feature list:
[docs/FEATURES.md](docs/FEATURES.md); pre-release review plan: [docs/REVIEW-PLAN.md](docs/REVIEW-PLAN.md). Changes: [CHANGELOG.md](CHANGELOG.md).

### CI

The project is based on [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate).
Builds for Windows and Ubuntu, tests (Linux with ASan/UBSan, Windows MSVC), format checks and
CodeQL run in GitHub Actions on every pull request and push to `main`; a tag like `0.1.0` creates a
draft release with `SHA256SUMS.txt` and a build provenance attestation.

Locally on Ubuntu: `sudo apt install libobs-dev qt6-base-dev cmake ninja-build`, then
`cmake -S . -B build && cmake --build build`.

HTTP server: [cpp-httplib](https://github.com/yhirose/cpp-httplib) (MIT), in `deps/httplib`
(version and SHA-256 in `deps/httplib/README.md`).

## License

The plugin is free and open source: [GNU GPL version 2 or later](LICENSE), the same as OBS Studio.
Anyone can use it anywhere, including on paid and commercial streams, with no limits and no fees.
You may also change the code and share your own versions; the one condition is that if you
distribute a changed version, you publish its source code under the same license.

Third-party components and their licenses: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
"VK", "Yandex Music", "Spotify" and "OBS" are trademarks of their owners; this project is not
affiliated with them.

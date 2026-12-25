# Now Playing - Widget: OBS plugin (VK Music, Yandex Music, Spotify and more)

**English** | [Русский](README.ru.md)

Shows your viewers the cover, artist and title of the track that is playing, and gives you a "Music"
dock in OBS: player picker and ⏮ ⏯ ⏭.

**The main goal is an easy start.** Unpack one archive, restart OBS, add one source, and the card
already looks good. No browser extension, no extra apps, no accounts or tokens. Themes and settings
are there if you want them, but when easy setup and one more feature pull in different directions,
easy setup wins.

<table>
<tr>
<td align="center"><img src="docs/media/classic-en.gif" width="480" alt="Classic+ · rectangle · visualizer"><br><sub>Classic+ · rectangle · visualizer</sub></td>
<td align="center"><img src="docs/media/vikings-en.gif" width="300" alt="Vikings+ · square · visualizer"><br><sub>Vikings+ · square · visualizer</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/media/neon-en.gif" width="300" alt="Neon · circle · visualizer"><br><sub>Neon · circle · visualizer</sub></td>
<td align="center"><img src="docs/media/minimal.gif" width="400" alt="Minimal · one line"><br><sub>Minimal · one line</sub></td>
</tr>
</table>

The track comes from Windows media controls: browsers (Chrome, Edge, Firefox: VK Music, Yandex Music,
Spotify in any tab) and the Spotify and Yandex Music apps publish music there. Nothing needs to be
installed in the browser.

```
browser / Spotify / Yandex Music ──► Windows media controls ──► plugin in OBS
                    ▲                                              │
                    └──────────── ⏮ ⏯ ⏭ ◄──── "Music" dock ◄──────┤ (only you see it)
                                                                   └──► "Music: now playing" source (viewers see it)
```

## Heads-up: this is vibe-coded

Almost all of the code was written by an AI, so don't expect great engineering or polish. Sometimes
you just need a handy tool and lack the resources to make it perfect: this is that compromise.

## Features

- **Themes:** Classic, Minimal (one line), Vikings, Forest, Elven, Glass, Corporate, Police,
  Retrowave, Neon, Outline. Many have a detailed "+" variant with drawings and animation.
- **Shape:** rectangle, square or circle.
- **Colors:** a 13-color palette, own colors, background opacity, own background image.
- **Audio visualizer:** five styles that move with the music.
- **Own skins:** drop a `.css` file into the skins folder and it shows up in the Theme list
  ([docs/SKINS.md](docs/SKINS.md)).

Full list: [docs/FEATURES.md](docs/FEATURES.md).

## Install

Download an archive from [Releases](https://github.com/iTemik/obs-now-playing-skins/releases) and
unpack it:

<img src="docs/media/install-en.gif" width="720" alt="Install: unpack the archive into the OBS plugins folder, restart OBS, add the source">

| Archive | OBS | Unpack into |
|---|---|---|
| `obs-now-playing-skins-<version>-windows-x64.zip` | 33 and newer | `C:\ProgramData\obs-studio\plugins` |
| `obs-now-playing-skins-<version>-windows-x64-legacy.zip` | 30–32 | `C:\Program Files\obs-studio` |

Portable OBS: the `plugins` folder in its folder (or the OBS folder itself for the legacy archive).
Step-by-step guide: in the archive and in [`packaging/INSTALL.en.txt`](packaging/INSTALL.en.txt).

## Security

The plugin runs a small read-only server inside OBS on `127.0.0.1`: it is not reachable from outside,
takes no commands, and websites in the browser cannot read its data. Details: [SECURITY.md](SECURITY.md).

## Build

You need Visual Studio 2022 ("Desktop development with C++" + Windows 11 SDK) and CMake 3.28+.
CMake downloads OBS, obs-deps and Qt6 by itself.

```
cmake --preset windows-x64
cmake --build --preset windows-x64-package
```

Both archives land in `release/`. Tests: `ctest --preset windows-x64`. How to build the tests without
OBS and how to propose changes: [CONTRIBUTING.md](CONTRIBUTING.md).

## License

The plugin is free software: [GNU GPL version 2 or later](LICENSE), like OBS Studio. Anyone can use
it anywhere, including commercial streams. If you distribute a changed version, publish its source
code under the same license.

Third-party components: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). "VK", "Yandex Music",
"Spotify" and "OBS" are trademarks of their owners; this project is not affiliated with them.

## Support the project

These days someone who knows how could make a plugin like this for about $20, and there are plenty
of free alternatives, so it's odd to charge for it. But if the project saved you time or earned you
money, you can support it with a [donation](https://www.donationalerts.com/r/goshtyt).

## Contact

If you want to work together or collaborate on something, write to me at [temik.party@gmail.com](mailto:temik.party@gmail.com).

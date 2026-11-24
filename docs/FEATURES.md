# Features

Now Playing - Widget (`obs-now-playing-skins`), version 0.28.x. Windows, OBS 30 and newer.

## Track source

- Reads the playing track from Windows media sessions (System Media Transport Controls): title,
  artist, album, cover, play/pause state, position and duration. Polled once a second.
- Works with any browser tab that publishes media (VK Music, Yandex Music, Spotify Web, YouTube and
  any other site in Chrome, Edge, Firefox) and desktop players (Spotify, Yandex Music apps).
  Nothing to install in the browser.
- Each app is a separate player (`sys:<AppUserModelId>`), shown by a friendly name (Google Chrome,
  Spotify, Yandex Music, Yandex Browser...); service name shown for Spotify and Yandex Music.
- Reconnects automatically if the Windows media service fails (for example after an Explorer restart).

## "Music" dock (only the streamer sees it)

- Current track: title, artist and paused state.
- Previous / Play-Pause / Next buttons that control the selected player.
- "Player" picker: Auto (a playing player wins; if several play, the one started last) or one pinned
  app; apps that are not running are marked.
- "Hide…": players hidden from Auto (for example the browser with YouTube).
- Choice and hidden list are saved in `settings.json` in the plugin config folder.

## "Music: now playing" source (viewers see it)

- Wraps the OBS Browser Source showing the plugin's own overlay page; rendered at 3× and scaled down,
  so it stays sharp when enlarged.
- Card with cover, artist, title, service label and progress; long text scrolls (marquee).
- Options: hide when paused, show progress bar, demo card for positioning.
- Card language follows the OBS UI language (English, Russian).

### Themes

- Classic, Minimal, Vikings, Forest, Elven, Glass, Corporate, Police, Retrowave.
- Detailed "+" variant for every theme except Minimal: ornaments, drawings and animation
  (Viking planks, knotwork, runes, shield with axes; police light bar and badge; retrowave sun, hills
  and moving grid; others with their own ornaments). All drawn in CSS/SVG, no external fonts or images.
- Minimal: one line "Artist — Title", scrolls when long, progress as a thin line along the bottom.

### Shapes

- Rectangle, square (cover as the background) and circle (round cover, progress as a ring, text
  below). Changing shape resizes the browser source once to fit.

### Colors

- Palette for Classic and Minimal, in hue order: red, orange, gold, light yellow, green, mint, teal,
  blue, purple, pink, silver, gray, dark (light yellow, mint and silver are light cards with dark
  text). Color tiles shown next to each item in the properties list.
- Background opacity 0–100 % (text and cover stay opaque).
- Own colors: accent, background, text.

### Background image

- PNG, JPEG, GIF, WebP or BMP up to 10 MB; remove button.
- Layout: fill (crop), fit, stretch, tile; horizontal and vertical focus; zoom 100–400 %.

### Audio visualizer

- On/off per source; styles: spectrum bars, mirrored bars, LED matrix, waveform line, fire waves.
- Placement follows the shape: right of the text (rectangle), strip above the text (square), rays
  around the cover (circle).
- Listens to an OBS audio source: Desktop Audio by default (works even when muted in the mixer), or
  any source such as Application Audio Capture for music only.

### Built-in skins

- One folder per skin in `data/skins/<id>/`: `skin.css` with a header (name, order, palette, shapes,
  visualizer, one line, size) and `art.html` for the "+" variant. The plugin reads them at load,
  puts them into the overlay page and builds the Theme list from them: a new folder is a new skin.

### Own skins

- Any `.css` file in the user skins folder (OBS plugin_config) or the plugin's `data/skins/_examples` shows up
  in the Theme list as "Own: <name>"; files starting with `_` are hidden.
- In `data/skins/_examples`: template `_template.css` and examples `neon.css` (own colors) and `outline.css` (colored by the
  Palette list); "Open own skins folder" and "Rescan skins folder" buttons. Guide: docs/SKINS.md.
- An own skin keeps its own colors; with `palette: yes` in its header (base classic or minimal) the
  Palette list colors it.

## Local server and security

- Read-only HTTP server inside OBS on `127.0.0.1:8765`: `/overlay`, `/api/state`, `/api/audio` (SSE),
  `/cover`, `/background`.
- Not reachable from other computers; websites in the streamer's browser cannot read it (no CORS,
  Origin / Sec-Fetch-Site checks, Host check against DNS rebinding); GET/HEAD only; strict CSP;
  covers and images type-checked from their bytes; exclusive port bind.
- No outgoing connections, no telemetry, no browser data access.

## Packaging and development

- Two Windows packages: OBS 33+ plugin layout (`ProgramData\obs-studio\plugins`) and legacy layout
  for OBS 30–32; English and Russian install guides inside.
- Unit tests for the OBS-independent core (state, JSON, HTTP server, audio analysis, URL building,
  skins) with a memory-leak check in every test and perf tests; overlay page tests with Node.
- Tests visible in VS Code (CMake Tools) and Visual Studio (Test Explorer).
- Free and open source, GPL-2.0-or-later.

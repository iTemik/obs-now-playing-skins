# Features

Now Playing Skins (`obs-now-playing-skins`), shown in OBS as **Now Playing Widget**. Windows, OBS 30 and newer.

## Where the track comes from

- Reads the playing track from Windows media sessions (System Media Transport Controls): title,
  artist, album, cover, play/pause state, position and duration. Polled once a second.
- Works with any browser tab that publishes media (VK Music, Yandex Music, Spotify Web, YouTube and
  any other site in Chrome, Edge, Firefox) and desktop players (Spotify, Yandex Music apps).
  Nothing to install in the browser.
- Each app is a separate player (`sys:<AppUserModelId>`), shown by a friendly name (Google Chrome,
  Spotify, Yandex Music, Yandex Browser...); service name shown for Spotify and Yandex Music.
- Reconnects automatically if the Windows media service fails (for example after an Explorer restart).

## "Now Playing Widget" source (viewers see it)

- Card with cover, artist, title, service label and progress; long text scrolls (marquee).
- Options: hide when paused, show progress bar, demo card for positioning.

### Themes

- Classic, Minimal, Vikings, Forest, Elven, Glass, Corporate, Police, Retrowave, Neon, Outline.
- A detailed "+" variant with drawings and animation for all but Minimal, Neon and Outline.
- Minimal: one line "Artist — Title" with a thin progress line.

### Shapes

- Rectangle, square (cover as the background) and circle (round cover, progress as a ring, text
  below). Changing shape resizes the browser source once to fit.

### Colors

- Palette of 13 colors for Classic, Minimal and Outline, shown as color tiles in the list.
- Readable text: a thin shadow appears only when the text does not stand out. In the square the pane
  over the cover is as transparent as the cover allows, whatever the background opacity is.
- Circle and Glass follow the game: twice a second the plugin measures how light the picture below the
  source is, and the page keeps the panes as clear as that allows. Not measured: a source with a crop, a
  filter or a scale filter, and HDR. Then Glass is half smoked and the circle uses Background opacity.
- Background opacity, and own accent, background and text colors for any skin.

### Background image

- PNG, JPEG, GIF, WebP or BMP up to 10 MB; remove button.
- Layout: fill (crop), fit, stretch, tile; horizontal and vertical focus; zoom 100–1000 %. With fill (always on Minimal) zoom and the offsets pick any part of a large picture.

### Audio visualizer

- Five styles (bars, mirrored bars, LED matrix, waveform, fire) that follow the shape.
- LED gets a dark screen only as opaque as the card color needs; none on dark cards.
- Listens to Desktop Audio or any OBS audio source.

### Skins

- Each built-in skin is a folder in `data/skins`; a new folder is a new skin.
- Own skins: a `.css` file in the user skins folder shows up as "Own: <name>"; template, "Open own
  skins folder" and "Rescan skins folder" buttons. Guide: [SKINS.md](SKINS.md).

## Experimental

### "Music" dock (only the streamer sees it)

- Current track: title, artist and paused state.
- Previous / Play-Pause / Next buttons that control the selected player.
- "Player" picker: Auto (a playing player wins; if several play, the one started last) or one pinned
  app; apps that are not running are marked.
- "Hide…": players hidden from Auto (for example the browser with YouTube).
- Choice and hidden list are saved in `settings.json` in the plugin config folder.

## Local server and security

- Read-only HTTP server inside OBS on `127.0.0.1:8765`: `/overlay`, `/api/state`, `/api/audio` (SSE),
  `/api/scene` (two gray levels), `/cover`, `/background`.
- Not reachable from other computers; websites in the streamer's browser cannot read it (no CORS,
  Origin / Sec-Fetch-Site checks, Host check against DNS rebinding); GET/HEAD only; strict CSP;
  covers and images type-checked from their bytes; exclusive port bind.
- No outgoing connections, no telemetry, no browser data access.

## Packaging and development

- Windows installer (English and Russian): one copy in `ProgramData` for OBS 30 and newer, removes a copy
  in the OBS folder, updates and uninstalls; settings and own skins stay.
- Two Windows archives, also for portable OBS: OBS 33+ plugin layout (`ProgramData\obs-studio\plugins`) and legacy layout
  for OBS 30–32; English and Russian install guides inside.
- Unit tests for the OBS-independent core (state, JSON, HTTP server, audio analysis, URL building,
  skins) with a memory-leak check in every test and perf tests; overlay page tests with Node.
- Tests visible in VS Code (CMake Tools) and Visual Studio (Test Explorer).
- Free and open source, GPL-2.0-or-later.

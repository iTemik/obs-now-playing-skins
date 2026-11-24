# Changelog

The plugin version lives in one place: `"version"` in `buildspec.json`
(from there it goes into CMake, `PLUGIN_VERSION`, the OBS log and the `release/*.zip` names).
Scheme: [SemVer](https://semver.org/), MAJOR.MINOR.PATCH.

## 0.36.2 — 2026-11-24
- One install guide for both archives: `packaging/INSTALL.en.txt` / `INSTALL.ru.txt` cover OBS 33+
  (section A) and OBS 30–32 (section B, the "-legacy" archive); the `INSTALL-legacy` guides are gone
  and both zips ship the same guides. The theme list in the guides now has Neon and Outline.

## 0.36.1 — 2026-11-24
- docs/SKINS.md rewritten shorter: make an own skin in three steps, one header table, a few notes,
  then the built-in skin folders.
- docs/FEATURES.md: the "Music" dock is under a new "Experimental" section; shorter Colors, Themes and
  visualizer parts; Neon and Outline listed; the out-of-date version line and two implementation
  notes removed.

## 0.36.0 — 2026-11-24
- The overlay page is split into four files in `data/web`: `overlay.html` (only the markup, 35
  lines), `overlay.css` (card, palette, shapes, visualizer layout), `overlay.js` (reads the URL, shows
  the track; the list of URL parameters is at its top) and `viz.js` (the visualizer). The plugin joins
  them into one page when it loads (`include_page_parts`), as it does with the skins, so the page
  viewers get, the server and the security policy are the same. Checked pixel by pixel against
  0.35.0 (212 combinations).

## 0.35.0 — 2026-11-24
- Neon and Outline are built-in skins now, `data/skins/neon/` and `data/skins/outline/`, listed as
  "Neon" and "Outline" after Retrowave (no "+" variant). Outline takes the Palette list like Classic.
  They look the same as the old "Own: Neon" / "Own: Outline" (checked pixel by pixel). A source that used "Own: Neon" or "Own: Outline"
  needs Neon or Outline picked again.
- `data/skins/_examples` is gone: the template is `data/skins/_template.css` again, and own skins are
  read only from the user's skins folder.

## 0.34.2 — 2026-11-24
- The template and the example own skins (`_template.css`, `neon.css`, `outline.css`) moved from
  `data/skins` to `data/skins/_examples`, so `data/skins` holds only the built-in skin folders. The
  `_` keeps the folder out of the built-in skins; the examples are still listed as "Own: Neon" and
  "Own: Outline", and the template is still copied into a new user skins folder.

## 0.34.1 — 2026-11-24
- Removed `docs/REVIEW-AI-2026-11-24.md` and the README links to it; the fixes it led to are listed
  under 0.29.1. The review plan stays in `docs/REVIEW-PLAN.md`.

## 0.34.0 — 2026-11-24
- Built-in skins live in folders: `data/skins/<id>/skin.css` and, for the "+" variant, `art.html`.
  The plugin reads them when it loads, puts them into the overlay page and builds the Theme list from
  them, so a new skin is a new folder, with no C++ or page changes. What a skin can do (palette,
  shapes, visualizer, one line, strip size, place in the list) is in the header of its skin.css; the
  `kSkins` / `kSkinCaps` tables and the page's `SKINS` / `CAPS` are gone. The page draws what the
  plugin sends (it no longer checks the skin's capabilities itself); minimal's one line is `?line=1`.
  Skin and theme ids are unchanged, so scene collections keep working. Every skin, shape, detail,
  visualizer and color combination was checked pixel by pixel against 0.33.0: the cards look the same.
- The page's shape and visualizer rules start with `:root` (`:root[data-shape="square"] .card`), so
  the skins, which now come after them, cannot break a shape by accident. An own skin that changes a
  shape's layout with a plain `[data-shape="square"] .card` needs `:root` in front now (docs/SKINS.md).
- Police and Retrowave lost a `--panel` color that never applied (the page's default always won).
- Visualizer styles are one `STYLES` table on the page (style → line and circle drawing) instead of
  two if-chains; adding a style is two functions and one line.
- docs/SKINS.md describes built-in skin folders, and how to start an own skin from a built-in one.

## 0.33.0 — 2026-11-24
- macOS removed from the build until someone asks for it: it came from obs-plugintemplate and was
  never tested, and the plugin reads the Windows media controls, so a Mac build showed nothing.
  Removed `cmake/macos`, the macOS presets, the macOS hashes in `buildspec.json`, the macOS CI job,
  code signing and notarization, and `.pkg` files in releases. CMake on a Mac now stops with a clear
  message. `platformConfig.macos.bundleId` stays in `buildspec.json` because the template's
  `bootstrap.cmake` reads it. Linux stays for the tests.

## 0.32.0 — 2026-11-24
- Own skins can use the palette: `palette: yes` in the skin header (base `classic` or `minimal`)
  shows the Palette list for the skin and colors it; the skin then uses `var(--accent)`, `var(--fg)`,
  `var(--palette-card)`, `var(--palette-card-from)` and `var(--palette-card-to)`. Without it a skin
  keeps its own colors, as in 0.31.5.
- New example skin `outline.css`: a frame and round cover colored by the palette.

## 0.31.5 — 2026-11-24
- Own skins no longer get the palette, and the Palette list is hidden for them: a skin sets its own
  colors, so the palette either did nothing (Neon) or mixed with the skin's colors. This takes back
  the 0.30.0 change that showed the list for own skins on classic or minimal.
- The plugin now always sends the palette color for classic and minimal, blue too, and the page
  applies only the color it gets (replaces the 0.31.3 default on the page).

## 0.31.4 — 2026-11-24
- The Palette list is hidden in the source properties while "Own colors" is on: own colors replace
  everything the palette sets (accent, card and text), so the list had no effect.

## 0.31.3 — 2026-11-24
- Fix: the blue palette color (the default) showed the old near-black card in OBS. The plugin leaves
  the default color out of the overlay URL, and the page did not apply any palette then; now no or an
  unknown `?palette=` means blue on the skins that use the palette (also own skins on those skins).

## 0.31.2 — 2026-11-24
- Classic+ palette gradient in three shades: a lighter shade of the color, then the Classic color
  over the middle half of the card, then the darker shade. Gray and dark no longer look alike.

## 0.31.1 — 2026-11-24
- Stronger Classic+ palette gradient: a darker second shade for every color, reached sooner across
  the card. Classic and Minimal are unchanged.

## 0.31.0 — 2026-11-24
- Palette revised: every palette color has its own saturated card color instead of a mix into a dark
  blue-gray base, so red is red, gold is golden and blue and teal no longer look alike. Classic (and
  Minimal) is one flat color; Classic+ is a gradient into a second shade (teal into navy, blue into
  indigo). Gold is now a light golden card with dark text, like light yellow, mint and silver.
  Labels and progress use a light tint of the color. The color tiles in the Palette list show the
  card color with the accent.

## 0.30.1 — 2026-11-24
- CI runs the tests (Linux ASan/UBSan, Windows MSVC, overlay page tests) on pull requests and before
  a release; tagged releases get `SHA256SUMS.txt` and a build provenance attestation; the Windows
  package step builds both archives with CPack. New CodeQL and OpenSSF Scorecard workflows,
  dependabot, CODEOWNERS, issue and pull request templates.

## 0.30.0 — 2026-11-24
- Own skins drawn on the minimal skin show only the settings that have an effect: no Shape and no
  visualizer settings in the source properties, and the source gets the one-line size of the minimal
  skin when such a skin is picked (as for the built-in minimal).
- Own skins drawn on the classic or minimal skin show the Palette list (the palette always applied
  to them, but the list was hidden).
- Smoother, cheaper visualizer: the overlay no longer rebuilds gradients and arrays every frame, sets
  the LED cell colors once per style, and sorts the fire wave points once instead of every frame;
  the picture is the same. The plugin's audio analysis keeps its FFT and band tables and buffers
  (about twice as fast), and each `/api/audio` stream checks its source by id.
- Internal: one skin capability table (detailed, palette, shape, visualizer) in
  `src/core/overlay-url.hpp` (`kSkinCaps`, `skin_caps()`) and `CAPS` in the overlay page, instead of
  checks for "minimal" in many places; the page tests check that the two match.

## 0.29.1 — 2026-11-24
Fixes from the AI review (report: `docs/REVIEW-AI-2026-11-24.md`, removed in 0.34.1).
- Security: the dock shows track texts as plain text; a website could put HTML (and remote
  `file://` images) into the dock through the track title.
- No crash when the audio source of the visualizer goes away together with the widget source
  (scene collection switch, exit).
- OBS no longer hangs on exit when a player app stops responding: Windows media calls time out
  after 2 s.
- Covers: a new track never shows the previous track's cover (unique cover URLs; the cover is read
  again for a few seconds after a track change).
- If port 8765 is taken by another program, the source stays empty instead of showing that
  program's page.
- The background image is read again only when the file changes, not on every property change
  (the page no longer reloads while you move a slider). `/api/state` field `tabId` is `playerId`.
- Internal simplifications: shared helpers (`src/core/text.hpp`), fewer copies, page tests check the
  page's lists against the C++ tables.

## 0.29.0 — 2026-11-24
- One name per thing everywhere (UI, docs, code, settings): see the new `docs/GLOSSARY.md`.
  - The dock's "Source" list is now **Player** ("Плеер"), so it is not confused with OBS sources.
  - The "Color" list of the classic and minimal themes is now **Palette** ("Палитра").
  - Code: `Style` → `Theme`, `tint` → `palette`, user skin → own skin, mode → player choice,
    excluded → hidden players, `bg_id` → `source_id`, `tint-icons.cpp` → `palette-icons.cpp`.
  - Overlay URL: `?tint=` → `?palette=`, `?detail=rich` → `?detailed=1`; cover URL
    `/cover?tab=` → `/cover?player=`.
- **Saved settings were renamed** (no conversion: the plugin is not published yet): source settings
  `style` → `theme` (own skins `user:Name` → `own:Name`) and `tint` → `palette`; dock
  `settings.json` keys `source_mode` → `player` and `excluded_players` → `hidden_players`. Existing
  sources fall back to the Classic theme and blue palette color once, and the dock to Auto with no
  hidden players.

## 0.28.1 — 2026-11-24
- Cleanup before the pre-release review. Removed the conversions of settings saved by old versions
  (the 0.11–0.15 "theme" / "detail" / "skin" settings, pre-0.14.2 source heights, "light" →
  "silver" from 0.25, the pre-0.7 accent color): the plugin has not been published, so only
  development scenes had them. A source saved by such a version now opens with default values for
  those settings.
- Removed `docs/REVIEW-2026-11.md` (the 0.7.0 review report; the findings are in SECURITY.md and in
  this changelog) and the unused `build-aux/run-swift-format` from the plugin template.
- New `docs/FEATURES.md` (feature list) and `docs/REVIEW-PLAN.md` (pre-release review plan).

## 0.28.0 — 2026-11-22
- The fire visualizer is reworked into **fire waves**: three smooth filled wave layers, one over the
  other (crimson at the back, magenta in the middle, orange-yellow in front) with a soft glow,
  instead of the flickering flame grid. Each layer follows the spectrum at its own pace and sways a
  little, so the crests do not line up. Works in all three shapes; in the circle the waves stand on
  the ring around the cover.
- Circle with a visualizer: the cover is smaller (180 px ring instead of 240 px) and the rays get
  about twice the room around it (up to ~50 px instead of 22 px). The source size stays the same;
  the circle without a visualizer is unchanged.

## 0.27.0 — 2026-11-22
- Two new visualizer styles. **Mirrored bars**: bars grow up and down from a center line by the same
  amount; in the circle, rays grow both ways from a ring around the cover. **LED matrix**: columns of
  square cells lit from the bottom, green, then yellow, red at the top, unlit cells faintly visible
  and the peak of each column lingering as one lit cell; in the circle, each ray is a row of cells.

## 0.26.0 — 2026-11-22
- Classic palette in hue order: red, orange, gold, light yellow, green, mint, teal, blue, purple, pink,
  silver, gray, dark. Look-alike colors are further apart: orange is purer, gold deeper, light yellow
  is a lemon card with a dark olive accent; green is a leaf green and mint a pale aqua-mint card.
- "Light" is renamed "Silver" (a cooler, slightly metallic light gray); sources that had "Light" get
  "Silver" when loaded.
- Minimal comes right after Classic / Classic+ in the theme list, and a long line scrolls again
  (like the other themes) instead of ending with "…".

## 0.25.2 — 2026-11-22
- Minimal theme: the progress line is twice as thick (4 px), with a bit more room under the text.

## 0.25.1 — 2026-11-22
- Minimal theme: the colored dot is gone; progress is a thin accent line along the bottom edge
  ("Show progress" turns it off, the setting is visible again for this theme).

## 0.25.0 — 2026-11-22
- New **Minimal** theme: one short line "Artist — Title" with a small colored dot, a bit taller than
  the text (source size 312x42, set once when you pick it). No cover, label, progress bar, animation,
  scrolling text (a long line ends with "…"), "+" variant, shape or visualizer; those settings are
  hidden while it is picked. Colors come from the classic palette. Own skins can use `base: minimal`.
- Five more color schemes for the classic (and minimal) theme: Mint, Gray, Dark, Light and Light
  yellow. Mint, Light and Light yellow are light cards with dark text. The color tiles in the source
  properties show each scheme's own card color.

## 0.24.1 — 2026-11-22
- Tests build with MSVC: a variable in `test_audio_viz.cpp` was named `far`, a macro in the Windows
  headers.

## 0.24.0 — 2026-11-22
- Tests are part of the plugin project (`ENABLE_TESTS`, on by default): VS Code (CMake Tools) and
  Visual Studio find them, `ctest --preset windows-x64` runs them. `.vscode/settings.json` turns on
  the CMake presets and the Testing view. `tests/` still builds on its own.
- Every test is also a leak check: the test programs count heap blocks and a test that leaves any
  behind fails, with MSVC too.
- New `perf` test: speed of the audio push and analysis, the state JSON and a server request against
  generous budgets, and flat memory over long runs (hours of sound, thousands of track changes,
  reconnecting visualizer streams).
- Build: the `vkm` names are gone (`nowplaying_core`, `NOWPLAYING_SANITIZE`, `CPACK_NOWPLAYING_*`).

## 0.23.0 — 2026-11-22
- New internal ids: source type `now_playing_widget`, dock `now-playing-widget-dock`. Sources and the
  dock from older versions are not recognized: reinstall cleanly and add the source again.
- Code: the C++ namespace is `nowplaying`.

## 0.22.1 — 2026-11-22
- The name OBS shows for the plugin is now "Now Playing - Widget" (the plugin reports it with
  `obs_module_name`; also in the README and install guide titles). Files and folders keep the
  name obs-now-playing-skins.

## 0.22.0 — 2026-11-22
- The plugin is renamed **obs-now-playing-skins**: it works with any player that shows up in Windows
  media controls (VK Music, Yandex Music, Spotify and others). New names of the DLL, the plugin and data
  folders, the archives (`obs-now-playing-skins-<version>-windows-x64[-legacy].zip`), the install
  guides and the repository link (github.com/iTemik/obs-now-playing-skins).

## 0.21.1 — 2026-11-22
- Visualizer: "Desktop audio (default)" now works the same as picking the device by hand. The
  mixer's mute button no longer stops the visualizer (Desktop audio is often kept muted in OBS);
  if "Desktop Audio" is not set in Settings > Audio, "Desktop Audio 2" is used. The OBS log says
  which source the visualizer listens to.
- The visualizer settings sit right under "Shape" in the source properties.
- The "Smooth waves" style is removed; a source that had it shows spectrum bars.
- "Nordic vikings" theme renamed to "Vikings".

## 0.21.0 — 2026-11-21
- Audio visualizer: a new "Audio visualizer" checkbox in the source properties. It moves to the sound
  in one of three styles: spectrum bars (bass, mids, highs), a waveform line (pulse) and
  fire (flames rising from the spectrum: bass on the left, highs on the right; louder bands burn
  higher; in the circle the flames go around the cover).
- Placement follows the shape: right of the text in the rectangle, a strip above the text in the
  square, rays around the cover (like a sun) in the circle. Turning it on in the circle raises the
  default source height from 390 to 420 so the rays fit (a height set by hand is kept).
- Sound source: the browser source cannot hear the sound, so the plugin taps an OBS audio source
  ("Visualizer listens to": Desktop audio by default, or any source with sound, for example an
  Application Audio Capture of the browser so that game sounds do not move it). It computes 64
  spectrum bands (FFT, 40 Hz–16 kHz) and a short waveform and streams them to the overlay as
  server-sent events at `/api/audio?id=…`, about 50 times a second. Muted Desktop audio stops the
  visualizer; a source picked by hand is followed even when muted.
- The demo card shows the visualizer with made-up music when no sound comes.
- Classic+: the pumping note is removed. Corporate+: the scrolling stock chart is removed.

## 0.20.0 — 2026-11-21
- The overlay card follows the OBS UI language: "Now playing" in English, "Сейчас играет" when OBS
  is in Russian (`?lang=ru`, passed by the plugin). The service name "Yandex Music" is shown as
  "Яндекс Музыка" in Russian. The demo card texts follow the language too.
- English everywhere else: comments in the code and the overlay, the skin template and the Neon
  example skin, CMake presets, this changelog and the review report. Russian copies are kept only
  for the README (`README.ru.md`) and the install guides (`packaging/INSTALL*.ru.txt`).
- The dock shows "Yandex Browser" instead of the Russian name.

## 0.19.1 — 2026-11-21
- Prepared for publishing. The license stays GPL-2.0-or-later (like OBS: free, with no limits on use).
  Every source file has an `SPDX-License-Identifier` line; added `THIRD-PARTY-NOTICES.md`
  (cpp-httplib MIT, OBS, Qt, the plugin template, trademarks) and a License section in the README.
- Both archives now include `LICENSE.txt`, `THIRD-PARTY-NOTICES.md` and the cpp-httplib license
  (in the plugin's data folder).
- Docs in two languages with a switch at the top: `README.md` (English) and `README.ru.md`.
- Install guides in English and Russian: `obs-now-playing-skins-INSTALL.txt` (English) and
  `obs-now-playing-skins-INSTALL-ru.txt` in the archives; sources in `packaging/INSTALL[-legacy].{en,ru}.txt`.

## 0.19.0 — 2026-11-21
- Music dock: a "Hide…" button next to "Source". Ticked apps are never picked by "Auto" (for example
  the browser with YouTube); they are marked "hidden in Auto" in the Source list. A pinned app is shown
  even if hidden. The list is stored in `settings.json` (`excluded_players`).
- Two archives instead of one:
  - `obs-now-playing-skins-<version>-windows-x64.zip` for OBS 33 and newer, new layout
    (`C:\ProgramData\obs-studio\plugins\obs-now-playing-skins\obs-now-playing-skins.dll` + `data\`),
    also for portable OBS (the `plugins` folder in its folder);
  - `obs-now-playing-skins-<version>-windows-x64-legacy.zip`, the old layout for `C:\Program Files\obs-studio`
    (OBS 30–32; OBS 33 marks such plugins "Legacy", OBS 34 will not load them).
- Install guides for both layouts.

## 0.18.0 — 2026-11-18
- "European forest" renamed to "Forest".
- Forest+ in the circle shape: fireflies fly over the cover, as in the rectangle and square.
- Corporate+ in the square shape: the scrolling chart is removed, it did not fit that shape.

## 0.17.0 — 2026-11-18
- Corporate+: a stock chart scrolls endlessly from right to left on the right side, with no fading or jumps.
- Classic+: a note in the accent color pumps to the beat on the right side, two beats per second.
- In the square shape the chart and the note sit in the top right corner; the circle has no decorations, as before.
- In these two themes a long title is cut a bit earlier so it does not run into the drawing.

## 0.16.0 — 2026-11-18
- "Theme" now combines the style and the detail level: "Classic" and "Classic+" (detailed variant),
  "Nordic vikings" and "Nordic vikings+", and so on. There is no separate "Detail" setting any more.
- "Shape" is a separate list again: rectangle, square, circle.
- Old settings (theme with shape, and detail) are migrated automatically when the scene loads.
- Own skins: `base: nord+` in the header draws over the detailed variant.
- Shorter theme names: "Classic", "Elven", "Corporate".
- The palette moved from the dock to the source properties: every item of the "Color" list has a color
  tile (accent and card background). The tile row in the Music dock is removed.

## 0.15.0 — 2026-11-17
- Classic theme palette as tiles, like in the promo video: a row of 8 color swatches in the Music dock
  (accent and card background), the selected one outlined. A click changes the color of all
  "Music: now playing" sources. The "Color" list in the source properties stays: OBS property lists
  cannot show icons.

## 0.14.4 — 2026-11-17
- The "Alignment" setting is removed from the source properties: the card is always aligned left,
  its position is set in the OBS scene.

## 0.14.3 — 2026-11-17
- Fixed: the "left ↔ right" and "up ↔ down" sliders did not move the background image when the
  "Fill" layout left no spare width (or height). They now move the image itself:
  50 is centered, 0 and 100 move it by half a card either way.

## 0.14.2 — 2026-11-17
- Fixed: the bottom edge of the card and its shadow were cut off in all themes. Default source sizes
  are now 480×170 (rectangle), 300×320 (square) and 300×390 (circle). Existing sources with the old
  default size (height 130, 300, 380) are resized automatically; a height set by hand is kept.

## 0.14.1 — 2026-11-17
- The "Sharpness" setting is removed: the overlay is always rendered at 3× and shown at the original size.

## 0.14.0 — 2026-11-17
- New theme "Retrowave (synthwave, outrun)": sunset purple-pink background, neon frame, chrome slanted
  title, gradient progress. The detailed variant adds a striped sun, neon hills, a moving perspective
  grid, stars and scan lines. Square and circle shapes are supported.

## 0.13.0 — 2026-11-17
- Own skins from a folder instead of picking one file: all `.css` files in the own skins folder
  (`obs-studio/plugin_config/obs-now-playing-skins/skins`) and in the plugin's `data/skins` show up in the Theme
  list as "Own: <name>" in three shapes. No need to edit `overlay.html`.
- Skin header `/* name: …  base: … */`: the name in the list and the built-in base theme.
- Buttons "Open own skins folder" and "Rescan skins folder".
- Example skin `data/skins/neon.css` ("Neon"), template `data/skins/_template.css`
  (copied into the own skins folder on first run). Guide: `docs/SKINS.md`.

## 0.12.0 — 2026-11-17
- Background image:
  - a "Remove background image" button;
  - "Image layout": fill (edges cropped), fit whole image, stretch, tile;
  - "left ↔ right" and "up ↔ down" sliders (which part of the image is visible) and "Zoom" 100–400 %.
  The image settings are shown only when an image is chosen.
- Classic theme: "Color" from a palette (blue, red, green, purple, orange, pink, teal, gold); it colors
  the accent, progress, background and glow.
- Own skins: "Own skin (.css file)" in the source properties, drawn over the chosen theme. Template with
  the class reference: `data/skins/template.css`, guide: `docs/SKINS.md`.
- New theme "Police": dark blue card, red-blue light bar on top, checkered band at the bottom; the
  detailed variant adds flashing light beams and a star badge (no real emblems or lettering).
- "Glass" without the rainbow line on top; no equalizer in the classic and corporate themes
  (detailed classic has thin accent-colored waves instead).
- Vikings: the axes are redrawn heavier: thick wrapped hafts, heavy bearded blades with a sharpened
  edge, a spiked back.

## 0.11.0 — 2026-11-17
- "Skin" and "Shape" merged into one "Theme" list: "Nordic vikings", "Nordic vikings + square",
  "Nordic vikings + circle" and the same for the others. Old source settings are migrated automatically.
- "Sharpness" 1× / 2× / 3× (2× by default): the page is rendered 2–3 times larger (`?scale=`) and the
  plugin shows it back at the original size, so text and drawings stay sharp when the source is enlarged
  in the scene. The source size in the scene does not change.
- "Nordic vikings" redrawn from scratch, without figures:
  - simple: dark planks, a wrought frame with rivets, bronze knotwork with overlaps at the top and bottom;
  - detailed: planks with wood texture, iron corners, a knotwork band, engraved Elder Futhark runes,
    a round shield (red and bone sectors, iron rim with rivets, boss) on two bearded axes; a small shield
    in the square, an iron rim with rivets around the cover in the circle.
  Mjolnir and the lightning are removed.

## 0.10.2 — 2026-11-17
- Detailed "Nordic vikings" returned to the 0.10.0 version but without Odin and the ravens:
  bands of Elder Futhark runes, Mjolnir and Thor's lightning. The rune ring and valknut from 0.10.1 are
  removed. The fix for the cover offset in square and circle from 0.10.1 is kept.

## 0.10.1 — 2026-11-17
- Detailed "Nordic vikings" redrawn from references (own drawings, not copies): Odin the wanderer in a
  hood, with an eye patch, a long beard and a rune staff, a raven on his shoulder and a raven in flight,
  Mjolnir with lightning. The square has a valknut, a raven and Mjolnir in the corners. The circle has a
  ring of 24 runes around the cover, two ravens facing each other, Mjolnir at the bottom.
- Fixed: in the circle and square shapes the detailed skin's padding shifted the cover.

## 0.10.0 — 2026-11-17
- "Shape" in the source properties:
  - "Rectangle", as before;
  - "Square": the cover fills the square, title and artist on top at the bottom on a backdrop in the skin color;
  - "Circle": round cover, track progress as a ring around it, text below the circle.
  When the shape changes, the source size is set automatically (480×130, 300×300, 300×380); it can be
  changed afterwards.
- The demo card shows a drawn cover so you can see what square and circle look like.

## 0.9.0 — 2026-11-17
- "Detail" in the source properties: simple or detailed. Detailed variants of all skins:
  - "Nordic vikings": a band of 24 Elder Futhark runes, Mjolnir and Thor's lightning
    (Odin and the ravens removed in 0.10.2);
  - "European forest": a forest edge with firs and beeches, fern, mushrooms, fireflies;
  - "Elven": a leafy vine along the edges, stars, crescent moon, gems;
  - "Glass": highlights, drops, a rainbow edge; "Corporate": grid, header, equalizer;
  - "Classic": glow and equalizer.
  Everything is drawn in code (inline SVG and CSS), with no external images or fonts.

## 0.8.0 — 2026-11-17
- Overlay skins in the source properties: "Classic", "Nordic vikings", "European forest",
  "Elven (fantasy)", "Glass", "Corporate classic". CSS and SVG drawn in code only, no external fonts or images.
- Card background opacity (0–100 %); text and cover stay opaque.
- Own accent, background and text colors instead of the skin colors ("Own colors" checkbox).
  If the accent color was changed before, the checkbox counts as on.
- Own background image (PNG/JPEG/GIF/WebP/BMP up to 10 MB). The server serves it from memory at
  `/background?id=N` and accepts no file paths; the type is checked by content.
- Tests: overlay URL, background in the state and on the server, skins/colors/opacity on the page.

## 0.7.0 — 2026-11-17
Prepared for publishing: code and security review, tests, contributor rules.
Report: `docs/REVIEW-2026-11.md`.

Security (local server and overlay):
- Websites in the browser can no longer read what is playing: CORS headers removed
  (`Access-Control-Allow-Origin: *`, `Allow-Private-Network`), requests from other sites → 403.
- DNS rebinding protection: only `Host: 127.0.0.1:8765` / `localhost:8765` is accepted.
- The port is bound exclusively: another program cannot bind the same port and replace the overlay.
- The cover is served only as an image (type by content), with `nosniff` and `CSP: sandbox`.
- Overlay page: strict Content-Security-Policy; data only from the same origin
  (`?relay=`, `?tuna=` and opening as a file removed); `?accent=` only 6 hex digits.
- Only GET/HEAD, timeouts and limits on request size, number of players and the command queue.

Stability:
- If Windows media sessions are temporarily unavailable, the plugin reconnects by itself (before: until OBS restarted).
- A button press while the pinned player is closed no longer fires later when it starts.
- Monotonic time in `/api/state`: changing the clock no longer hides or freezes the track.
- Apps with "browser" in their id (for example Brave) are no longer called Yandex Browser.

Code and infrastructure:
- The logic that does not need OBS moved to `src/core/` (state, JSON, HTTP server) and is covered by
  tests in `tests/` (C++ without external libraries + `node --test` for the overlay).
- CI: tests (Linux with ASan/UBSan, Windows MSVC), CodeQL, OpenSSF Scorecard, Dependabot for actions,
  SHA-256 check of the vendored cpp-httplib; releases get `SHA256SUMS.txt` and a provenance attestation.
- `CONTRIBUTING.md`, `SECURITY.md`, `CODE_OF_CONDUCT.md`, PR and issue templates, `CODEOWNERS`,
  `docs/MAINTAINING.md` (GitHub settings and releases).

## 0.6.1 — 2026-11-17
- The install guide in the archive is shorter: install and setup first, "how it works" at the end;
  mentions of old versions removed.

## 0.6.0 — 2026-11-17
- The userscript and Tampermonkey are removed completely: the track comes only from Windows media sessions.
  Removed: search in the dock, the `/dock` browser panel, the "Tools → Install userscript" menu item,
  the button in the source properties and the "Windows system players" checkbox (now always on).
- "Source" in the dock: "Auto" or a specific app (Google Chrome, Firefox, Spotify…); the list is built
  from running players; a pinned but closed app is marked "not running". The old VK / Yandex / Spotify
  choice is reset to "Auto".
- The local server is read-only: only `GET /api/state`, `/cover`, `/overlay` remain. There are no POST
  commands any more, so websites in the browser cannot control the player through the plugin.
- The tuna integration (it lived in the userscript) is gone.

## 0.5.0 — 2026-11-17
- Works without Tampermonkey: the plugin reads Windows media sessions (SMTC) from browsers and the
  Spotify / Yandex Music apps: track, artist, album, cover (`/cover`), status, position; ⏮ ⏯ ⏭ through
  the system. A "Windows system players" checkbox in the dock (saved).
- The userscript became optional: it is needed for search and the service name of browser tabs; when it
  is present, its data wins over the system data. Without it, search in the dock is off.
- Windows build: C++20 and `windowsapp` (C++/WinRT). `data` files are read with `os_quick_read_utf8_file`.

## 0.4.0 — 2026-11-17
- The `package` archive mirrors the OBS folder (`obs-plugins\64bit\obs-now-playing-skins.dll`,
  `data\obs-plugins\obs-now-playing-skins\`): its contents are copied straight into `C:\Program Files\obs-studio`.
  `cmake --install` works the same way (into `C:\Program Files\obs-studio` by default).
- The install guide in the archive is called `obs-now-playing-skins-INSTALL.txt`; the .pdb is no longer packed.
- A version installed in `C:\ProgramData\obs-studio\plugins\obs-now-playing-skins` has to be removed.

## 0.3.3 — 2026-11-17 (userscript 0.2.1)
- Spotify: search from the dock started a playlist from the "Your Library" sidebar instead of the found
  track. The first result is now searched only in the main area of the page (Top result, then the song list).

## 0.3.2 — 2026-11-17
- Build: changing the version in `buildspec.json` now re-runs CMake by itself, so the version in the
  plugin and in the archive name `obs-now-playing-skins-<version>-windows-x64.zip` no longer gets stuck.

## 0.3.1 — 2026-11-17
- Docs: a full install guide in Russian in `packaging/INSTALL.txt` (packed into the `package` archive);
  the README links to it.

## 0.3.0 — 2026-11-17
- Dock: a "Source" choice (Auto / VK / Yandex / Spotify), kept between OBS runs.
- Auto: a playing tab wins over a paused one; among several playing tabs, the one started last.
  The overlay no longer flickers when two tabs play.
- The server keeps the state of each tab separately; `GET/POST /api/mode`.

## 0.2.0 — 2026-11-17 (userscript 0.2.0)
- Yandex Music and Spotify (web versions) support.
- Commands from the dock go only to the tab whose track is shown.
- Service name in the overlay and the dock.

## 0.1.0 — 2026-11-15 (userscript 0.1.0)
- First version: VK Music, "now playing" source, dock, server on 127.0.0.1:8765, sending to tuna,
  install archive build (`package`).

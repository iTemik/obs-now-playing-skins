# Changelog

This list keeps only the changes you can see or have to act on, grouped by release.
Versions follow [SemVer](https://semver.org/), MAJOR.MINOR.PATCH. How to add an entry:
[CONTRIBUTING.md](CONTRIBUTING.md#version-and-changelog).

## Unreleased
- **Installer**: `obs-now-playing-skins-<version>-windows-x64-setup.exe` finds your OBS (30 or newer), puts the
  plugin in the right folder and removes an old copy. Windows may warn that it is not signed. The archives stay,
  portable OBS needs them.
- OBS 33 shows the plugin's version in Tools → Plugin Manager.
- Elven+: the moon slowly crosses the card on an arc, also with the visualizer on, and dims behind
  the text. The stars no longer land on the title or the visualizer.
- Easier to read text in every theme: brighter artist name, clearer "Now playing" label on light
  palettes and Police, less glow and art behind the text in Forest, Neon and Retrowave. A thin shadow
  appears only when the text does not stand out from the card.
- Square: the pane behind the text is now as transparent as the cover allows, down to none. The
  Background opacity setting no longer changes it.
- Square and circle with a palette: the pane takes the palette color. Gold, Light yellow, Mint and
  Silver had dark text on a dark pane.
- Visualizer: the LED matrix gets a dark screen only on cards where its colors do not stand out, bars and
  the waveform get darker instead of lighter on light cards, fire is brighter with a dark edge, and
  the rays of the circle have a thin edge.
- Glass+: a glare slides over the glass, instead of the still highlights and drops.
- With the visualizer on, the Retrowave+ sun and the Forest+ mushrooms move out from under it, and
  the leaves and the fern of Forest are hidden.
- Circle and Glass look at the game below them: the pane behind the text and the backdrop behind the
  rays are clear when the text stands out, and only as dense as needed when it does not. The circle's
  pane no longer follows Background opacity, except when the game cannot be measured (for example the
  source is cropped or has a filter).

## 0.37.4 — 2026-12-25
- One name in OBS: the plugin (was "Now Playing - Widget") and its source (was "Music: now playing")
  are both called **Now Playing Widget**, in every OBS language. The project itself is
  **Now Playing Skins**. Sources already in your scenes keep working and keep their names.

## 0.37.0 — 2026-11-25
- New built-in themes **Neon** and **Outline** (Outline takes the Palette list). A source that used the
  old "Own: Neon" or "Own: Outline" needs Neon or Outline picked again.
- Palette revised: every color has its own saturated card color; Classic+ is a gradient in three
  shades. The Palette list is hidden while "Own colors" is on, since it has no effect then.
- Own skins: `palette: yes` in the skin header lets an own skin use the palette; without it the skin
  keeps its own colors. Own skins on `base: minimal` show only the settings that apply. An own skin
  that changes a shape's layout needs `:root` in front of `[data-shape=…]` (see docs/SKINS.md).
- Clearer names: the dock's "Source" list is **Player**, the "Color" list is **Palette**
  (docs/GLOSSARY.md). **Saved settings were renamed**: existing sources fall back to the Classic theme
  and the blue palette color once, and the dock to Auto with no hidden players.
- Minimal keeps a fixed size, 70 % of the rectangle (308 px card, 320x42 source), instead of
  growing and shrinking with the track title; a long title scrolls. A source switched to Minimal
  gets the new size.
- Background image with "Fill (crop the edges)", on every shape: zoom goes up to 1000 % and the
  left/right and top/bottom sliders move across the whole picture, so any part of a large image can
  be shown. Minimal always uses Fill, its "Image layout" list is hidden.
- Smoother, lighter visualizer.
- Fixes: the dock shows track texts as plain text (a website could inject HTML through a title); no
  crash when the visualizer's audio source goes away; OBS no longer hangs on exit when a player stops
  responding; a new track never shows the previous cover; the source stays empty if port 8765 is
  taken by another program; the page no longer reloads while you move a background slider.
- One install guide (`INSTALL.en.txt` / `INSTALL.ru.txt`) for both archives.
- macOS builds are dropped until someone asks for them (the plugin reads Windows media controls, so
  a Mac build showed nothing).

## 0.28.1 — 2026-11-24
- **Audio visualizer**: spectrum bars, waveform line, fire waves, mirrored bars and LED matrix. It
  follows the shape (beside the text, a strip in the square, rays around the cover in the circle) and
  listens to Desktop audio or any OBS source with sound ("Visualizer listens to").
- New **Minimal** theme: one short line "Artist — Title" with a thin progress line.
- Classic palette: 13 colors in hue order, including Mint, Gray, Dark, Silver and Light yellow.
- The plugin is renamed: OBS shows it as **Now Playing - Widget**, files are named
  obs-now-playing-skins, and it works with any player in Windows media controls (VK Music, Yandex
  Music, Spotify and others). New internal ids: reinstall cleanly and add the source again.
- "Nordic vikings" is now "Vikings", "European forest" is "Forest".

## 0.20.0 — 2026-11-21
- Two archives: one for OBS 33+ (`C:\ProgramData\obs-studio\plugins`, also portable OBS) and a
  `-legacy` one for OBS 30–32 (`C:\Program Files\obs-studio`).
- The card follows the OBS UI language (English or Russian). README and install guides in both
  languages.
- Music dock: "Hide…" keeps chosen apps (for example a browser with YouTube) out of "Auto".
- License GPL-2.0-or-later; the archives include the license and third-party notices.

## 0.18.0 — 2026-11-18
- Themes in the source properties: Classic, Vikings, Forest, Elven, Glass, Corporate, Police,
  Retrowave, each with a detailed "+" variant. All drawn in code, no external images or fonts.
- Shape: rectangle, square or circle; the source size is set when you pick one.
- Classic palette with color tiles in the source properties.
- Card opacity, own accent/background/text colors, own background image with layout, position and
  zoom.
- Own skins: `.css` files in the own skins folder show up in the Theme list as "Own: <name>"
  (docs/SKINS.md). Buttons "Open own skins folder" and "Rescan skins folder".
- The card is always rendered sharp when the source is enlarged.

## 0.7.0 — 2026-11-17
- The track comes from Windows media controls: browsers, Spotify, Yandex Music and other apps. No
  userscript or Tampermonkey needed any more.
- Music dock: pick "Auto" or a specific app.
- Security: websites can no longer read or control what is playing through the plugin; the local
  server is read-only and accepts only local requests.
- The plugin reconnects by itself when Windows media sessions come back.

## 0.4.0 — 2026-11-17
- First versions: VK Music, Yandex Music and Spotify in the browser through a userscript, the
  "now playing" source, the Music dock and the install archive.

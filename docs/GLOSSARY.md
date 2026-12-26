# Glossary

One name per thing, in the UI, the docs and the code. Use these words when adding features.

| Term (UI / docs) | Meaning | Code | Stored as |
| --- | --- | --- | --- |
| **Plugin** "Now Playing Skins" | The project and its OBS module (`obs-now-playing-skins`). OBS lists it in the Plugin Manager as "Now Playing Widget", like the source. | `nowplaying` namespace | — |
| **Player** | One app in Windows media controls (a browser, Spotify, Yandex Music). Not a browser tab: a browser shows Windows only one tab. | `State::players()`, id `sys:<AppUserModelId>` | — |
| **Player choice** ("Player" in the dock) | "Auto" or one pinned player. | `State::player_choice()`, `set_player_choice()` | `settings.json` → `player` (`auto` or a player id) |
| **Hidden players** ("Hide…" in the dock) | Players that Auto never picks. | `State::hidden()`, `is_hidden()`, `set_hidden()` | `settings.json` → `hidden_players` |
| **Dock** "Music" | The streamer's panel: player choice, track, ⏮ ⏯ ⏭. | `src/dock.cpp` | — |
| **Source** "Now Playing Widget" | The OBS source viewers see; it wraps a private Browser Source. | `OverlaySource`, `source_id` (numeric, per source) | OBS scene collection |
| **Overlay** | The page the source shows, `http://127.0.0.1:8765/overlay`: `data/web/overlay.html` with its parts (overlay.css, overlay.js, contrast.js, viz.js) and the built-in skins put in. | `data/web/`, `include_page_parts()`, `compose_overlay()`, `overlay_url()` | — |
| **Card** | The visible box on the overlay (cover, text, progress). | `.card` | — |
| **Theme** | What the "Theme" list picks: a skin plus "detailed" or not, or an own skin. | `struct Theme`, `parse_theme()`, `theme_id()` | source setting `theme`: `nord`, `nord+`, `own:Neon` |
| **Skin** (built-in skin) | A built-in look, one folder `data/skins/<id>/` (skin.css, art.html): classic, minimal, nord (Vikings), forest, fantasy (Elven), glass, corporate, police, retro (Retrowave). | `BuiltinSkin`, `builtin_skins()`, `?skin=`, `data-skin` | part of `theme` |
| **Skin header** | The `key: value` comment at the top of a skin's CSS: name, order, what the skin can do; for own skins the base. | `SkinMeta`, `parse_skin_meta()` | — |
| **Detailed** ("+") | The variant of a skin with ornaments, drawings and animation. | `detailed`, `?detailed=1`, `data-detailed="1"` | `+` at the end of `theme` |
| **Own skin** | A `.css` file in the skins folders, listed as "Own: <name>". | `own_skin`, `own_theme_id()`, `src/core/skins.*` | `theme` = `own:<name>` |
| **Shape** | rect (Rectangle), square, circle. | `kShapes`, `?shape=`, `data-shape` | source setting `shape` |
| **Palette** | The color list of the skins with `palette: yes` (classic, minimal, outline); one item is a palette color. | `kPalette`, `kPaletteAccents`, `kPaletteCardsFrom`, `kPaletteCards`, `kPaletteCardsTo`, `?palette=`, `data-palette`, `src/palette-icons.cpp` | source setting `palette` |
| **Own colors** | Accent, background and text colors set by hand instead of the theme's. | `custom_colors`, `accent`, `bg_color`, `text_color`; `?accent= ?bg= ?fg=` | source settings of the same names |
| **Background image** | A picture behind the card. | `bg_image`, `/background?id=`, `?bgimg=` | source settings `bg_image`, `bg_fit`, `bg_x`, `bg_y`, `bg_zoom` |
| **Visualizer** | Moving spectrum/wave drawing. Styles: bars, mirror, led, line, fire (fire waves). | `viz`, `kVizStyles`, `AudioRegistry`, `/api/audio?id=` | source settings `viz`, `viz_style`, `viz_audio` |
| **Scene light** | How light the game is below a source: the dark and the light gray level, or not known. | `SceneLight`, `SceneSampler`, `SceneLightRegistry`, `/api/scene?id=`, `?scene=` | — |

Words not to use for these: "style" (it is a theme; "style" is only a visualizer style),
"tint" or "color" for a palette color, "mode" or "source" for the player choice, "excluded" for
hidden players, "user skin" for an own skin, "tab" for a player, "rich"/"simple" for detailed.

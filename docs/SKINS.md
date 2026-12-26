# Skins

A skin is how the card looks. There are two kinds:

- **Own skins:** one `.css` file in your skins folder. Anyone can make one; it shows up in the
  **Theme** list as "Own: <name>".
- **Built-in skins:** Classic, Minimal, Vikings, ..., Neon, Outline. Each is a folder in the plugin's
  `data/skins`, and can have drawings for a detailed "+" variant.

The shape (rectangle, square, circle) is a separate list and works with both.

## Make your own skin

1. In the source properties click **Open own skins folder**
   (`%APPDATA%\obs-studio\plugin_config\obs-now-playing-skins\skins`). The template `_template.css`
   is already there.
2. Copy `_template.css` under a new name, for example `My skin.css`, and edit it.
3. Click **Rescan skins folder** and pick "Own: My skin" under **Theme**. Rescan again after each edit.

Files starting with `_` or `.` are not listed. `_template.css` lists the card's classes, attributes
and variables.

To start from a built-in skin instead, copy its `skin.css` (for example `data/skins/nord/skin.css`)
and set `base: nord+` in the header: your copy then changes Vikings+, drawings included.

## Header

A comment at the very top of the file:

```css
/* name: My skin
   base: classic
   palette: yes */
```

| Key | Default | Meaning |
| --- | --- | --- |
| `name` | file name | Name in the Theme list. |
| `base` | `classic` | Built-in skin it is drawn over; `nord+` = over the detailed variant. |
| `palette` | `no` | `yes`: the Palette list colors it (base `classic`, `minimal` or `outline`). Then use `var(--accent)`, `var(--fg)`, `var(--palette-card)` instead of your own colors. |

The source properties follow the base: a skin on `minimal` is one line, without Shape or visualizer.

## Good to know

- To change one shape, name it like the page does: `:root[data-shape="square"] .card { ... }`.
- Set `--panel` to the color of your card: it is the pane behind the text in the square and circle.
  The page picks its opacity (`--pane`) from the cover or the game below, and adds a shadow (`filter` on `.label`, `.title`,
  `.artist`) when the text does not stand out; your own rules win over both.
  `--halo: none` in the skin's `[data-skin]` rule turns the shadow off, then the pane is denser.
  `--pane: auto` there makes the page pick `--pane` for the rectangle too: draw your own backdrop with
  `opacity: var(--pane)`, like Glass does.
- Images only as `data:` URIs (for example `url("data:image/svg+xml,...")`), system fonts only.
  The page blocks anything from the internet, so a shared skin cannot track viewers.
- Up to 256 KB. CSS cannot run scripts, and own skins cannot add HTML.
- To share a skin, send the `.css` file. A good one can become a built-in skin
  ([CONTRIBUTING.md](../CONTRIBUTING.md)).

## Built-in skins

Each one is a folder; a new folder is a new skin, no code changes (restart OBS to pick it up):

```
data/skins/nord/
  skin.css    the CSS; every rule starts with [data-skin="nord"]
  art.html    optional: drawings of the "+" variant
```

- The folder name is the skin id (`nord`, `nord+`): `a-z`, `0-9`, `-`, `_`, up to 32 characters.
  Keep it once released: scene collections store it.
- `art.html` is one `<div class="art art-nord">` with inline SVG, no scripts. `skin.css` shows it
  with `[data-detailed="1"][data-skin="nord"] .art-nord { display: block; }`. A part after
  `<!-- ring -->` is drawn inside the circle shape's ring.
- The name in the list comes from `Source.Skin.<id>` in `data/locale/*.ini`, or the header `name`.

The header says what the skin can do; the properties show only the settings that have an effect:

| Key | Default | Meaning |
| --- | --- | --- |
| `name` | folder name | Name when the locale files have none. |
| `order` | 1000 | Place in the Theme list (Classic 10, Minimal 20, Vikings 30, ...). |
| `palette` | `no` | The Palette list colors it. |
| `shapes` | `yes` | `no`: a fixed-size strip, no Shape list. |
| `visualizer` | `yes` | The visualizer can be turned on. |
| `one-line` | `no` | "Artist — Title" in one line. |
| `size` | rectangle's | Source size (`312x42`) of a skin with `shapes: no`. |

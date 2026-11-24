# Skins

There are two kinds of skins, and neither needs a code change:

- **Own skins:** one `.css` file in a skins folder, drawn over a built-in skin. This is the way for
  everyone: the plugin finds the files by itself and lists them under **Theme** as "Own: <name>".
- **Built-in skins:** a folder in the plugin's `data/skins` (Classic, Vikings, ...). The `_examples`
  folder there is not a skin: it holds the template and the example own skins. They can also
  have drawings (the detailed "+" variant); they ship with the plugin.

The shape (rectangle, square, circle) is chosen in its own list for both.

# Own skins

## Where skins live

- **Your own:** `%APPDATA%\obs-studio\plugin_config\obs-now-playing-skins\skins` (Windows). The
  **Open own skins folder** button in the source properties opens it. The folder is created the first
  time you open the properties, and the template `_template.css` is put there.
- **Examples:** the plugin's `data/skins/_examples` folder (the same path in the repository):
  `neon.css` and `outline.css`, plus the template `_template.css`. If names match, your own file wins over the built-in one.

Files whose names start with `_` or `.` are not listed (that is how the template stays hidden). The
file name without `.css` is up to 64 bytes, without `/ \ : + * ? " < > |`.

## Adding a skin

1. Copy `_template.css` or `neon.css` under your own name, for example `Neon.css`.
2. Put the file into your skins folder.
3. Click **Rescan skins folder** in the source properties (or reopen the properties) and pick the theme.
   After editing the file, click **Rescan skins folder** again.

## File header

A comment at the very start of the file sets the name and the base:

```css
/* name: My skin
   base: classic
   palette: yes */
```

- `name`: the name in the list (the file name by default);
- `base`: the built-in theme the skin is drawn over: `classic`, `nord`, `forest`, `fantasy`, `glass`,
  `corporate`, `police`, `retro` or `minimal` (`classic` by default); with "+" at the end (`nord+`) it is
  drawn over the detailed variant (`minimal` has none). You can take a theme and change only the colors.
- `palette`: `yes` lets the **Palette** list color the skin (only with base `classic` or `minimal`).
  Leave the colors to the palette then: do not set `--accent` or `--fg`, and use `var(--accent)`,
  `var(--fg)`, `var(--palette-card)` (the card color) and `var(--palette-card-from)` /
  `var(--palette-card-to)` (the Classic+ gradient ends); `[data-palette="red"]` selects one color.
  Without it (the default) the skin keeps its own colors and the Palette list is hidden.

The source properties follow the base: a skin on `minimal` is one line like the built-in minimal (no
Shape or visualizer settings, the source gets the minimal size when you pick it). The **Palette**
list is shown only for skins with `palette: yes`; "Own colors" works on top of any skin.

The card's classes, attributes and variables are described in `data/skins/_examples/_template.css`.

## Limits and security

- The plugin reads only `.css` files directly in these two folders (not the built-in skin folders),
  up to 256 KB, with no NUL bytes.
- The CSS goes into the browser source's CSS field, the standard OBS way to restyle a page.
  The plugin's HTTP server does not serve files from disk.
- The page's security policy blocks external resources: images only as `data:` URIs, system fonts only,
  no outgoing requests. CSS cannot run scripts.

- To change the layout of one shape, name the shape the way the page does: `:root[data-shape="square"]
  .card { ... }` (a plain `[data-shape="square"] .card` loses to the page's own shape rules).

To share a skin, send one `.css` file. A good skin can be proposed to the repository as a built-in
skin (see below and [CONTRIBUTING.md](../CONTRIBUTING.md)).

You can start from a built-in skin too: copy `data/skins/nord/skin.css` into your skins folder as
`My Vikings.css` and put `base: nord+` in its header; its rules (`[data-skin="nord"] ...`) then apply
over Vikings+, drawings included, and you change what you like.

# Built-in skins

Each built-in skin is a folder in the plugin's `data/skins` (`data/skins/` in the repository):

```
data/skins/nord/
  skin.css    the skin's CSS, with a header
  art.html    optional: the drawings of the detailed variant ("Vikings+")
```

When the plugin loads, it reads every folder, puts all of them into the overlay page (the
`<!-- skin:css -->`, `<!-- skin:art -->` and `<!-- skin:ring -->` marks in `data/web/overlay.html`)
and builds the Theme list from them. A new built-in skin is a new folder: no C++ or page changes.
The plugin is restarted to pick up a change (built-in skins are not rescanned).

- **Folder name** = the skin id in theme ids and the URL (`nord`, `nord+`, `?skin=nord`): lowercase
  `a-z`, digits, `-` and `_`, up to 32 characters, not starting with `_`. Keep the id once released:
  scene collections store it.
- **skin.css** selects on its own id: `[data-skin="nord"] .fill { ... }`, so all skins can live in one
  page. It may not contain `</style`.
- **art.html** is the `.art` layer of the detailed variant: `<div class="art art-nord" aria-hidden="true">`
  with inline SVG and elements, no scripts or styles. The skin shows it with
  `[data-detailed="1"][data-skin="nord"] .art-nord { display: block; }` in its skin.css. A part after
  `<!-- ring -->` goes inside the circle shape's ring (Vikings+ draws its iron rim there).
  The folder having art.html is what gives the skin a "+" variant.
- **Names** in the Theme list come from the locale files (`Source.Skin.<id>` in `data/locale/*.ini`),
  or from the header `name` when there is none.

The header of a built-in skin.css says what the skin can do; the source properties show only the
settings that have an effect, and the overlay URL sends only those:

```css
/* name: Minimal
   order: 20
   palette: yes
   shapes: no
   visualizer: no
   one-line: yes
   size: 312x42 */
```

| Key | Default | Meaning |
| --- | --- | --- |
| `name` | folder name | Name in the Theme list without a locale text. |
| `order` | 1000 | Place in the Theme list (Classic 10, Minimal 20, Vikings 30, ...). |
| `palette` | `no` | The Palette list colors it (`--accent`, `--palette-card`, ...). |
| `shapes` | `yes` | Square and circle shapes; `no`: a fixed-size strip, no Shape list. |
| `visualizer` | `yes` | The audio visualizer can be turned on. |
| `one-line` | `no` | "Artist — Title" in one line of text (`?line=1`). |
| `size` | the rectangle's | Browser source size (`WxH`) of a skin with `shapes: no`. |

The page itself (`data/web/overlay.html`) has only the card, the shapes, the palette and the
visualizer. Its shape and visualizer rules start with `:root`, so a plain skin rule like
`[data-skin="nord"] .card` cannot break a shape, and a rule that names the shape too
(`[data-skin="nord"][data-shape="circle"] .card`) can change it.

Built-in files ship with the plugin and are trusted like the page; still, the plugin refuses a skin
whose files could end the `<style>` or bring a `<script>`. Own skins cannot add HTML: drawings for
them are CSS (`background: url("data:image/svg+xml,...")` on `.deco`, `.fill` or `::before`).

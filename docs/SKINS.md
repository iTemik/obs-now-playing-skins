# Own skins

A skin is a plain `.css` file in the skins folder. No need to edit `overlay.html`: the plugin finds the
files by itself and lists them under **Theme** as "Own: <name>". The shape (rectangle, square, circle)
is chosen in its own list.

## Where skins live

- **Your own:** `%APPDATA%\obs-studio\plugin_config\obs-now-playing-skins\skins` (Windows). The
  **Open own skins folder** button in the source properties opens it. The folder is created the first
  time you open the properties, and the template `_template.css` is put there.
- **Built-in examples:** the plugin's `data/skins` folder (`data/skins/` in the repository), for example
  `neon.css`. If names match, your own file wins over the built-in one.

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

The card's classes, attributes and variables are described in `data/skins/_template.css`.

## Limits and security

- The plugin reads only `.css` files from these two folders, up to 256 KB, with no NUL bytes.
- The CSS goes into the browser source's CSS field, the standard OBS way to restyle a page.
  The plugin's HTTP server does not serve files from disk.
- The page's security policy blocks external resources: images only as `data:` URIs, system fonts only,
  no outgoing requests. CSS cannot run scripts.

To share a skin, send one `.css` file. A good skin can be proposed to the repository as a built-in
theme (see [CONTRIBUTING.md](../CONTRIBUTING.md)).

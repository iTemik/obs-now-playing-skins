// SPDX-License-Identifier: GPL-2.0-or-later
// Keeps the text and the LED matrix readable with as little backdrop as possible. It runs in the same function as
// overlay.js and uses its q, root, body, card and cover. The cover's load event and a change of the
// scene call keepReadable().
//
// 1. The text stands out by itself: nothing is added.
// 2. It does not: a thin shadow around the text (body.halo). A skin with "--halo: none" goes without it.
// 3. Still too weak: a pane, only as opaque as needed (--pane), over the cover in the square, over the
//    game in the circle and in skins with "--pane: auto" (Glass).
// The LED matrix has its own colors: a dark screen behind it, as clear as they allow (--screen). In the
// circle the rays stand on the game itself: a disc behind them, by the same rule (--disc).
//
// The page cannot see the game. The plugin measures how light it is below the source (?scene=N,
// /api/scene). When it is not known, the text has to work over black and over white.

const ENOUGH = 4.5;           // text contrast (WCAG AA) that needs no help
const ENOUGH_WITH_HALO = 3.6; // the shadow adds the rest
const ENOUGH_LABEL = 3;       // the small label in the accent color, with the shadow
const MAX_PANE = 0.9;
const ENOUGH_RAYS = 2.2;      // the rays have an edge too
const UNKNOWN_PANE = 0.5;     // "--pane: auto" while the scene is not known
const SCREEN = [9, 11, 16];
const LED_NEEDS = [[[60, 220, 90], 3], [[245, 60, 50], 1.8]]; // green and red of LED in viz.js, lit

// WCAG relative luminance of [r, g, b], and the contrast of two colors, 1..21.
function luminance(c) {
  const [r, g, b] = c.map((v) => (v /= 255) <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4));
  return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}
function contrast(a, b) {
  const x = luminance(a), y = luminance(b);
  return (Math.max(x, y) + 0.05) / (Math.min(x, y) + 0.05);
}
const blend = (below, above, opacity) => below.map((v, i) => v + (above[i] - v) * opacity);
// The weakest contrast of `ink` over the colors in `below`.
const weakest = (below, ink) => Math.min(...below.map((c) => contrast(c, ink)));

// The lowest opacity of a `pane` over `below` at which every [ink, contrast] of `needs` is met.
function lowestPane(below, pane, needs) {
  for (let percent = 0; percent < MAX_PANE * 100; percent += 5) {
    const seen = below.map((c) => blend(c, pane, percent / 100));
    if (needs.every(([ink, enough]) => weakest(seen, ink) >= enough)) return percent / 100;
  }
  return MAX_PANE;
}

// Any CSS color as [r, g, b, opacity]: a 1x1 canvas paints it.
function parseColor(css) {
  const g = document.createElement('canvas').getContext('2d');
  g.fillStyle = css.trim();
  g.fillRect(0, 0, 1, 1);
  const [r, gr, b, a] = g.getImageData(0, 0, 1, 1).data;
  return [r, gr, b, a / 255];
}

// The dark and the light end (3 % and 97 %, so a few odd pixels do not count) of the cover below the text of the square shape.
function coverBelowText() {
  const size = 24, top = Math.min(size - 1, Math.floor(size * $('meta').offsetTop / (card.clientHeight || 1)));
  const canvas = document.createElement('canvas');
  canvas.width = canvas.height = size;
  const g = canvas.getContext('2d');
  g.fillStyle = '#2e323c'; // .cover without a picture
  g.fillRect(0, 0, size, size);
  // cropped like object-fit: cover
  const w = cover.naturalWidth, h = cover.naturalHeight, side = Math.min(w, h);
  if (side) g.drawImage(cover, (w - side) / 2, (h - side) / 2, side, side, 0, 0, size, size);
  const data = g.getImageData(0, top, size, size - top).data, pixels = [];
  for (let i = 0; i < data.length; i += 4) pixels.push([data[i], data[i + 1], data[i + 2]]);
  pixels.sort((a, b) => luminance(a) - luminance(b));
  return [pixels[Math.floor(pixels.length * 0.03)], pixels[Math.floor(pixels.length * 0.97)]];
}

// [dark, light] gray levels of the scene below the source, null when not known.
let scene = null;
const sceneId = /^[0-9]{1,9}$/.test(q.get('scene') || '') ? q.get('scene') : '';

// Follows the scene slowly and in steps, so a flickering game does not make the panes flicker.
function followScene(seen) {
  if (!seen || !scene) {
    if (seen === scene) return;
    scene = seen;
  } else {
    const next = scene.map((v, i) => v + (seen[i] - v) * 0.4);
    const settled = Math.max(...seen.map((v, i) => Math.abs(v - scene[i]))) < 16;
    if (settled) return;
    scene = next;
  }
  keepReadable();
}
async function pollScene() {
  let seen = null;
  try {
    const r = await fetch('/api/scene?id=' + sceneId, { cache: 'no-store', credentials: 'omit' });
    const light = r.ok ? await r.json() : null;
    if (light && Number.isFinite(light.dark) && Number.isFinite(light.light)) seen = [light.dark, light.light];
  } catch (e) { /* the server restarts: not known */ }
  followScene(seen);
  setTimeout(pollScene, 500);
}

function keepReadable() {
  const style = getComputedStyle(card), color = (name) => parseColor(style.getPropertyValue(name));
  const [panel, fg, accent] = ['--panel', '--fg', '--accent'].map(color);
  const text = fg.slice(0, 3), label = accent.slice(0, 3), pane = panel.slice(0, 3);
  const skin = (name) => getComputedStyle(root).getPropertyValue(name).trim();
  const noHalo = skin('--halo') === 'none', shape = root.dataset.shape, viz = root.dataset.viz;
  const needs = noHalo ? [[text, ENOUGH], [label, ENOUGH]] : [[text, ENOUGH_WITH_HALO], [label, ENOUGH_LABEL]];
  const set = (name, value) => body.style.setProperty(name, String(value));

  const game = (scene || [0, 255]).map((v) => [v, v, v]);
  let below = game, opacity; // what is below the text without help, and the pane that helps
  if (shape === 'square') {
    below = coverBelowText();
    opacity = lowestPane(below, pane, needs);
  } else if (shape === 'circle' || skin('--pane') === 'auto') {
    if (scene) opacity = lowestPane(below, pane, needs);
    else opacity = skin('--pane') === 'auto' ? UNKNOWN_PANE : Number(style.getPropertyValue('--alpha'));
  } else {
    // the rectangle keeps the Background opacity setting; the user's background image is as
    // unknown as the game
    const known = body.classList.contains('has-bgimg') ? 0 : panel[3] * Number(style.getPropertyValue('--alpha'));
    below = game.map((c) => blend(c, pane, known));
  }
  if (opacity !== undefined) set('--pane', opacity);
  // over an unknown scene the circle's pane is what the text can count on
  const help = shape === 'circle' && !scene ? below.map((c) => blend(c, pane, opacity)) : below;
  body.classList.toggle('halo', !noHalo && Math.min(weakest(help, text), weakest(help, label)) < ENOUGH);
  set('--halo', luminance(text) > 0.18 ? 'rgba(0, 0, 0, .65)' : 'rgba(255, 255, 255, .65)');

  if (shape === 'circle') {
    if (viz && viz !== 'fire') set('--disc', !scene ? 0 : lowestPane(game, viz === 'led' ? SCREEN : pane, viz === 'led' ? LED_NEEDS : [[label, ENOUGH_RAYS]]));
  } else if (viz === 'led') {
    set('--screen', lowestPane(opacity === undefined ? below : below.map((c) => blend(c, pane, opacity)), SCREEN, LED_NEEDS));
  }
}

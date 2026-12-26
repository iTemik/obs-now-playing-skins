// SPDX-License-Identifier: GPL-2.0-or-later
// Keeps the card text readable with as little backdrop as possible. It runs in the same function as
// overlay.js and uses its root, body, card and cover; render() and the cover's load event call keepReadable().
//
// 1. The text stands out by itself: nothing is added.
// 2. It does not: a thin shadow around the text (body.halo).
// 3. Square shape, still too weak: the pane over the cover, only as opaque as needed (--pane).

const ENOUGH = 4.5;           // text contrast (WCAG AA) that needs no help
const ENOUGH_WITH_HALO = 3.6; // the shadow adds the rest
const ENOUGH_LABEL = 3;       // the small label in the accent color, with the shadow
const MAX_PANE = 0.9;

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

// The lowest opacity of a `pane` over `below` at which both the text and the label are readable.
function lowestPane(below, pane, text, label) {
  for (let percent = 0; percent < MAX_PANE * 100; percent += 5) {
    const seen = below.map((c) => blend(c, pane, percent / 100));
    if (weakest(seen, text) >= ENOUGH_WITH_HALO && weakest(seen, label) >= ENOUGH_LABEL) return percent / 100;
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

function keepReadable() {
  const style = getComputedStyle(card), color = (name) => parseColor(style.getPropertyValue(name));
  const [panel, fg, accent] = ['--panel', '--fg', '--accent'].map(color);
  const text = fg.slice(0, 3), label = accent.slice(0, 3), pane = panel.slice(0, 3);
  let below;
  if (root.dataset.shape === 'square') {
    below = coverBelowText();
    body.style.setProperty('--pane', String(lowestPane(below, pane, text, label)));
  } else {
    // The page cannot see the game: the text has to work over a black and over a white scene. The
    // user's background image is as unknown as the game.
    const known = body.classList.contains('has-bgimg') && root.dataset.shape === 'rect' ? 0 : panel[3] * Number(style.getPropertyValue('--alpha'));
    below = [[0, 0, 0], [255, 255, 255]].map((c) => blend(c, pane, known));
  }
  body.classList.toggle('halo', Math.min(weakest(below, text), weakest(below, label)) < ENOUGH);
  body.style.setProperty('--halo', luminance(text) > 0.18 ? 'rgba(0, 0, 0, .65)' : 'rgba(255, 255, 255, .65)');
}

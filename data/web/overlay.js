// SPDX-License-Identifier: GPL-2.0-or-later
// The overlay card: reads the URL, polls /api/state and shows the track. data/web/overlay.html puts
// this file, contrast.js and viz.js into one function (its page:... marks) and calls start().
//
// Served by the plugin at http://127.0.0.1:8765/overlay. Data comes only from the same origin.
// URL parameters:
//   ?hideOnPause=0   - keep the card visible while paused (hidden by default)
//   ?progress=0      - no progress bar
//   ?align=right     - align to the right edge
//   ?skin=nord       - skin: the folder name of a built-in skin (data/skins/<name>/), classic by default
//   ?detailed=1      - detailed ("+") variant of the skin (runes, ornaments, animation)
//   ?line=1          - one-line skin (minimal): "artist - title" in one line
//   ?scale=2         - render 2 or 3 times larger for sharpness (the plugin scales it back)
//   ?shape=square    - shape: rect (default) | square | circle
//   ?opacity=80      - card background opacity, 0..100 (the square's pane sets its own, see contrast.js)
//   ?accent=ff3b5c, ?bg=0e1016, ?fg=ffffff - own accent, background and text colors (6 hex digits, no #)
//   ?bgimg=1&bgv=2   - background image served by the plugin at /background?id=1
//   ?bgfit=cover     - image layout: cover (fill and crop) | contain | fill | tile
//   ?bgx=50&bgy=50   - image offset, 0..100: 50 centered, 0 = left/up by half a card, 100 = right/down
//   ?bgzoom=150      - image zoom, 100..1000 %; with cover (always on one-line skins) offsets pan the whole image
//   ?palette=red     - color of a skin with the palette (classic, minimal, outline): red | orange | gold |
//                      lightyellow | green | mint | teal | blue | purple | pink | silver | gray | dark
//   ?service=0       - do not show the service name (Spotify / Yandex Music)
//   ?lang=ru         - card texts in Russian (English by default)
//   ?viz=bars&vizid=3 - audio visualizer: bars | mirror | led | line | fire; data from /api/audio?id=3
//   ?scene=3         - the source whose scene is measured, see contrast.js; data from /api/scene?id=3
//   ?demo=1          - demo card for positioning

const q = new URLSearchParams(location.search);
const hideOnPause = q.get('hideOnPause') !== '0';
const showService = q.get('service') !== '0';
// Card texts: English by default, Russian with ?lang=ru (the plugin passes the OBS UI language).
const RU = q.get('lang') === 'ru';
const TEXT = RU
  ? { label: 'Сейчас играет', demoTitle: 'Очень длинное название трека, чтобы проверить бегущую строку', demoArtist: 'Исполнитель' }
  : { label: 'Now playing', demoTitle: 'A very long track title to check the scrolling text', demoArtist: 'Artist' };
if (RU) document.documentElement.lang = 'ru';
document.getElementById('label').textContent = TEXT.label;
if (q.get('progress') === '0') document.body.classList.add('noprogress');
if (q.get('align') === 'right') document.body.classList.add('right');
const root = document.documentElement;
const hex = (name) => { const v = (q.get(name) || '').replace(/^#/, ''); return /^[0-9a-f]{6}$/i.test(v) ? '#' + v : ''; };
const PALETTE = ['red', 'orange', 'gold', 'lightyellow', 'green', 'mint', 'teal', 'blue', 'purple', 'pink',
  'silver', 'gray', 'dark'];
// The plugin sends only what the skin can do (a detailed variant, shapes, palette, visualizer):
// the capabilities are in each skin's header (data/skins/<name>/skin.css), not here.
root.dataset.skin = /^[a-z0-9][a-z0-9_-]{0,31}$/.test(q.get('skin') || '') ? q.get('skin') : 'classic';
// one-line skins (minimal): "artist — title" in one line of text
const ONE_LINE = q.get('line') === '1';
root.dataset.detailed = q.get('detailed') === '1' ? '1' : '0';
root.dataset.shape = ['square', 'circle'].includes(q.get('shape')) ? q.get('shape') : 'rect';
// ?scale=2|3: the plugin gives the browser a scale× larger frame and draws it back at 1/scale,
// so the card stays the same size on the scene but text and art stay sharp when enlarged.
const ZOOM = ['2', '3'].includes(q.get('scale')) ? Number(q.get('scale')) : 1;
if (ZOOM > 1) root.style.zoom = String(ZOOM);
const opacity = Number(q.get('opacity'));
if (q.get('opacity') !== null && q.get('opacity') !== '' && opacity >= 0 && opacity <= 100)
  root.style.setProperty('--alpha', String(opacity / 100));
// own colors go on <body> so they override the skin colors set on <html>
const body = document.body;
if (hex('accent')) body.style.setProperty('--accent', hex('accent'));
if (hex('fg')) body.style.setProperty('--fg', hex('fg'));
if (hex('bg')) { body.style.setProperty('--custom-bg', hex('bg')); body.classList.add('custom'); }
const bgId = q.get('bgimg') || '', bgVer = q.get('bgv') || '0';
if (/^[0-9]{1,9}$/.test(bgId) && /^[0-9]{1,9}$/.test(bgVer)) {
  document.getElementById('bgimg').style.setProperty('background-image',
    'url("/background?id=' + bgId + '&v=' + bgVer + '")');
  body.classList.add('has-bgimg');
  const pct = (name, lo, hi) => { const v = q.get(name); return /^[0-9]{1,4}$/.test(v || '') && +v >= lo && +v <= hi ? +v : null; };
  const fit = ['contain', 'fill', 'tile'].includes(q.get('bgfit')) ? q.get('bgfit') : 'cover';
  root.dataset.bgfit = fit;
  if (q.get('line') === '1' || fit === 'cover') {
    // "Fill" (and always on one-line skins such as minimal): the image covers the card, zoom picks
    // how much of it shows and the offsets pan across the whole image (0 = left/top edge, 100 = right/bottom).
    panImage(document.getElementById('bgimg'), '/background?id=' + bgId + '&v=' + bgVer,
      pct('bgx', 0, 100) ?? 50, pct('bgy', 0, 100) ?? 50, (pct('bgzoom', 100, 1000) ?? 100) / 100);
  } else {
    if (pct('bgx', 0, 100) !== null) root.style.setProperty('--bgx', pct('bgx', 0, 100) + '%');
    if (pct('bgy', 0, 100) !== null) root.style.setProperty('--bgy', pct('bgy', 0, 100) + '%');
    if (pct('bgzoom', 100, 1000) !== null) root.style.setProperty('--bgzoom', String(pct('bgzoom', 100, 1000) / 100));
  }
}

// Lays the image out in pixels: scaled to cover the box, times zoom, with the spare part split by
// x/y percent, so any part of a large picture can be brought into view.
function panImage(el, url, x, y, zoom) {
  const img = new Image();
  const layout = () => {
    const box = el.parentElement, w = box.clientWidth, h = box.clientHeight;
    if (!img.naturalWidth || !w || !h) return;
    const k = Math.max(w / img.naturalWidth, h / img.naturalHeight) * zoom;
    const dw = img.naturalWidth * k, dh = img.naturalHeight * k;
    el.style.backgroundSize = dw + 'px ' + dh + 'px';
    el.style.backgroundPosition = (w - dw) * x / 100 + 'px ' + (h - dh) * y / 100 + 'px';
  };
  el.classList.add('pan');
  img.onload = () => { layout(); new ResizeObserver(layout).observe(el.parentElement); };
  img.src = url;
}
// Color from the palette, for the skins that use it (own colors, when on, still win). The plugin
// sends it only for skins with "palette: yes" in their header (classic, minimal).
if (PALETTE.includes(q.get('palette'))) root.dataset.palette = q.get('palette');

const $ = (id) => document.getElementById(id);
const card = $('card'), cover = $('cover'), bar = $('bar');
let cur = null;          // {title, artist, cover, status, position, duration, at}
const str = (v) => (typeof v === 'string' ? v : '');
const num = (v) => (typeof v === 'number' && isFinite(v) ? v : 0);
// Only the plugin's own cover endpoint: never load images from other hosts.
const safeCover = (v) => (/^\/cover\?[A-Za-z0-9%._~&=-]*$/.test(str(v)) ? v : '');
let shownKey = '';
// Cover for ?demo=1 (positioning): drawn right here, no external files.
const DEMO_COVER = 'data:image/svg+xml,' + encodeURIComponent(
  "<svg xmlns='http://www.w3.org/2000/svg' width='200' height='200' viewBox='0 0 200 200'><defs><linearGradient id='g' x1='0' y1='0' x2='1' y2='1'>" +
  "<stop offset='0' stop-color='#ff7a59'/><stop offset='.5' stop-color='#a33ea8'/><stop offset='1' stop-color='#2b3fae'/></linearGradient></defs>" +
  "<rect width='200' height='200' fill='url(#g)'/><g fill='none' stroke='#fff' stroke-opacity='.25'><circle cx='100' cy='100' r='70'/><circle cx='100' cy='100' r='52'/><circle cx='100' cy='100' r='34'/></g>" +
  "<path fill='#fff' fill-opacity='.9' d='M112 62 V122 A14 14 0 1 1 104 110 V78 L84 84 V128 A14 14 0 1 1 76 116 V72 Z'/></svg>");
const BLANK = 'data:image/gif;base64,R0lGODlhAQABAAAAACH5BAEAAAAALAAAAAABAAEAAAIBRAA7';

function setLine(el, text) {
  const span = el.firstElementChild;
  if (span.textContent === text) return;
  span.textContent = text;
  el.classList.remove('scroll');
  requestAnimationFrame(() => {
    const over = span.scrollWidth - el.clientWidth;
    if (over > 2) {
      el.style.setProperty('--shift', -(over + 48) + 'px');
      el.style.setProperty('--dur', Math.max(8, over / 25) + 's');
      el.classList.add('scroll');
    }
  });
}

function render(t) {
  const visible = t && t.title && (t.status === 'playing' || (!hideOnPause && t.status !== 'unknown'));
  card.classList.toggle('show', !!visible);
  if (!t || !t.title) return;
  const key = t.title + '|' + t.artist + '|' + t.cover + '|' + (t.serviceName || '');
  if (key !== shownKey) {
    shownKey = key;
    const service = RU && t.serviceName === 'Yandex Music' ? 'Яндекс Музыка' : t.serviceName;
    $('label').textContent = TEXT.label + (showService && service ? ' · ' + service : '');
    setLine($('title'), ONE_LINE && t.artist ? t.artist + ' \u2014 ' + t.title : t.title);
    setLine($('artist'), t.artist || '');
    cover.src = safeCover(t.cover) || (t.demo ? DEMO_COVER : BLANK);
  }
}
cover.onerror = () => { if (cover.src !== BLANK) cover.src = BLANK; };
cover.onload = keepReadable; // every new track sets the cover, a blank one too

async function fetchState() {
  const r = await fetch('/api/state', { cache: 'no-store', credentials: 'omit' });
  if (!r.ok) return null;
  const s = await r.json();
  const raw = s && s.track;
  if (!raw || typeof raw !== 'object') return null;
  const t = {
    title: str(raw.title), artist: str(raw.artist), cover: str(raw.cover), status: str(raw.status),
    serviceName: str(raw.serviceName), position: num(raw.position), duration: num(raw.duration),
  };
  const age = Math.max(0, num(s.now) - num(s.receivedAt));
  // the player closed or stopped responding while playing
  if (t.status === 'playing' && age > 15000) t.status = 'unknown';
  t.at = performance.now() - age;
  return t;
}

async function poll() {
  try { cur = await fetchState(); }
  catch (e) { cur = null; }
  render(cur);
  setTimeout(poll, 1000);
}

// the style is written only when it changes, not on every frame
let shownWidth = null, shownP = null;
function tick() {
  let width = '0', p = '0';
  if (cur && cur.duration > 0) {
    let pos = cur.position;
    if (cur.status === 'playing') pos += (performance.now() - cur.at) / 1000;
    const pct = Math.max(0, Math.min(100, (pos / cur.duration) * 100));
    width = pct + '%';
    p = pct.toFixed(2);
  }
  if (width !== shownWidth) { bar.style.width = width; shownWidth = width; }
  if (p !== shownP) { card.style.setProperty('--p', p); shownP = p; }
  requestAnimationFrame(tick);
}

// Shows the card (the demo track, or the playing one from /api/state) and the visualizer if asked.
function start() {
  if (vizStyle && (vizId || isDemo) && $('viz')) startViz($('viz'));
  if (sceneId) pollScene();

  if (isDemo) {
    cur = { title: TEXT.demoTitle, artist: TEXT.demoArtist, cover: '', status: 'playing', position: 42, duration: 200, at: performance.now(), demo: true };
    render(cur);
  } else poll();
  tick();
}

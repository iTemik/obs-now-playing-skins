// SPDX-License-Identifier: GPL-2.0-or-later
// Tests for the overlay page (data/web/: overlay.html, overlay.css, overlay.js, contrast.js, viz.js) with Node's built-in runner (node --test), no npm packages.
// The page script runs in a vm context with a tiny fake DOM and a fake fetch. The page is checked
// as the plugin serves it: with the built-in skins of data/skins/<id>/ put in at its marks
// (include_page_parts and compose_overlay in src/core/skins.cpp, tested there against this same page).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { existsSync, readdirSync, readFileSync, statSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import vm from 'node:vm';

const repo = (rel) => fileURLToPath(new URL('../../' + rel, import.meta.url));
// overlay.html with its parts (overlay.css, overlay.js, contrast.js, viz.js) put in, as include_page_parts does
const page = readFileSync(repo('data/web/overlay.html'), 'utf8')
  .replace(/<!-- page:([a-z0-9.-]+) -->/g, (m, name) => readFileSync(repo('data/web/' + name), 'utf8'));
const script = page.match(/<script>([\s\S]*?)<\/script>/)[1];
// Built-in skins: folders with skin.css (header "key: value" lines) and art.html for the "+" variant.
const skinDirs = readdirSync(repo('data/skins')).filter((d) => statSync(repo('data/skins/' + d)).isDirectory());
const SKIN = Object.fromEntries(skinDirs.map((id) => {
  const css = readFileSync(repo(`data/skins/${id}/skin.css`), 'utf8');
  const head = css.match(/^\/\*([\s\S]*?)\*\//)[1];
  const key = (k) => (head.match(new RegExp('^\\s*' + k + ':\\s*(.*)$', 'm')) || [])[1]?.trim();
  const yes = (k, def) => (key(k) === undefined ? def : key(k) === 'yes');
  const art = existsSync(repo(`data/skins/${id}/art.html`)) ? readFileSync(repo(`data/skins/${id}/art.html`), 'utf8') : '';
  return [id, { id, css, art, order: Number(key('order') ?? 1000), detailed: art !== '', palette: yes('palette', false),
    shape: yes('shapes', true), viz: yes('visualizer', true), oneLine: yes('one-line', false) }];
}));
const SKINS = Object.values(SKIN).sort((a, b) => a.order - b.order || (a.id < b.id ? -1 : 1)).map((s) => s.id);
const DETAILED_SKINS = SKINS.filter((s) => SKIN[s].detailed);
const html = (() => {
  const parts = SKINS.map((id) => SKIN[id]).map((s) => {
    const k = s.art.indexOf('<!-- ring -->');
    return { css: s.css.trim(), art: (k < 0 ? s.art : s.art.slice(0, k)).trim(), ring: k < 0 ? '' : s.art.slice(k + 13).trim() };
  });
  return page.replace('<!-- skin:css -->', '<style>\n' + parts.map((p) => p.css + '\n').join('') + '</style>')
    .replace('<!-- skin:art -->', parts.filter((p) => p.art).map((p) => p.art).join('\n    '))
    .replace('<!-- skin:ring -->', parts.map((p) => p.ring).join(''));
})();
const header = (name) => readFileSync(fileURLToPath(new URL('../../src/core/' + name, import.meta.url)), 'utf8');
const overlayHpp = header('overlay-url.hpp');
// The strings of `constexpr const char *name[] = {...}` in a C++ header.
const list = (hpp, name) => hpp.match(new RegExp(name + '\\[\\] = \\{([^}]*)\\}'))[1].match(/"[^"]*"/g).map((s) => s.slice(1, -1));
// The strings of `const NAME = [...]` in the page script.
const pageList = (name) => script.match(new RegExp('const ' + name + ' = \\[([^\\]]*)\\]'))[1].match(/'[^']*'/g).map((s) => s.slice(1, -1));

function el() {
  const classes = new Set();
  const props = {};
  const e = {
    textContent: '', src: '', clientWidth: 400, scrollWidth: 100, onerror: null,
    classList: {
      add: (c) => classes.add(c), remove: (c) => classes.delete(c), contains: (c) => classes.has(c),
      toggle: (c, on) => (on ? classes.add(c) : classes.delete(c)),
    },
    style: { setProperty: (k, v) => { props[k] = v; } },
    dataset: {},
    props,
  };
  return e;
}

// Runs the page with ?query and a /api/state response; returns the fake DOM after one poll.
// colors: the computed CSS variables of the card; skinVars: the ones a skin sets on <html>;
// coverColor: a cover of one color, [r, g, b].
// scene: what /api/scene answers.
async function run(query, state, { status = 200, scene = null, colors = {}, coverColor = [0, 0, 0], skinVars = {} } = {}) {
  const ids = ['card', 'cover', 'label', 'title', 'artist', 'bar', 'bgimg', 'meta', 'ring', 'viz'];
  const els = Object.fromEntries(ids.map((id) => [id, el()]));
  for (const id of ['title', 'artist']) els[id].firstElementChild = el();
  const moved = [];
  els.meta.insertBefore = (child) => moved.push(['meta', child]);
  els.ring.appendChild = (child) => moved.push(['ring', child]);
  const sources = [];
  els.bgimg.parentElement = { clientWidth: 300, clientHeight: 30 }; // the card box behind the image
  const root = el();
  root.skinVars = skinVars;
  const body = el();
  const fetches = [];
  // a 2000x1000 picture that loads at once
  const Image = function () {
    Object.defineProperty(this, 'src', { set: (v) => { this.url = v; this.naturalWidth = 2000; this.naturalHeight = 1000; this.onload(); } });
  };
  const ResizeObserver = function () { this.observe = () => {}; };
  // a canvas whose pixels all have the last color painted: #rrggbb, rgba() or the cover
  const canvas = () => {
    let color = [0, 0, 0, 1];
    return { getContext: () => ({
      set fillStyle(css) {
        color = css[0] === '#' ? [1, 3, 5].map((i) => parseInt(css.slice(i, i + 2), 16)).concat(1) : css.match(/[\d.]+/g).map(Number);
      },
      fillRect() {},
      drawImage() { color = [...coverColor, 1]; },
      getImageData: (x, y, w, h) => ({ data: Array.from({ length: w * h }, () => [...color.slice(0, 3), color[3] * 255]).flat() }),
    }) };
  };
  Object.assign(els.cover, { naturalWidth: 300, naturalHeight: 300 });
  Object.assign(els.card, { clientHeight: 260 });
  Object.assign(els.meta, { offsetTop: 150 });
  let resolveDone;
  const done = new Promise((r) => (resolveDone = r));
  const ctx = {
    location: { search: query },
    URLSearchParams,
    document: { getElementById: (id) => els[id], documentElement: root, body, createElement: canvas },
    getComputedStyle: (e) => ({ getPropertyValue: (name) => (e === root ? root.skinVars[name] ?? '' : colors[name]) }),
    performance: { now: () => 1000 },
    requestAnimationFrame: () => {},
    setTimeout: () => resolveDone(),
    fetch: async (url, opts) => {
      fetches.push({ url, opts });
      if (url.startsWith('/api/scene')) return { ok: scene !== null, json: async () => scene };
      return { ok: status === 200, json: async () => state };
    },
    EventSource: function (url) { sources.push(url); this.close = () => {}; },
    isFinite,
    Math,
    Image,
    ResizeObserver,
  };
  vm.createContext(ctx);
  vm.runInContext(script, ctx);
  if (!query.includes('demo=1')) await done;
  return { els, root, body, fetches, sources, moved };
}

const track = (over = {}) => ({
  now: 5000, receivedAt: 4900,
  track: { title: 'Song', artist: 'Band', cover: '/cover?player=sys%3AA&v=1', status: 'playing',
    serviceName: 'Spotify', position: 10, duration: 100, ...over },
});

test('palette and visualizer lists match the plugin', () => {
  assert.deepEqual(pageList('PALETTE'), list(overlayHpp, 'kPalette'));
  const viz = list(header('audio-viz.hpp'), 'kVizStyles');
  assert.deepEqual(pageList('VIZ'), viz);
  // one entry per style in the STYLES table, each drawn along a line and around the cover
  const styles = script.match(/const STYLES = \{([\s\S]*?)\n {2}\};/)[1];
  assert.deepEqual([...styles.matchAll(/^\s*(\w+): \{ line: \w+, circle: \w+ \},$/gm)].map((m) => m[1]), viz);
});

test('built-in skins: eleven folders, Classic and Minimal first', () => {
  assert.deepEqual(SKINS, ['classic', 'minimal', 'nord', 'forest', 'fantasy', 'glass', 'corporate', 'police', 'retro',
    'neon', 'outline']);
  assert.deepEqual(SKINS.filter((s) => SKIN[s].palette), ['classic', 'minimal', 'outline']);
  assert.deepEqual(SKINS.filter((s) => !SKIN[s].shape || !SKIN[s].viz || SKIN[s].oneLine), ['minimal']);
  assert.deepEqual(SKINS.filter((s) => !SKIN[s].detailed), ['minimal', 'neon', 'outline']);
  for (const mark of ['<!-- skin:css -->', '<!-- skin:art -->', '<!-- skin:ring -->']) assert.ok(page.includes(mark), mark);
  assert.ok(!html.includes('<!-- skin:'));
  // the page itself has no skin rules: they live in the skin folders
  for (const s of SKINS) assert.ok(!page.includes(`[data-skin="${s}"]`), s);
});

test('the page applies what the plugin sends (the plugin knows what each skin can do)', async () => {
  for (const skin of SKINS) {
    const c = SKIN[skin];
    let q = `?skin=${skin}`;
    if (c.detailed) q += '&detailed=1';
    if (c.shape) q += '&shape=square';
    if (c.palette) q += '&palette=red';
    if (c.viz) q += '&viz=bars&vizid=2';
    if (c.oneLine) q += '&line=1';
    const r = await run(q, track());
    assert.equal(r.root.dataset.skin, skin);
    assert.equal(r.root.dataset.detailed, c.detailed ? '1' : '0', skin);
    assert.equal(r.root.dataset.shape, c.shape ? 'square' : 'rect', skin);
    assert.equal(r.root.dataset.palette, c.palette ? 'red' : undefined, skin);
    assert.equal(r.root.dataset.viz, c.viz ? 'bars' : undefined, skin);
    assert.equal(r.sources.length, c.viz ? 1 : 0, skin);
  }
});

test('page uses no HTML sinks or eval', () => {
  for (const bad of ['innerHTML', 'outerHTML', 'insertAdjacentHTML', 'document.write', 'eval(', 'new Function'])
    assert.ok(!script.includes(bad), bad);
});

test('fetches only same-origin /api/state', async () => {
  const { fetches } = await run('?x=1&relay=http://evil.example&source=tuna', track());
  assert.equal(fetches.length, 1);
  assert.equal(fetches[0].url, '/api/state');
  assert.equal(fetches[0].opts.credentials, 'omit');
});

test('shows a playing track as text', async () => {
  const { els } = await run('?x=1', track({ title: '<img src=x onerror=alert(1)>' }));
  assert.ok(els.card.classList.contains('show'));
  assert.equal(els.title.firstElementChild.textContent, '<img src=x onerror=alert(1)>');
  assert.equal(els.artist.firstElementChild.textContent, 'Band');
  assert.equal(els.label.textContent, 'Now playing · Spotify');
  assert.equal(els.cover.src, '/cover?player=sys%3AA&v=1');
});

test('service=0 hides the service name', async () => {
  const { els } = await run('?service=0', track());
  assert.equal(els.label.textContent, 'Now playing');
});

test('lang=ru switches the card texts to Russian, anything else stays English', async () => {
  let r = await run('?lang=ru', track());
  assert.equal(r.els.label.textContent, 'Сейчас играет · Spotify');
  assert.equal(r.root.lang, 'ru');
  r = await run('?lang=ru', track({ serviceName: 'Yandex Music' }));
  assert.equal(r.els.label.textContent, 'Сейчас играет · Яндекс Музыка');
  r = await run('?x=1', track({ serviceName: 'Yandex Music' }));
  assert.equal(r.els.label.textContent, 'Now playing · Yandex Music');
  r = await run('?lang=de', track());
  assert.equal(r.els.label.textContent, 'Now playing · Spotify');
  r = await run('?demo=1&lang=ru', track());
  assert.equal(r.els.artist.firstElementChild.textContent, 'Исполнитель');
  r = await run('?demo=1', track());
  assert.equal(r.els.artist.firstElementChild.textContent, 'Artist');
});

test('hides on pause by default, shows with hideOnPause=0', async () => {
  let r = await run('?x=1', track({ status: 'paused' }));
  assert.ok(!r.els.card.classList.contains('show'));
  r = await run('?hideOnPause=0', track({ status: 'paused' }));
  assert.ok(r.els.card.classList.contains('show'));
});

test('a playing track that stopped reporting is hidden', async () => {
  const { els } = await run('?hideOnPause=0', { ...track(), now: 100000, receivedAt: 1000 });
  assert.ok(!els.card.classList.contains('show'));
});

test('nothing playing, server error, or bad JSON shape keep the card hidden', async () => {
  for (const [state, opts] of [[{ now: 1, receivedAt: 0, track: null }, {}], [track(), { status: 500 }],
    [{ track: 'string' }, {}], [{ track: { title: 42 } }, {}]]) {
    const { els } = await run('?x=1', state, opts);
    assert.ok(!els.card.classList.contains('show'));
  }
});

test('covers from other hosts are not loaded', async () => {
  for (const cover of ['https://evil.example/x.png', '//evil.example/x', 'javascript:alert(1)',
    'data:image/svg+xml,<svg/>', '/cover?player=a"b']) {
    const { els } = await run('?x=1', track({ cover }));
    assert.ok(els.cover.src.startsWith('data:image/gif;base64,'), cover);
  }
});

test('accent accepts only 6 hex digits', async () => {
  let r = await run('?accent=ff3b5c', track());
  assert.equal(r.body.props['--accent'], '#ff3b5c');
  r = await run('?accent=%23ABCDEF', track());
  assert.equal(r.body.props['--accent'], '#ABCDEF');
  for (const bad of ['red;background:url(//evil)', 'fff', 'zzzzzz', '']) {
    r = await run('?accent=' + encodeURIComponent(bad), track());
    assert.equal(r.body.props['--accent'], undefined, bad);
  }
});

test('layout options set body classes', async () => {
  const { body } = await run('?progress=0&align=right', track());
  assert.ok(body.classList.contains('noprogress'));
  assert.ok(body.classList.contains('right'));
});

test('demo mode does not fetch', async () => {
  const { els, fetches } = await run('?demo=1', track());
  assert.equal(fetches.length, 0);
  assert.ok(els.card.classList.contains('show'));
});

test('known skins are applied, unknown fall back to classic', async () => {
  for (const skin of SKINS) {
    const { root } = await run('?skin=' + skin, track());
    assert.equal(root.dataset.skin, skin);
  }
  for (const bad of ['', 'evil"] *{}', 'NORD', '__proto__', '-x', 'a'.repeat(33)]) {
    const { root } = await run('?skin=' + encodeURIComponent(bad), track());
    assert.equal(root.dataset.skin, 'classic', bad);
  }
});

test('detailed only when asked', async () => {
  let r = await run('?skin=nord&detailed=1', track());
  assert.equal(r.root.dataset.detailed, '1');
  for (const q of ['?skin=nord', '?detailed=true', '?detailed=' + encodeURIComponent('1"]')]) {
    r = await run(q, track());
    assert.equal(r.root.dataset.detailed, '0', q);
  }
});

test('every skin has a detailed art layer', () => {
  for (const skin of DETAILED_SKINS) {
    assert.ok(html.includes(`class="art art-${skin}"`), skin);
    assert.ok(html.includes(`[data-detailed="1"][data-skin="${skin}"] .art-${skin}`), skin);
  }
  // viking: planks, interlace, engraved runes, shield with axes, iron rim for the circle
  for (const part of ["id='runes'", "class='planks'", "id='nknot'", "class='shield'", "class='rim'"])
    assert.ok(html.includes(part), part);
  assert.ok(!html.includes('mjolnir') && !html.includes('odin') && !html.includes('raven'));
});

test('elven+: the moon is dim behind the text, the stars stay off it', () => {
  const { css, art } = SKIN.fantasy;
  assert.match(css, /\.art-fantasy \.moon \{[^}]*animation: moon-arc [^}]*moon-dim /);
  for (const name of ['moon-dim', 'moon-dim-viz']) {
    const frames = css.match(new RegExp('@keyframes ' + name + ' \\{(.*)\\}'))[1];
    // from the left edge of the text (24 %) to the right edge of the text or the visualizer
    assert.match(frames, /24%, (8[6-9]|9\d)% \{ opacity: \.2; \}/, name);
  }
  // the text and the visualizer take 25.5 % .. 94.5 % of the 440 px card
  const stars = [...art.match(/class="stars"[\s\S]*?<\/svg>/)[0].matchAll(/cx="([\d.]+)%"/g)].map((m) => Number(m[1]));
  assert.ok(stars.length > 0);
  for (const x of stars) assert.ok(x < 25.5 || x > 94.5, `star at ${x} %`);
});

test('scale: zoom 2 or 3 only', async () => {
  for (const [q, want] of [['?scale=2', '2'], ['?scale=3', '3']]) {
    const { root } = await run(q, track());
    assert.equal(root.style.zoom, want, q);
  }
  for (const q of ['', '?scale=1', '?scale=4', '?scale=2.5', '?scale=' + encodeURIComponent('2;color:red')]) {
    const { root } = await run(q, track());
    assert.equal(root.style.zoom, undefined, q);
  }
});

test('background layout: fit, focus and zoom are validated', async () => {
  let r = await run('?bgimg=1&bgv=1&bgfit=contain&bgx=10&bgy=90&bgzoom=150', track());
  assert.equal(r.root.dataset.bgfit, 'contain');
  assert.equal(r.root.props['--bgx'], '10%');
  assert.equal(r.root.props['--bgy'], '90%');
  assert.equal(r.root.props['--bgzoom'], '1.5');
  r = await run('?bgimg=1&bgv=1&bgfit=' + encodeURIComponent('x;}') + '&bgx=101&bgy=-1&bgzoom=99', track());
  assert.equal(r.root.dataset.bgfit, 'cover');
  assert.equal(r.root.props['--bgx'], undefined);
  assert.equal(r.root.props['--bgy'], undefined);
  assert.equal(r.root.props['--bgzoom'], undefined);
  r = await run('?bgfit=tile&bgx=10', track()); // no image: nothing applied
  assert.equal(r.root.dataset.bgfit, undefined);
  assert.equal(r.root.props['--bgx'], undefined);
});

test('palette: classic and minimal only, known colors only', async () => {
  let r = await run('?skin=classic&palette=red', track());
  assert.equal(r.root.dataset.palette, 'red');
  for (const t of ['mint', 'gray', 'dark', 'silver', 'lightyellow']) {
    r = await run('?skin=classic&palette=' + t, track());
    assert.equal(r.root.dataset.palette, t, t);
  }
  r = await run('?skin=minimal&palette=lightyellow', track());
  assert.equal(r.root.dataset.palette, 'lightyellow');
  r = await run('?skin=classic&palette=blue', track());
  assert.equal(r.root.dataset.palette, 'blue');
  // No palette without ?palette= (own skins) or with an unknown one.
  for (const q of ['?skin=classic', '?skin=classic&palette=RED', '?skin=classic&palette=' + encodeURIComponent('red"]')]) {
    r = await run(q, track());
    assert.equal(r.root.dataset.palette, undefined, q);
  }
});

test('palette colors match the plugin (dock tiles)', () => {
  const names = list(overlayHpp, 'kPalette'), accents = list(overlayHpp, 'kPaletteAccents');
  const from = list(overlayHpp, 'kPaletteCardsFrom'), cards = list(overlayHpp, 'kPaletteCards'), to = list(overlayHpp, 'kPaletteCardsTo');
  assert.equal(names.length, accents.length);
  assert.equal(names.length, cards.length);
  assert.equal(names.length, to.length);
  assert.equal(names.length, from.length);
  names.forEach((n, i) => {
    assert.ok(html.includes(`[data-palette="${n}"] { --accent: ${accents[i]}; --palette-card-from: ${from[i]}; --palette-card: ${cards[i]}; --palette-card-to: ${to[i]};`), n);
  });
});

test('minimal: one line "artist — title" that scrolls when too long', async () => {
  const r = await run('?skin=minimal&line=1', track());
  assert.equal(r.root.dataset.skin, 'minimal');
  assert.equal(r.els.title.firstElementChild.textContent, 'Band \u2014 Song');
  const noArtist = await run('?skin=minimal&line=1', track({ artist: '' }));
  assert.equal(noArtist.els.title.firstElementChild.textContent, 'Song');
  const twoLines = await run('?skin=minimal', track());
  assert.equal(twoLines.els.title.firstElementChild.textContent, 'Song');
  assert.ok(html.includes('[data-skin="minimal"] .card {') && html.includes('transition: none'));
});

test('art loads nothing external', () => {
  assert.ok(!/(href|src)=["']?(https?:)?\/\//.test(html));
});

test('shape: rect by default, square and circle on request', async () => {
  for (const [q, want] of [['', 'rect'], ['?shape=square', 'square'], ['?shape=circle', 'circle'],
    ['?shape=triangle', 'rect'], ['?shape=' + encodeURIComponent('circle"]'), 'rect']]) {
    const { root } = await run(q, track());
    assert.equal(root.dataset.shape, want, q);
  }
  for (const shape of ['square', 'circle']) assert.ok(html.includes(`[data-shape="${shape}"] .card`), shape);
});

test('demo shows a built-in cover, real tracks cannot use it', async () => {
  let r = await run('?demo=1', track());
  assert.ok(r.els.cover.src.startsWith('data:image/svg+xml,'));
  r = await run('?x=1', track({ cover: '', demo: true }));
  assert.ok(r.els.cover.src.startsWith('data:image/gif;base64,'));
});

test('every skin has CSS', () => {
  // classic is the page's base CSS; minimal and outline take the palette's card color
  for (const skin of SKINS.filter((s) => !SKIN[s].palette))
    assert.ok(html.includes(`[data-skin="${skin}"] .fill`), skin);
});

test('opacity accepts 0..100 only', async () => {
  let r = await run('?opacity=35', track());
  assert.equal(r.root.props['--alpha'], '0.35');
  r = await run('?opacity=0', track());
  assert.equal(r.root.props['--alpha'], '0');
  for (const bad of ['101', '-1', 'abc', '', '1e9']) {
    r = await run('?opacity=' + bad, track());
    assert.equal(r.root.props['--alpha'], undefined, bad);
  }
});

test('custom colors are validated', async () => {
  let r = await run('?bg=112233&fg=eeeeee', track());
  assert.equal(r.body.props['--custom-bg'], '#112233');
  assert.equal(r.body.props['--fg'], '#eeeeee');
  assert.ok(r.body.classList.contains('custom'));
  r = await run('?bg=' + encodeURIComponent('red;x:url(//e)') + '&fg=1', track());
  assert.equal(r.body.props['--custom-bg'], undefined);
  assert.equal(r.body.props['--fg'], undefined);
  assert.ok(!r.body.classList.contains('custom'));
});

test('fill layout pans across the whole picture', async () => {
  // 2000x1000 on a 300x30 card: cover scale 0.15, zoom 2 -> 600x300, so 300 px and 270 px to pan
  let r = await run('?bgimg=1&bgv=1&bgx=0&bgy=100&bgzoom=200', track());
  assert.equal(r.els.bgimg.style.backgroundSize, '600px 300px');
  assert.equal(r.els.bgimg.style.backgroundPosition, '0px -270px');
  assert.ok(r.els.bgimg.classList.contains('pan'));
  r = await run('?bgimg=1&bgv=1&bgx=100&bgy=50&line=1&bgfit=contain', track()); // one-line skins always fill
  assert.equal(r.els.bgimg.style.backgroundSize, '300px 150px');
  assert.equal(r.els.bgimg.style.backgroundPosition, '0px -60px');
  r = await run('?bgimg=1&bgv=1&bgfit=tile', track()); // other layouts keep the CSS layout
  assert.ok(!r.els.bgimg.classList.contains('pan'));
});

// Computed colors of a card with white text (or dark text on gold), at the default opacity.
const BLUE = { '--panel': '#1f5fd0', '--fg': '#ffffff', '--accent': '#c6dcff', '--alpha': '.8' };
const DARK = { ...BLUE, '--panel': '#0b0c0f' };
const GOLD = { '--panel': '#d9a92c', '--fg': '#2b1d00', '--accent': '#4a3000', '--alpha': '.8' };

test('square: the pane over the cover is only as opaque as the text needs', async () => {
  const pane = async (colors, coverColor) => {
    const { els, body } = await run('?shape=square', track(), { colors, coverColor });
    els.cover.onload();
    return { opacity: Number(body.props['--pane']), halo: body.classList.contains('halo'), color: body.props['--halo'] };
  };
  // the text stands out from the cover: fully transparent, no shadow
  assert.deepEqual(await pane(BLUE, [0, 0, 0]), { opacity: 0, halo: false, color: 'rgba(0, 0, 0, .65)' });
  assert.deepEqual(await pane(GOLD, [255, 255, 255]), { opacity: 0, halo: false, color: 'rgba(255, 255, 255, .65)' });
  // a little too light for white text: the shadow is enough
  assert.deepEqual(await pane(DARK, [120, 120, 120]), { opacity: 0, halo: true, color: 'rgba(0, 0, 0, .65)' });
  // no contrast at all: the pane too, never fully opaque
  for (const [colors, cover] of [[BLUE, [255, 255, 255]], [DARK, [255, 255, 255]], [GOLD, [0, 0, 0]]]) {
    const r = await pane(colors, cover);
    assert.ok(r.halo && r.opacity >= 0.4 && r.opacity <= 0.9, JSON.stringify(r));
  }
  // both texts have to be readable at once: blue reads on black, but not on the gray in between
  const corporate = { '--panel': '#ffffff', '--fg': '#18202b', '--accent': '#0b5bd3', '--alpha': '.8' };
  assert.ok((await pane(corporate, [0, 0, 0])).opacity > 0.6);
});

test('rectangle and circle: a shadow only when the card alone does not carry the text', async () => {
  const halo = async (query, colors) => {
    const { els, body } = await run(query, track(), { colors });
    els.cover.onload();
    // the scene is not known: the Background opacity setting stays
    assert.equal(body.props['--pane'], query.includes('circle') ? String(Number(colors['--alpha'])) : undefined);
    return body.classList.contains('halo');
  };
  for (const shape of ['rect', 'circle']) {
    assert.equal(await halo('?shape=' + shape, DARK), false, shape);
    assert.equal(await halo('?shape=' + shape, { ...DARK, '--alpha': '0.2' }), true, shape);
  }
  // own background image: its colors are not known
  assert.equal(await halo('?bgimg=1&bgv=1', DARK), true);
});

test('a skin with "--halo: none" gets a denser pane instead of the shadow', async () => {
  const pane = async (skinVars) => {
    const { els, body } = await run('?shape=square', track(), { colors: BLUE, coverColor: [130, 130, 130], skinVars });
    els.cover.onload();
    return [body.classList.contains('halo'), Number(body.props['--pane'])];
  };
  const [halo, opacity] = await pane({}), [noHalo, denser] = await pane({ '--halo': ' none' });
  assert.ok(halo && !noHalo && denser > opacity);
  for (const s of ['retro', 'fantasy']) assert.match(SKIN[s].css, /--halo: none;/);
});

// The page after one answer of /api/scene.
async function overScene(query, colors, dark, light, skinVars = {}) {
  const r = await run('?demo=1&scene=4&' + query, track(), { colors, scene: { dark, light }, skinVars });
  await new Promise((done) => setTimeout(done)); // the answer
  r.els.cover.onload();
  return { fetches: r.fetches, halo: r.body.classList.contains('halo'), pane: Number(r.body.props['--pane']),
    disc: Number(r.body.props['--disc']), screen: Number(r.body.props['--screen']) };
}

test('circle: no pane and no disc over a contrasting game, both over a similar one', async () => {
  const dark = await overScene('shape=circle&viz=bars', BLUE, 10, 20);
  assert.deepEqual(dark.fetches.map((f) => f.url), ['/api/scene?id=4']);
  assert.deepEqual([dark.pane, dark.disc, dark.halo], [0, 0, false]);
  const light = await overScene('shape=circle&viz=bars', BLUE, 220, 250);
  assert.ok(light.pane > 0.5 && light.disc > 0.3 && light.halo, JSON.stringify(light));
  // dark text: the other way around
  assert.equal((await overScene('shape=circle&viz=bars', GOLD, 220, 250)).pane, 0);
  assert.ok((await overScene('shape=circle&viz=bars', GOLD, 10, 20)).pane > 0.5);
  // LED has its own colors, fire its own edge
  assert.equal((await overScene('shape=circle&viz=led', GOLD, 10, 20)).disc, 0);
  assert.ok((await overScene('shape=circle&viz=led', GOLD, 220, 250)).disc > 0.3);
  assert.ok(Number.isNaN((await overScene('shape=circle&viz=fire', GOLD, 220, 250)).disc));
});

test('glass: clear over a dark game, smoked over a light one, in between when not known', async () => {
  assert.match(SKIN.glass.css, /--pane: auto;/);
  const glass = { ...BLUE, '--panel': '#1a243a', '--accent': '#a6e0ff' }, auto = { '--pane': 'auto' };
  assert.equal((await overScene('skin=glass', glass, 10, 30, auto)).pane, 0);
  assert.ok((await overScene('skin=glass', glass, 230, 250, auto)).pane > 0.5);
  assert.equal((await overScene('skin=glass', glass, null, null, auto)).pane, 0.5);
});

test('rectangle: a known scene can do without the shadow and the LED screen', async () => {
  assert.deepEqual([(await overScene('viz=led', BLUE, 10, 20)).halo, (await overScene('viz=led', BLUE, 230, 250)).halo], [false, true]);
  assert.ok((await overScene('viz=led', BLUE, 10, 20)).screen < (await overScene('viz=led', BLUE, 230, 250)).screen);
});

test('the scene is asked for only with a numeric id', async () => {
  for (const bad of ['', '&scene=', '&scene=1%26x', '&scene=http://evil.example']) {
    const { fetches } = await run('?demo=1' + bad, track());
    assert.equal(fetches.length, 0, bad);
  }
});

test('LED: the dark screen is only as opaque as the card needs, the other styles have none', async () => {
  const screen = async (colors, style = 'led', shape = 'rect') => {
    const { els, body } = await run(`?demo=1&viz=${style}&shape=${shape}`, track(), { colors });
    els.cover.onload();
    return body.props['--screen'];
  };
  assert.equal(await screen(DARK), '0');
  const blue = Number(await screen(BLUE)), gold = Number(await screen(GOLD));
  assert.ok(blue > 0 && blue < gold && gold < 0.9, `${blue} ${gold}`);
  for (const style of ['bars', 'mirror', 'line', 'fire']) assert.equal(await screen(GOLD, style), undefined, style);
  assert.equal(await screen(GOLD, 'led', 'circle'), undefined);
  // the colors it is worked out for are the ones viz.js lights the cells with
  const led = script.match(/const LED = \[(.*)\];/)[1], needs = script.match(/const LED_NEEDS = (.*); /)[1];
  for (const c of ['[60, 220, 90]', '[245, 60, 50]']) assert.ok(led.includes(c) && needs.includes(c), c);
});

test('the pane has the palette color in every shape', () => {
  // the default comes first: [data-palette] has the same specificity
  assert.ok(html.indexOf('--panel: #0e1016') < html.indexOf('[data-palette] { --panel: var(--palette-card); }'));
});

test('background image only from the plugin, by numeric id', async () => {
  let r = await run('?bgimg=3&bgv=7', track());
  assert.equal(r.els.bgimg.props['background-image'], 'url("/background?id=3&v=7")');
  assert.ok(r.body.classList.contains('has-bgimg'));
  for (const bad of ['?bgimg=' + encodeURIComponent('https://evil/x.png'), '?bgimg=1")%20x', '?bgimg=..%2Fx', '?bgimg=1&bgv=a']) {
    r = await run(bad, track());
    assert.equal(r.els.bgimg.props['background-image'], undefined, bad);
    assert.ok(!r.body.classList.contains('has-bgimg'));
  }
});

test('CSS loads nothing from other hosts', () => {
  const style = [...html.matchAll(/<style>([\s\S]*?)<\/style>/g)].map((m) => m[1]).join('\n');
  assert.ok(style.includes('[data-skin="nord"]')); // the skins' CSS too
  for (const m of style.matchAll(/url\(\s*["']?([^"')]*)/g))
    assert.ok(m[1].startsWith('data:image/svg+xml,'), m[1]);
  assert.ok(!/@import|@font-face/.test(style));
});

test('visualizer is off unless asked', async () => {
  const { root, sources } = await run('?x=1', track());
  assert.equal(root.dataset.viz, undefined);
  assert.equal(sources.length, 0);
});

test('visualizer streams only from same-origin /api/audio', async () => {
  const { root, sources, moved } = await run('?x=1&viz=bars&vizid=4', track());
  assert.equal(root.dataset.viz, 'bars');
  assert.deepEqual(sources, ['/api/audio?id=4']);
  assert.equal(moved.length, 0); // rectangle: stays right of the text
  const line = await run('?x=1&viz=line&vizid=12&shape=circle', track());
  assert.deepEqual(line.sources, ['/api/audio?id=12&wave=1']);
  assert.equal(line.moved[0][0], 'ring');
  const sq = await run('?x=1&viz=fire&vizid=1&shape=square', track());
  assert.equal(sq.moved[0][0], 'meta');
});

test('mirrored bars and LED matrix fit every shape', async () => {
  for (const style of ['mirror', 'led']) {
    const rect = await run('?x=1&viz=' + style + '&vizid=2', track());
    assert.equal(rect.root.dataset.viz, style);
    assert.deepEqual(rect.sources, ['/api/audio?id=2']); // spectrum only, no waveform
    assert.equal(rect.moved.length, 0);
    const sq = await run('?x=1&viz=' + style + '&vizid=2&shape=square', track());
    assert.equal(sq.moved[0][0], 'meta');
    const circle = await run('?x=1&viz=' + style + '&vizid=2&shape=circle', track());
    assert.equal(circle.moved[0][0], 'ring');
  }
});

test('visualizer ignores bad parameters', async () => {
  for (const qs of ['?x=1&viz=bars', '?x=1&viz=bars&vizid=1%26evil', '?x=1&viz=bars&vizid=http://evil.example',
    '?x=1&viz=<b>&vizid=1', '?x=1&viz=bars&vizid=1234567890']) {
    const { root, sources } = await run(qs, track());
    assert.equal(root.dataset.viz, undefined, qs);
    assert.equal(sources.length, 0, qs);
  }
});

test('demo card shows the visualizer without a stream', async () => {
  const { root, sources } = await run('?x=1&demo=1&viz=fire', track());
  assert.equal(root.dataset.viz, 'fire');
  assert.equal(sources.length, 0);
});

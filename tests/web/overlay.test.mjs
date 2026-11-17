// Tests for data/web/overlay.html with Node's built-in runner (node --test), no npm packages.
// The page script runs in a vm context with a tiny fake DOM and a fake fetch.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import vm from 'node:vm';

const html = readFileSync(fileURLToPath(new URL('../../data/web/overlay.html', import.meta.url)), 'utf8');
const script = html.match(/<script>([\s\S]*?)<\/script>/)[1];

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
    props,
  };
  return e;
}

// Runs the page with ?query and a /api/state response; returns the fake DOM after one poll.
async function run(query, state, { status = 200 } = {}) {
  const ids = ['card', 'cover', 'label', 'title', 'artist', 'bar'];
  const els = Object.fromEntries(ids.map((id) => [id, el()]));
  for (const id of ['title', 'artist']) els[id].firstElementChild = el();
  const root = el();
  const body = el();
  const fetches = [];
  let resolveDone;
  const done = new Promise((r) => (resolveDone = r));
  const ctx = {
    location: { search: query, protocol: 'http:' },
    URLSearchParams,
    document: { getElementById: (id) => els[id], documentElement: root, body },
    performance: { now: () => 1000 },
    requestAnimationFrame: () => {},
    setTimeout: () => resolveDone(),
    fetch: async (url, opts) => {
      fetches.push({ url, opts });
      return { ok: status === 200, json: async () => state };
    },
    isFinite,
    Math,
  };
  vm.createContext(ctx);
  vm.runInContext(script, ctx);
  if (!query.includes('demo=1')) await done;
  return { els, root, body, fetches };
}

const track = (over = {}) => ({
  now: 5000, receivedAt: 4900,
  track: { title: 'Song', artist: 'Band', cover: '/cover?tab=sys%3AA&v=1', status: 'playing',
    serviceName: 'Spotify', position: 10, duration: 100, ...over },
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
  assert.equal(els.label.textContent, 'Сейчас играет · Spotify');
  assert.equal(els.cover.src, '/cover?tab=sys%3AA&v=1');
});

test('service=0 hides the service name', async () => {
  const { els } = await run('?service=0', track());
  assert.equal(els.label.textContent, 'Сейчас играет');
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
    'data:image/svg+xml,<svg/>', '/cover?tab=a"b']) {
    const { els } = await run('?x=1', track({ cover }));
    assert.ok(els.cover.src.startsWith('data:image/gif;base64,'), cover);
  }
});

test('accent accepts only 6 hex digits', async () => {
  let r = await run('?accent=ff3b5c', track());
  assert.equal(r.root.props['--accent'], '#ff3b5c');
  r = await run('?accent=%23ABCDEF', track());
  assert.equal(r.root.props['--accent'], '#ABCDEF');
  for (const bad of ['red;background:url(//evil)', 'fff', 'zzzzzz', '']) {
    r = await run('?accent=' + encodeURIComponent(bad), track());
    assert.equal(r.root.props['--accent'], undefined, bad);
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

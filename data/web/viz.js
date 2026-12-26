// SPDX-License-Identifier: GPL-2.0-or-later
// The audio visualizer of the overlay card. It runs in the same function as overlay.js and uses its
// q, root, $ and card, and luminance() of contrast.js; start() in overlay.js calls startViz().

// ---- Audio visualizer (?viz=bars|mirror|led|line|fire&vizid=N) ----
// The browser source cannot hear the sound: the plugin analyzes an OBS audio source and streams
// 64 spectrum bands (and with wave=1 a 128-point waveform) as server-sent events from /api/audio.
// With ?demo=1 and no sound coming, the data is made up here, so it can be positioned without music.
const VIZ = ['bars', 'mirror', 'led', 'line', 'fire'];
const vizStyle = VIZ.includes(q.get('viz')) ? q.get('viz') : '';
const vizId = /^[0-9]{1,9}$/.test(q.get('vizid') || '') ? q.get('vizid') : '';
const isDemo = q.get('demo') === '1';
const NB = 64, NW = 128;
const target = new Float32Array(NB), level = new Float32Array(NB), peak = new Float32Array(NB);
const wave = new Float32Array(NW);
let vizActive = false;

function decodeHex(s, out, scale, offset) {
  for (let i = 0; i < out.length; i++) out[i] = parseInt(s.substr(i * 2, 2), 16) / scale - offset;
}

function connectAudio() {
  if (typeof EventSource !== 'function') return;
  const es = new EventSource('/api/audio?id=' + vizId + (vizStyle === 'line' ? '&wave=1' : ''));
  es.onmessage = (e) => {
    let d;
    try { d = JSON.parse(e.data); } catch (err) { return; }
    if (!d || typeof d.b !== 'string' || !/^[0-9a-f]{128}$/.test(d.b)) return;
    vizActive = d.a === 1;
    decodeHex(d.b, target, 255, 0);
    if (typeof d.w === 'string' && /^[0-9a-f]{256}$/.test(d.w)) decodeHex(d.w, wave, 127.5, 1);
  };
  // the stream ends when the visualizer is turned off or OBS restarts the server: try again later
  es.onerror = () => { es.close(); vizActive = false; target.fill(0); wave.fill(0); setTimeout(connectAudio, 3000); };
}

function demoData(t) {
  const beat = Math.pow(0.5 + 0.5 * Math.cos(t * Math.PI * 4), 6); // 120 bpm kick
  for (let i = 0; i < NB; i++) {
    const bass = Math.exp(-((i - 6) ** 2) / 30) * (0.45 + 0.5 * beat);
    const mid = Math.exp(-((i - 24 - 6 * Math.sin(t * 0.9)) ** 2) / 60) * (0.5 + 0.2 * Math.sin(t * 5.3 + i * 0.7));
    const hi = 0.22 * (0.5 + 0.5 * Math.sin(t * 9.1 + i * 1.3)) * (1 - i / NB);
    target[i] = Math.min(1, bass + mid + hi + 0.05);
  }
  for (let i = 0; i < NW; i++) {
    const x = i / NW * Math.PI * 2;
    wave[i] = (0.35 + 0.4 * beat) * Math.sin(x * 2) + 0.18 * Math.sin(x * 7 + t * 3) + 0.08 * Math.sin(x * 19 - t * 5);
  }
}

function startViz(canvas) {
  root.dataset.viz = vizStyle;
  const shape = root.dataset.shape;
  // square: a strip on top of the text block; circle: around the cover ring
  if (shape === 'square') $('meta').insertBefore(canvas, $('meta').firstChild);
  if (shape === 'circle') $('ring').appendChild(canvas);
  if (vizId) connectAudio();
  const g = canvas.getContext && canvas.getContext('2d');
  if (!g) return;
  let px = 1, cw = 0, ch = 0, last = performance.now(), agc = 0.5, waveGain = 1;
  let colors = null, t = 0;

  function rgb(css, fallback) {
    g.fillStyle = fallback; g.fillStyle = (css || '').trim() || fallback;
    const v = g.fillStyle; // the canvas normalizes any CSS color to #rrggbb or rgba()
    if (v[0] === '#') return [1, 3, 5].map((i) => parseInt(v.substr(i, 2), 16));
    const m = v.match(/[\d.]+/g) || [255, 255, 255];
    return [+m[0], +m[1], +m[2]];
  }
  const mix = (a, b, t) => a.map((v, i) => Math.round(v + (b[i] - v) * t));
  const css = (c, a) => 'rgba(' + c[0] + ',' + c[1] + ',' + c[2] + ',' + (a === undefined ? 1 : a) + ')';
  function readColors() {
    const st = getComputedStyle(canvas);
    const accent = rgb(st.getPropertyValue('--accent'), '#2787f5');
    // dark text means a light card: the bars get darker toward the tip, not lighter
    const far = luminance(rgb(st.getPropertyValue('--fg'), '#fff')) < 0.18 ? [0, 0, 0] : [255, 255, 255];
    colors = { accent: mix(accent, far, 0.2), light: mix(accent, far, 0.6) };
  }

  function fit() {
    const w = canvas.offsetWidth, h = canvas.offsetHeight;
    const p = ZOOM * (window.devicePixelRatio || 1);
    if (w === cw && h === ch && p === px) return;
    cw = w; ch = h; px = p;
    canvas.width = Math.max(1, Math.round(w * p));
    canvas.height = Math.max(1, Math.round(h * p));
  }

  // `count` values from `arr` (level or peak), the largest of each group of bands; the top bands
  // rarely move, so only the first 56 are used. Every group has at least one band.
  // The result is a buffer kept per array and count (no allocation per frame): use it before the
  // next call with the same array and count.
  const maxBufs = new Map();
  function maxOf(arr, count) {
    const key = (arr === peak ? 'p' : 'l') + count;
    let out = maxBufs.get(key);
    if (!out) maxBufs.set(key, out = new Float32Array(count));
    for (let i = 0; i < count; i++) {
      const a = Math.floor(i * 56 / count), b = Math.max(a + 1, Math.floor((i + 1) * 56 / count));
      let m = 0;
      for (let k = a; k < b; k++) m = Math.max(m, arr[Math.min(NB - 1, k)]);
      out[i] = m;
    }
    return out;
  }
  const lv = (v) => Math.min(1, v * agc);
  // Gradients depend only on the layout (canvas size, ring radii), not on the music: one per slot,
  // made again only when its key changes. `make` returns a new gradient with its color stops.
  const grads = new Map();
  function gradient(slot, key, make) {
    const hit = grads.get(slot);
    if (hit && hit.key === key) return hit.grad;
    const grad = make();
    grads.set(slot, { key, grad });
    return grad;
  }
  // Reused [x, y] points for the fire waves (filled and used right away each frame).
  const ptsBufs = new Map();
  function points(n) {
    let pts = ptsBufs.get(n);
    if (!pts) ptsBufs.set(n, pts = Array.from({ length: n }, () => [0, 0]));
    return pts;
  }

  function smooth(dt) {
    let top = 0;
    for (let i = 0; i < NB; i++) {
      const tv = target[i];
      level[i] += (tv - level[i]) * Math.min(1, dt * (tv > level[i] ? 30 : 7));
      peak[i] = Math.max(level[i], peak[i] - dt * 0.6);
      top = Math.max(top, level[i]);
    }
    // gentle auto gain: quiet music still moves, loud music does not stick to the top
    const want = top > 0.05 ? Math.min(1.8, Math.max(1, 0.92 / top)) : agc;
    agc += (want - agc) * Math.min(1, dt * (want < agc ? 4 : 0.5));
    let wp = 0;
    for (let i = 0; i < NW; i++) wp = Math.max(wp, Math.abs(wave[i]));
    const wg = wp > 0.01 ? Math.min(8, 0.9 / wp) : waveGain;
    waveGain += (wg - waveGain) * Math.min(1, dt * (wg < waveGain ? 6 : 0.8));
  }

  // ---- linear layouts (rectangle, square) ----
  function barsLine(w, h) {
    const n = shape === 'rect' ? 14 : 24, gap = shape === 'rect' ? 3 : 3.5;
    const bw = (w - gap * (n - 1)) / n;
    const vals = maxOf(level, n);
    g.fillStyle = gradient('barsLine', h, () => {
      const grad = g.createLinearGradient(0, h, 0, 0);
      grad.addColorStop(0, css(colors.accent)); grad.addColorStop(1, css(colors.light));
      return grad;
    });
    for (let i = 0; i < n; i++) {
      const bh = Math.max(2, lv(vals[i]) * h);
      const x = i * (bw + gap);
      g.beginPath();
      if (g.roundRect) g.roundRect(x, h - bh, bw, bh, Math.min(bw / 2, 2)); else g.rect(x, h - bh, bw, bh);
      g.fill();
    }
    const pk = maxOf(peak, n);
    g.fillStyle = css(colors.light, 0.9);
    for (let i = 0; i < n; i++) g.fillRect(i * (bw + gap), h - Math.max(2, lv(pk[i]) * h) - 3, bw, 1.5);
  }

  // mirrored bars: each bar grows up and down from the center line by the same amount
  function mirrorLine(w, h) {
    const n = shape === 'rect' ? 14 : 24, gap = shape === 'rect' ? 3 : 3.5;
    const bw = (w - gap * (n - 1)) / n, mid = h / 2;
    const vals = maxOf(level, n);
    g.fillStyle = gradient('mirrorLine', h, () => {
      const grad = g.createLinearGradient(0, 0, 0, h);
      grad.addColorStop(0, css(colors.light)); grad.addColorStop(0.5, css(colors.accent)); grad.addColorStop(1, css(colors.light));
      return grad;
    });
    for (let i = 0; i < n; i++) {
      const bh = Math.max(2, lv(vals[i]) * h);
      const x = i * (bw + gap);
      g.beginPath();
      if (g.roundRect) g.roundRect(x, mid - bh / 2, bw, bh, Math.min(bw / 2, 2)); else g.rect(x, mid - bh / 2, bw, bh);
      g.fill();
    }
  }

  // LED matrix: columns of square cells lit from the bottom, green -> yellow -> red at the top;
  // unlit cells stay faintly visible, the peak of each column lingers as one lit cell
  const LED = [[60, 220, 90], [250, 210, 40], [245, 60, 50]];
  const ledColor = (f) => (f < 0.6 ? 0 : f < 0.85 ? 1 : 2); // index in LED; f: cell height, 0 bottom .. 1 top
  // the six cell styles, made once: LED_STYLE[color * 2 + lit]
  const LED_STYLE = LED.flatMap((c) => [css(c, 0.13), css(c, 1)]);
  function ledLine(w, h) {
    const gap = 2, n = shape === 'rect' ? 16 : 28;
    const cell = (w - gap * (n - 1)) / n;
    const rows = Math.max(3, Math.floor((h + gap) / (cell + gap)));
    const ch2 = (h - gap * (rows - 1)) / rows; // cells fill the height exactly, close to square
    const vals = maxOf(level, n), pk = maxOf(peak, n);
    // grouped by cell style, so the style is set once per style (the cells never touch)
    for (let st = 0; st < LED_STYLE.length; st++) {
      const color = st >> 1, litStyle = (st & 1) === 1;
      g.fillStyle = LED_STYLE[st];
      for (let i = 0; i < n; i++) {
        const on = Math.round(lv(vals[i]) * rows), top = Math.min(rows, Math.max(on, Math.round(lv(pk[i]) * rows)));
        const x = i * (cell + gap);
        for (let r = 0; r < rows; r++) {
          if (ledColor((r + 0.5) / rows) !== color) continue;
          const lit = r < on || (r === top - 1 && top > on);
          if (lit === litStyle) g.fillRect(x, h - (r + 1) * ch2 - r * gap, cell, ch2);
        }
      }
    }
  }

  function pulseLine(w, h) {
    const mid = h / 2;
    g.lineWidth = 2; g.lineJoin = 'round'; g.lineCap = 'round';
    g.strokeStyle = css(colors.light);
    g.shadowColor = css(colors.accent); g.shadowBlur = 6;
    g.beginPath();
    for (let i = 0; i < NW; i++) {
      const x = i / (NW - 1) * w;
      const y = mid - Math.max(-1, Math.min(1, wave[i] * waveGain)) * (h / 2 - 3);
      if (i) g.lineTo(x, y); else g.moveTo(x, y);
    }
    g.stroke();
    g.shadowBlur = 0;
  }

  // ---- fire: three smooth filled waves, one over the other: crimson at the back (tallest, follows
  //      the slowly falling peaks), magenta in the middle, orange-yellow in front (lowest, quickest).
  //      Each layer reads the spectrum a little shifted and sways on its own, so the crests do not
  //      line up; a soft glow of the layer's color makes them look lit. ----
  const FIRE = [ // [base color, top color, height, rise rate, fall rate, band shift, sway speed]
    [[205, 24, 52], [255, 84, 92], 1.0, 6, 1.6, 0, 0.7],
    [[226, 50, 140], [255, 120, 190], 0.78, 10, 3, 2, 1.1],
    [[255, 130, 20], [255, 222, 70], 0.55, 16, 5, 1, 1.6]];
  const fireVals = FIRE.map(() => null);
  // smoothed heights (0..1) of `n` points of layer k
  function fireLayer(k, n, dt) {
    const [, , scale, up, down, shift, sway] = FIRE[k];
    if (!fireVals[k] || fireVals[k].length !== n) fireVals[k] = new Float32Array(n);
    const v = fireVals[k], src = k === 0 ? maxOf(peak, n + 2) : maxOf(level, n + 2);
    for (let i = 0; i < n; i++) {
      const want = Math.min(1, (0.1 + lv(src[i + shift]) * 0.9) * scale *
        (0.9 + 0.1 * Math.sin(t * sway * 2.1 + i * 1.7 + k * 2.3)));
      v[i] += (want - v[i]) * Math.min(1, dt * (want > v[i] ? up : down));
    }
    return v;
  }
  // a smooth curve through the points: quadratic segments between the midpoints
  function smoothThrough(pts, closed) {
    const n = pts.length, mid = (a, b) => [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2];
    if (closed) {
      const m0 = mid(pts[n - 1], pts[0]);
      g.moveTo(m0[0], m0[1]);
      for (let i = 0; i < n; i++) { const m = mid(pts[i], pts[(i + 1) % n]); g.quadraticCurveTo(pts[i][0], pts[i][1], m[0], m[1]); }
      return;
    }
    g.lineTo(pts[0][0], pts[0][1]);
    for (let i = 1; i < n - 1; i++) { const m = mid(pts[i], pts[i + 1]); g.quadraticCurveTo(pts[i][0], pts[i][1], m[0], m[1]); }
    g.lineTo(pts[n - 1][0], pts[n - 1][1]);
  }
  // fill of layer k: its gradient (kept while `key`, the layout, stays the same) and glow
  function fireFill(k, slot, key, make) {
    const [c0, c1] = FIRE[k];
    g.fillStyle = gradient(slot + k, key, () => {
      const grad = make();
      grad.addColorStop(0, css(c0, 0.92)); grad.addColorStop(1, css(c1, 0.92));
      return grad;
    });
    g.shadowColor = css(c1, 0.8); g.shadowBlur = 7;
  }

  function fireLine(w, h, dt) {
    const n = shape === 'rect' ? 9 : 13, top = 3, room = h - top;
    for (let k = 0; k < FIRE.length; k++) {
      const v = fireLayer(k, n, dt), pts = points(n + 2);
      // the ends lean down to the base, so each layer is a hill range standing on the bottom edge
      for (let i = 0; i < n + 2; i++) {
        pts[i][0] = i / (n + 1) * w;
        pts[i][1] = i === 0 || i === n + 1 ? h - room * 0.06 : h - v[i - 1] * room;
      }
      g.beginPath();
      g.moveTo(0, h);
      smoothThrough(pts, false);
      g.lineTo(w, h);
      g.closePath();
      fireFill(k, 'fireLine', h, () => g.createLinearGradient(0, h, 0, top));
      g.fill();
    }
    g.shadowBlur = 0;
  }

  // ---- circle: around the cover ring. R0: where the rays start (just outside the ring),
  //      LEN: how long they can grow, up to the canvas edge. Set from the layout in frame(). ----
  let R0 = 94, LEN = 50;
  // angle of value i of n on one half: bass on top, highs at the bottom, mirrored left/right
  const ang = (i, n, side) => -Math.PI / 2 + (side ? -1 : 1) * (i + 0.5) / n * Math.PI;

  function barsCircle(c) {
    const n = 48, vals = maxOf(level, n);
    g.strokeStyle = gradient('barsCircle', c + '|' + R0 + '|' + LEN, () => {
      const grad = g.createRadialGradient(c, c, R0, c, c, R0 + LEN);
      grad.addColorStop(0, css(colors.accent)); grad.addColorStop(1, css(colors.light));
      return grad;
    }); g.lineCap = 'round'; g.lineWidth = 3.6;
    g.beginPath();
    for (let side = 0; side < 2; side++)
      for (let i = 0; i < n; i++) {
        const a = ang(i, n, side), len = 1.5 + lv(vals[i]) * LEN;
        g.moveTo(c + Math.cos(a) * (R0 + 1.5), c + Math.sin(a) * (R0 + 1.5));
        g.lineTo(c + Math.cos(a) * (R0 + 1.5 + len), c + Math.sin(a) * (R0 + 1.5 + len));
      }
    g.stroke();
  }

  // mirrored rays: each ray grows both ways from a center ring, outward and toward the cover
  function mirrorCircle(c) {
    const n = 48, vals = maxOf(level, n), mid = R0 + 1.5 + LEN / 2;
    g.strokeStyle = gradient('mirrorCircle', c + '|' + R0 + '|' + LEN, () => {
      const grad = g.createRadialGradient(c, c, R0, c, c, R0 + LEN + 2);
      grad.addColorStop(0, css(colors.light)); grad.addColorStop(0.5, css(colors.accent)); grad.addColorStop(1, css(colors.light));
      return grad;
    }); g.lineCap = 'round'; g.lineWidth = 3.6;
    g.beginPath();
    for (let side = 0; side < 2; side++)
      for (let i = 0; i < n; i++) {
        const a = ang(i, n, side), half = 0.75 + lv(vals[i]) * (LEN / 2 - 1);
        g.moveTo(c + Math.cos(a) * (mid - half), c + Math.sin(a) * (mid - half));
        g.lineTo(c + Math.cos(a) * (mid + half), c + Math.sin(a) * (mid + half));
      }
    g.stroke();
  }

  // LED rays: each ray is a column of cells standing on the ring, green at the ring, red at the tip
  function ledCircle(c) {
    const n = 48, rows = Math.max(5, Math.round(LEN / 6)), gap = 1, vals = maxOf(level, n), pk = maxOf(peak, n);
    const seg = (LEN + 1 - gap * (rows - 1)) / rows;
    g.lineCap = 'butt'; g.lineWidth = 4;
    // In drawing order, one stroke per cell: neighboring cells of a ray are 1 px apart, so their
    // soft edges share pixels and grouping them by style would change the picture at scale 1.
    // The style strings are made once and set only when they change.
    let style = '';
    for (let side = 0; side < 2; side++)
      for (let i = 0; i < n; i++) {
        const a = ang(i, n, side), ca = Math.cos(a), sa = Math.sin(a);
        const on = Math.round(lv(vals[i]) * rows), top = Math.min(rows, Math.max(on, Math.round(lv(pk[i]) * rows)));
        for (let r = 0; r < rows; r++) {
          const lit = r < on || (r === top - 1 && top > on);
          const r0 = R0 + 1.5 + r * (seg + gap);
          const st = LED_STYLE[ledColor((r + 0.5) / rows) * 2 + (lit ? 1 : 0)];
          if (st !== style) g.strokeStyle = style = st;
          g.beginPath();
          g.moveTo(c + ca * r0, c + sa * r0);
          g.lineTo(c + ca * (r0 + seg), c + sa * (r0 + seg));
          g.stroke();
        }
      }
  }

  function pulseCircle(c) {
    g.lineWidth = 2; g.lineJoin = 'round';
    g.strokeStyle = css(colors.light);
    g.shadowColor = css(colors.accent); g.shadowBlur = 6;
    g.beginPath();
    const n = NW * 2;
    for (let s = 0; s <= n; s++) {
      const i = s < NW ? s : n - 1 - s < 0 ? 0 : n - 1 - s; // mirrored, so the line closes smoothly
      const th = -Math.PI / 2 + s / n * Math.PI * 2;
      const r = R0 + LEN / 2 + Math.max(-1, Math.min(1, wave[i] * waveGain)) * (LEN / 2 - 1);
      const x = c + Math.cos(th) * r, y = c + Math.sin(th) * r;
      if (s) g.lineTo(x, y); else g.moveTo(x, y);
    }
    g.stroke();
    g.shadowBlur = 0;
  }

  // Point s of 2n around the ring in the order of the curve: by angle, from -pi. The points are
  // on fixed rays (only their radius moves), so the order is worked out once per n, not per frame.
  const fireOrders = new Map();
  function fireOrder(n) {
    let order = fireOrders.get(n);
    if (order) return order;
    const m = n * 2, at = [];
    for (let s = 0; s < m; s++) {
      const a = ang(s < n ? s : m - 1 - s, n, s >= n);
      at.push(Math.atan2(Math.sin(a), Math.cos(a)));
    }
    order = at.map((_, s) => s).sort((p, q) => at[p] - at[q]);
    fireOrders.set(n, order);
    return order;
  }

  // the three waves bent around the ring: bass on top, highs at the bottom, mirrored left/right
  function fireCircle(c, dt) {
    const n = 14, m = n * 2, order = fireOrder(n);
    for (let k = 0; k < FIRE.length; k++) {
      const v = fireLayer(k, n, dt), pts = points(m);
      for (let j = 0; j < m; j++) {
        const s = order[j], i = s < n ? s : m - 1 - s, a = ang(i, n, s >= n);
        const r = R0 + v[i] * LEN;
        pts[j][0] = c + Math.cos(a) * r;
        pts[j][1] = c + Math.sin(a) * r;
      }
      g.beginPath();
      smoothThrough(pts, true);
      g.moveTo(c + R0, c);
      g.arc(c, c, R0, 0, Math.PI * 2, true); // cut out the ring: the waves stand on it
      fireFill(k, 'fireCircle', c + '|' + R0 + '|' + LEN, () => g.createRadialGradient(c, c, R0, c, c, R0 + LEN));
      g.fill('evenodd');
    }
    g.shadowBlur = 0;
  }

  let wasShown = false;
  // Each style of VIZ draws in two places: along a line (rectangle and square) and around the
  // cover (circle). A new style is two functions here, one line in this table and in VIZ, and its
  // id in kVizStyles (audio-viz.hpp) with a name in the locale files.
  const STYLES = {
    bars: { line: barsLine, circle: barsCircle },
    mirror: { line: mirrorLine, circle: mirrorCircle },
    led: { line: ledLine, circle: ledCircle },
    line: { line: pulseLine, circle: pulseCircle },
    fire: { line: fireLine, circle: fireCircle },
  };
  const style = STYLES[vizStyle];
  function frame() {
    requestAnimationFrame(frame);
    const now = performance.now(), dt = Math.min(0.1, (now - last) / 1000);
    last = now;
    const shown = card.classList.contains('show');
    if (!shown) { // nothing to draw while the card is hidden
      if (wasShown) { g.setTransform(1, 0, 0, 1, 0, 0); g.clearRect(0, 0, canvas.width, canvas.height); }
      wasShown = false;
      return;
    }
    wasShown = true;
    if (!colors) readColors();
    if (isDemo && !vizActive) demoData(now / 1000);
    fit();
    smooth(dt);
    t += dt;
    g.setTransform(1, 0, 0, 1, 0, 0);
    g.clearRect(0, 0, canvas.width, canvas.height);
    g.setTransform(px, 0, 0, px, 0, 0);
    if (shape === 'circle') {
      const c = cw / 2;
      R0 = $('ring').offsetWidth / 2 + 4;
      LEN = Math.max(12, c - R0 - 4);
      style.circle(c, dt);
    } else {
      style.line(cw, ch, dt);
    }
  }
  requestAnimationFrame(frame);
}

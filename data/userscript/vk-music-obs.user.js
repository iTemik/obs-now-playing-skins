// ==UserScript==
// @name         VK Музыка → OBS (now playing)
// @namespace    vk-obs-music
// @version      0.1.0
// @description  Отправляет текущий трек VK Музыки в локальный OBS-оверлей (и в tuna) и принимает команды play/pause/next/prev/search из панели OBS.
// @match        https://vk.ru/*
// @match        https://vk.com/*
// @run-at       document-start
// @noframes
// @sandbox      JavaScript
// @inject-into  page
// @grant        GM_xmlhttpRequest
// @grant        unsafeWindow
// @connect      127.0.0.1
// @connect      localhost
// ==/UserScript==

(function () {
  'use strict';

  // ---------------- Настройки ----------------
  const RELAY = 'http://127.0.0.1:8765';   // локальный сервер из start.bat
  const SEND_TO_RELAY = true;              // оверлей + панель управления
  const SEND_TO_TUNA = true;               // дублировать трек в tuna (источник "Web/Browser")
  const TUNA = 'http://127.0.0.1:1608/';   // порт веб-сервера tuna (по умолчанию 1608)
  // -------------------------------------------

  const W = (typeof unsafeWindow !== 'undefined' && unsafeWindow) ? unsafeWindow : window;
  const log = (...a) => console.debug('[vk-obs]', ...a);

  // ---- Перехват плеера VK (работает, когда скрипт исполняется в контексте страницы) ----
  const handlers = {};      // обработчики mediaSession, которые ставит сам VK
  let media = null;         // <audio>, которым играет VK
  try {
    const MSP = W.MediaSession && W.MediaSession.prototype;
    if (MSP && MSP.setActionHandler) {
      const orig = MSP.setActionHandler;
      MSP.setActionHandler = function (action, fn) {
        handlers[action] = fn;
        return orig.call(this, action, fn);
      };
    }
  } catch (e) { log('mediaSession hook failed', e); }
  try {
    const HP = W.HTMLMediaElement.prototype;
    const origPlay = HP.play;
    HP.play = function () {
      if (this && this.tagName === 'AUDIO') media = this;
      return origPlay.apply(this, arguments);
    };
  } catch (e) { log('audio hook failed', e); }

  // ---- HTTP ----
  function req(method, url, body) {
    const data = body === undefined ? undefined : JSON.stringify(body);
    if (typeof GM_xmlhttpRequest === 'function') {
      return new Promise((resolve, reject) => {
        GM_xmlhttpRequest({
          method, url, data, timeout: 3000,
          headers: data ? { 'Content-Type': 'application/json' } : {},
          onload: (r) => resolve(r.responseText),
          onerror: reject, ontimeout: reject,
        });
      });
    }
    return fetch(url, { method, body: data, headers: data ? { 'Content-Type': 'application/json' } : {} })
      .then((r) => r.text());
  }

  // ---- Чтение текущего трека ----
  const nav = W.navigator || navigator;
  function getAP() {
    try { return typeof W.getAudioPlayer === 'function' ? W.getAudioPlayer() : (W.ap || null); } catch (e) { return null; }
  }
  function decode(s) {
    if (!s) return '';
    const t = document.createElement('textarea');
    t.innerHTML = String(s);
    return t.value;
  }
  function pickArtwork(list) {
    if (!list || !list.length) return '';
    let best = list[list.length - 1], bestSize = 0;
    for (const a of list) {
      const s = parseInt(String(a.sizes || '').split('x')[0], 10) || 0;
      if (s > bestSize) { bestSize = s; best = a; }
    }
    return (best && best.src) || '';
  }
  function getMedia() {
    if (media) return media;
    return document.querySelector('audio');
  }
  function readState() {
    const ms = nav.mediaSession;
    const md = ms && ms.metadata;
    let title = '', artist = '', album = '', cover = '';
    if (md && md.title) {
      title = md.title; artist = md.artist || ''; album = md.album || ''; cover = pickArtwork(md.artwork);
    } else {
      // запасной вариант для старого плеера vk.com
      const ap = getAP();
      const a = ap && typeof ap.getCurrentAudio === 'function' ? ap.getCurrentAudio() : null;
      if (Array.isArray(a)) {
        title = decode(a[3]); artist = decode(a[4]);
        cover = String(a[14] || '').split(',').pop() || '';
      }
    }
    const m = getMedia();
    let status = 'unknown';
    if (m) status = m.paused ? 'paused' : 'playing';
    else if (ms && ms.playbackState && ms.playbackState !== 'none') status = ms.playbackState;
    const position = m && isFinite(m.currentTime) ? m.currentTime : 0;
    const duration = m && isFinite(m.duration) ? m.duration : 0;
    return { title, artist, album, cover, status, position, duration };
  }

  // ---- Команды из панели OBS ----
  function callHandler(name) {
    const h = handlers[name];
    if (typeof h !== 'function') return false;
    try { h({ action: name }); return true; } catch (e) { log('handler error', name, e); return false; }
  }
  function clickFirst(selectors) {
    for (const s of selectors) {
      const el = document.querySelector(s);
      if (el) { el.click(); return true; }
    }
    return false;
  }
  const commands = {
    play() {
      if (callHandler('play')) return;
      const m = getMedia(); if (m) { m.play(); return; }
      const ap = getAP(); if (ap && ap.play) ap.play();
    },
    pause() {
      if (callHandler('pause')) return;
      const m = getMedia(); if (m) { m.pause(); return; }
      const ap = getAP(); if (ap && ap.pause) ap.pause();
    },
    toggle() {
      if (readState().status === 'playing') commands.pause(); else commands.play();
    },
    next() {
      if (callHandler('nexttrack')) return;
      const ap = getAP(); if (ap && ap.playNext) { ap.playNext(); return; }
      clickFirst(['[aria-label*="Следующ"]', '[aria-label*="Next"]', '.audio_page_player_next', '.top_audio_player_next']);
    },
    prev() {
      if (callHandler('previoustrack')) return;
      const ap = getAP(); if (ap && ap.playPrev) { ap.playPrev(); return; }
      clickFirst(['[aria-label*="Предыдущ"]', '[aria-label*="Previous"]', '.audio_page_player_prev', '.top_audio_player_prev']);
    },
    search(query) {
      if (!query) return;
      try { sessionStorage.setItem('vkobs_autoplay', String(Date.now())); } catch (e) {}
      location.href = location.origin + '/audio?q=' + encodeURIComponent(query) + '&section=search';
    },
  };

  // после поиска — запустить первый найденный трек
  function autoplayAfterSearch() {
    let t = 0;
    try { t = +sessionStorage.getItem('vkobs_autoplay') || 0; } catch (e) {}
    if (!t || Date.now() - t > 60000) return;
    let tries = 0;
    const iv = setInterval(() => {
      tries++;
      const ok = clickFirst([
        '.audio_row .audio_row__play_btn',
        '.audio_row .audio_row__cover',
        '.audio_row',
        '[data-testid*="audio_row"]',
        '[data-testid*="track"] button',
        '[class*="AudioRow"]',
      ]);
      if (ok || tries > 40) {
        clearInterval(iv);
        try { sessionStorage.removeItem('vkobs_autoplay'); } catch (e) {}
        log(ok ? 'autoplay: clicked first result' : 'autoplay: track row not found');
      }
    }, 500);
  }

  // ---- Циклы отправки и опроса ----
  let lastKey = '', lastSent = 0;
  function pushState() {
    const s = readState();
    if (!s.title) return false;           // в этой вкладке ничего не играет
    const key = [s.title, s.artist, s.cover, s.status].join('|');
    const now = Date.now();
    if (key !== lastKey || (s.status === 'playing' && now - lastSent >= 1000)) {
      lastKey = key; lastSent = now;
      if (SEND_TO_RELAY) req('POST', RELAY + '/api/state', s).catch(() => {});
      if (SEND_TO_TUNA) {
        req('POST', TUNA, {
          data: {
            title: s.title,
            artists: s.artist ? [s.artist] : [],
            album: s.album,
            cover: s.cover,
            status: s.status,
            progress: Math.round(s.position * 1000),
            duration: Math.round(s.duration * 1000),
          },
          hostname: location.hostname,
          date: now,
        }).catch(() => {});
      }
    }
    return true;
  }

  async function pollCommands() {
    try {
      if (SEND_TO_RELAY && readState().title) {
        const txt = await req('GET', RELAY + '/api/cmd');
        const list = (JSON.parse(txt || '{}').commands) || [];
        for (const c of list) {
          const fn = commands[c && c.action];
          if (fn) { log('command', c); fn(c.query); }
        }
      }
    } catch (e) { /* сервер не запущен — тихо ждём */ }
    setTimeout(pollCommands, 700);
  }

  function start() {
    autoplayAfterSearch();
    setInterval(pushState, 1000);
    pollCommands();
    log('started');
  }
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', start);
  else start();
})();

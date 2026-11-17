// ==UserScript==
// @name         VK Музыка → OBS (now playing)
// @namespace    vk-obs-music
// @version      0.2.1
// @description  Отправляет текущий трек (VK Музыка, Яндекс Музыка, Spotify) в плагин OBS и принимает команды play/pause/next/prev/search из панели OBS.
// @match        https://vk.ru/*
// @match        https://vk.com/*
// @match        https://music.yandex.ru/*
// @match        https://music.yandex.com/*
// @match        https://music.yandex.by/*
// @match        https://music.yandex.kz/*
// @match        https://open.spotify.com/*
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
  const RELAY = 'http://127.0.0.1:8765';   // плагин OBS (или start.bat)
  const SEND_TO_RELAY = true;              // оверлей + панель управления
  const SEND_TO_TUNA = true;               // дублировать трек в tuna (источник "Веб-браузер")
  const TUNA = 'http://127.0.0.1:1608/';   // порт веб-сервера tuna (по умолчанию 1608)
  // -------------------------------------------

  // ---- Что умеет каждый сервис ----
  // Трек и кнопки везде берутся одинаково (Media Session API, см. ниже).
  // Здесь только то, что у сервисов отличается: адрес поиска и запасные
  // селекторы кнопок на случай, если сайт не зарегистрировал медиа-обработчики.
  const SERVICES = [
    {
      id: 'vk', name: 'VK Музыка',
      host: /(^|\.)vk\.(ru|com)$/,
      mediaTags: ['AUDIO'],
      searchUrl: (q) => location.origin + '/audio?q=' + encodeURIComponent(q) + '&section=search',
      firstResult: ['.audio_row .audio_row__play_btn', '.audio_row .audio_row__cover', '.audio_row',
        '[data-testid*="audio_row"]', '[data-testid*="track"] button', '[class*="AudioRow"]'],
      next: ['[aria-label*="Следующ"]', '[aria-label*="Next"]', '.audio_page_player_next', '.top_audio_player_next'],
      prev: ['[aria-label*="Предыдущ"]', '[aria-label*="Previous"]', '.audio_page_player_prev', '.top_audio_player_prev'],
      toggle: [],
    },
    {
      id: 'yandex', name: 'Яндекс Музыка',
      host: /^music\.yandex\./,
      mediaTags: ['AUDIO'],
      searchUrl: (q) => location.origin + '/search?text=' + encodeURIComponent(q),
      firstResult: ['[data-test-id="TRACK"] button[aria-label*="Воспроизв"]', '[data-test-id="TRACK"]',
        '.d-track .button-play', '.d-track', '[class*="Track_root"] button'],
      next: ['[data-test-id="NEXT_TRACK_BUTTON"]', '[aria-label*="Следующ"]', '.player-controls__btn_next'],
      prev: ['[data-test-id="PREVIOUS_TRACK_BUTTON"]', '[aria-label*="Предыдущ"]', '.player-controls__btn_prev'],
      toggle: ['[data-test-id="PAUSE_BUTTON"]', '[data-test-id="PLAY_BUTTON"]', '.player-controls__btn_play'],
    },
    {
      id: 'spotify', name: 'Spotify',
      host: /^open\.spotify\.com$/,
      mediaTags: ['AUDIO', 'VIDEO'],   // веб-плеер Spotify играет через скрытый <video>
      searchUrl: (q) => location.origin + '/search/' + encodeURIComponent(q),
      // Только внутри основной области страницы: в боковой панели «Моя медиатека»
      // тоже есть кнопки play (data-testid="play-button"), и клик по ним включал плейлист.
      resultScope: ['main', '[data-testid="main-view-container"]', '.main-view-container'],
      firstResult: ['[data-testid="top-result-card"] [data-testid="play-button"]',
        '[data-testid="top-result-card"] button[aria-label]',
        '[data-testid="tracklist-row"] button[aria-label^="Play"]',
        '[data-testid="tracklist-row"] button[aria-label^="Воспроизвести"]'],
      next: ['[data-testid="control-button-skip-forward"]'],
      prev: ['[data-testid="control-button-skip-back"]'],
      toggle: ['[data-testid="control-button-playpause"]'],
    },
  ];
  const SERVICE = SERVICES.find((s) => s.host.test(location.hostname));
  if (!SERVICE) return;

  const W = (typeof unsafeWindow !== 'undefined' && unsafeWindow) ? unsafeWindow : window;
  const log = (...a) => console.debug('[obs-music]', ...a);

  // Id вкладки: переживает переход на страницу поиска в той же вкладке.
  let TAB_ID = '';
  try { TAB_ID = sessionStorage.getItem('obsmusic_tab') || ''; } catch (e) {}
  if (!TAB_ID) {
    TAB_ID = SERVICE.id + '-' + Math.random().toString(36).slice(2, 10);
    try { sessionStorage.setItem('obsmusic_tab', TAB_ID); } catch (e) {}
  }

  // ---- Перехват плеера (скрипт стартует до кода сайта и исполняется в контексте страницы) ----
  const handlers = {};      // обработчики медиаклавиш, которые ставит сам сайт
  let media = null;         // <audio>/<video>, которым играет сайт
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
      if (this && SERVICE.mediaTags.includes(this.tagName)) media = this;
      return origPlay.apply(this, arguments);
    };
  } catch (e) { log('media hook failed', e); }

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
  function getAP() {   // старый плеер vk.com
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
    for (const tag of SERVICE.mediaTags) {
      const el = document.querySelector(tag.toLowerCase());
      if (el) return el;
    }
    return null;
  }
  function readState() {
    const ms = nav.mediaSession;
    const md = ms && ms.metadata;
    let title = '', artist = '', album = '', cover = '';
    if (md && md.title) {
      title = md.title; artist = md.artist || ''; album = md.album || ''; cover = pickArtwork(md.artwork);
    } else if (SERVICE.id === 'vk') {
      const ap = getAP();
      const a = ap && typeof ap.getCurrentAudio === 'function' ? ap.getCurrentAudio() : null;
      if (Array.isArray(a)) {
        title = decode(a[3]); artist = decode(a[4]);
        cover = String(a[14] || '').split(',').pop() || '';
      }
    }
    const m = getMedia();
    let status = 'unknown';
    if (ms && (ms.playbackState === 'playing' || ms.playbackState === 'paused')) status = ms.playbackState;
    if (m && (status === 'unknown' || SERVICE.id !== 'spotify')) status = m.paused ? 'paused' : 'playing';
    const position = m && isFinite(m.currentTime) ? m.currentTime : 0;
    const duration = m && isFinite(m.duration) ? m.duration : 0;
    return {
      title, artist, album, cover, status, position, duration,
      service: SERVICE.id, serviceName: SERVICE.name, tabId: TAB_ID,
    };
  }

  // ---- Команды из панели OBS ----
  function callHandler(name) {
    const h = handlers[name];
    if (typeof h !== 'function') return false;
    try { h({ action: name }); return true; } catch (e) { log('handler error', name, e); return false; }
  }
  function clickFirst(selectors, scopes) {
    const roots = scopes && scopes.length
      ? scopes.map((s) => document.querySelector(s)).filter(Boolean)
      : [document];
    for (const s of selectors) {
      for (const root of roots) {
        const el = root.querySelector(s);
        if (el) { el.click(); return true; }
      }
    }
    return false;
  }
  const commands = {
    play() {
      if (callHandler('play')) return;
      const m = getMedia(); if (m) { m.play(); return; }
      if (clickFirst(SERVICE.toggle)) return;
      const ap = getAP(); if (ap && ap.play) ap.play();
    },
    pause() {
      if (callHandler('pause')) return;
      const m = getMedia(); if (m) { m.pause(); return; }
      if (clickFirst(SERVICE.toggle)) return;
      const ap = getAP(); if (ap && ap.pause) ap.pause();
    },
    toggle() {
      if (readState().status === 'playing') commands.pause(); else commands.play();
    },
    next() {
      if (callHandler('nexttrack')) return;
      if (clickFirst(SERVICE.next)) return;
      const ap = getAP(); if (ap && ap.playNext) ap.playNext();
    },
    prev() {
      if (callHandler('previoustrack')) return;
      if (clickFirst(SERVICE.prev)) return;
      const ap = getAP(); if (ap && ap.playPrev) ap.playPrev();
    },
    search(query) {
      if (!query) return;
      try { sessionStorage.setItem('obsmusic_autoplay', String(Date.now())); } catch (e) {}
      location.href = SERVICE.searchUrl(query);
    },
  };

  // после поиска — запустить первый найденный трек
  function autoplayAfterSearch() {
    let t = 0;
    try { t = +sessionStorage.getItem('obsmusic_autoplay') || 0; } catch (e) {}
    if (!t || Date.now() - t > 60000) return;
    let tries = 0;
    const iv = setInterval(() => {
      tries++;
      const ok = clickFirst(SERVICE.firstResult, SERVICE.resultScope);
      if (ok || tries > 40) {
        clearInterval(iv);
        try { sessionStorage.removeItem('obsmusic_autoplay'); } catch (e) {}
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
        // плагин отдаёт команды только той вкладке, которая последней прислала трек
        const txt = await req('GET', RELAY + '/api/cmd?tab=' + encodeURIComponent(TAB_ID));
        const list = (JSON.parse(txt || '{}').commands) || [];
        for (const c of list) {
          const fn = commands[c && c.action];
          if (fn) { log('command', c); fn(c.query); }
        }
      }
    } catch (e) { /* OBS не запущен — тихо ждём */ }
    setTimeout(pollCommands, 700);
  }

  function start() {
    autoplayAfterSearch();
    setInterval(pushState, 1000);
    pollCommands();
    log('started on', SERVICE.name, TAB_ID);
  }
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', start);
  else start();
})();

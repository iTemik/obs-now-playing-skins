# Pre-release review plan

Plan for a full review of the plugin before the first public release. Written for version 0.28.x
(2026-11-24). Tick the boxes as you go; write findings in a new `docs/REVIEW-<date>.md` or as issues.

Priorities: **P0** must be done before publishing (security, crashes in OBS, licensing, release
pipeline). **P1** should be done (correctness, robustness, docs users read). **P2** nice to have
(style, simplifications, polish).

Size of the code under review (without vendored `deps/` and the obs-plugintemplate CMake/CI
scripts): about 2.0k lines of C/C++ in `src/`, 0.8k lines of HTML/CSS/JS in `data/web/`,
about 1.5k lines of tests.

## Suggested order

1. Release blockers outside the code: CI/release pipeline (section 7) and licensing (section 8).
   They are cheap and decide whether a release can be trusted at all.
2. Security of the local server and overlay (sections 1 and 3).
3. Native code that runs inside OBS: lifetime, threads, error handling (section 2).
4. Overlay behavior and skins (sections 3 and 4).
5. Tests (section 6), packaging (section 7), docs (section 9).
6. Manual test pass in real OBS on Windows (section 10).

## 1. Local HTTP server and network exposure (P0)

Files: `src/core/http-server.{hpp,cpp}`, `src/server.cpp`, `src/core/json.cpp`, `deps/httplib/`.
Rules the code must keep: SECURITY.md (threat table), CONTRIBUTING.md.

- [ ] Binds only to `127.0.0.1`, never `0.0.0.0` / `::`; exclusive bind on Windows (`SO_EXCLUSIVEADDRUSE`), no `SO_REUSEADDR`.
- [ ] `Host` check (DNS rebinding): only `127.0.0.1:8765` and `localhost:8765`, otherwise 421. Check case, trailing dot, missing port, IPv6 literal.
- [ ] Cross-site checks: foreign `Origin` → 403, `Sec-Fetch-Site: cross-site|same-site` → 403; no CORS headers anywhere, including error responses and `/api/audio` (SSE).
- [ ] Only GET/HEAD; every other method 405 on every path (including unknown paths).
- [ ] Every route: `/overlay`, `/api/state`, `/api/audio`, `/cover`, `/background`. Each id parameter is parsed strictly (numeric, bounded); unknown id → 404, no information leak.
- [ ] `/cover` and `/background`: type sniffed from the bytes (PNG/JPEG/GIF/WebP/BMP), size limits, `nosniff`, `CSP: default-src 'none'; sandbox`, `Cross-Origin-Resource-Policy: same-origin`.
- [ ] `/overlay` CSP: `connect-src 'self'`, `img-src 'self' data:`, `frame-ancestors 'none'`. `'unsafe-inline'` is needed for the inline script and style: confirm there is still no injection path (see 3).
- [ ] `/api/audio` SSE: connection limit, what happens with many open connections or a client that never reads (memory, thread count), stream stops when the source is removed.
- [ ] Timeouts (5 s), body limit (1 KB), bounded players / command queue / cover storage. Try a slowloris-style client and a flood of requests: OBS must stay responsive.
- [ ] JSON writer: escaping of `<`, `>`, `&`, U+2028/9, control chars, invalid UTF-8 → U+FFFD; numbers (NaN/Inf never emitted).
- [ ] Port 8765 already taken: clear log message, no crash, no retry loop burning CPU.
- [ ] cpp-httplib: version in `deps/httplib/README.md` is current, no open CVEs for it, `SHA256SUMS` matches the file.

## 2. Native plugin code inside OBS (P0/P1)

Files: `src/plugin-main.cpp`, `src/overlay-source.cpp`, `src/dock.cpp`, `src/smtc.cpp`,
`src/settings.cpp`, `src/tint-icons.cpp`, `src/core/state.{hpp,cpp}`, `src/core/audio-viz.{hpp,cpp}`.

Lifetime and threads (P0: a crash here kills the stream):
- [ ] `obs_module_load` / `obs_module_unload`: everything started is stopped in reverse order (SMTC worker thread, HTTP server thread, dock, Qt event filter). Unload while music plays and while an SSE client is connected.
- [ ] `smtc.cpp` worker: `std::thread` is always joined; WinRT apartment init/uninit on the same thread; every WinRT call inside `try/catch` (no exception may escape into OBS); reconnect after `SessionManager` failure (Explorer restart) without a busy loop.
- [ ] Audio capture callback (`obs_source_add_audio_capture_callback` in `overlay-source.cpp`): removed before the context is freed; no allocation or lock contention on the audio thread that could cause audio glitches; source rename/removal of the captured audio source; Desktop Audio fallback.
- [ ] `State` and `AudioRegistry`: every shared field guarded by the mutex; no lock held while calling OBS or Qt; no lock-order inversion between the HTTP thread, SMTC thread, audio thread and UI thread.
- [ ] Source destroy while the HTTP server is serving its background image or audio stream (use-after-free).
- [ ] Dock (Qt): UI updated only on the Qt main thread; timers stopped on destroy; works when the dock is closed/reopened and with several scene collections.
- [ ] `tint-icons.cpp` qApp event filter: cannot affect other OBS combo boxes; removed on unload.

Correctness (P1):
- [ ] Player selection: "Auto" (playing beats paused, newest started wins), pinned player, hidden players; commands go only to the selected player; commands expire after 3 s.
- [ ] Monotonic clock for positions; position/duration when the player reports none.
- [ ] Source properties: every property has a default; changing shape/skin resizes the browser source once (`last_shape`, `last_minimal`) and never overrides a size the user set by hand.
- [ ] Own skins folder: name validation (`is_valid_skin_name`), size ≤ 256 KB, NUL bytes, non-UTF-8 names, file disappears between scan and read.
- [ ] Background image file: read only the chosen file, ≤ 10 MB, image type check, file removed or locked.
- [ ] `settings.json` in plugin_config: corrupt or partial file, write failure, concurrent OBS instances.
- [ ] Localization: every `obs_module_text` key exists in `en-US.ini` and `ru-RU.ini`.

Code quality (P2):
- [ ] Dead code and unused includes; long functions in `overlay-source.cpp` (739 lines) worth splitting.
- [ ] `clang-format` passes (`build-aux/run-clang-format`), `gersemi` for CMake.
- [ ] Compiler warnings at `/W4` (MSVC) and `-Wall -Wextra` (GCC/Clang) are clean.

## 3. Overlay page (P0/P1)

Files: `data/web/` (overlay.html markup, overlay.css, overlay.js, viz.js) and the built-in skins `data/skins/<id>/` (CSS + inline
SVG), put together by `compose_overlay()`; tests in `tests/web/overlay.test.mjs` and `tests/test_skins.cpp`.

Security (P0):
- [ ] Track text (title, artist, album, service) is written only with `textContent`; no `innerHTML`, `insertAdjacentHTML`, `document.write`, `eval`, `new Function`, `setTimeout(string)`.
- [ ] Every URL parameter is validated: colors exactly 6 hex digits, numbers clamped, enums checked against lists (`skin`, `shape`, `tint`, `viz`, `bgfit`, `lang`); unknown values fall back to defaults.
- [ ] Data only from same-origin `/api/state` and `/api/audio`; covers only from `/cover?…`, backgrounds only from `/background?id=…`; old `?relay=` / `?tuna=` are ignored (test exists).
- [ ] Server responses are type-checked before use (a hostile or broken response cannot throw and stop updates).

Robustness and performance (P1):
- [ ] Reconnect logic for `/api/state` polling and the SSE stream (OBS restart, server down, sleep/resume); no growing timers or listeners.
- [ ] Canvas visualizer: frame rate, CPU/GPU cost at 3× render scale, behavior when no audio arrives, when the tab is hidden.
- [ ] Marquee (long titles), `hideOnPause`, `progress`, `align=right`, `demo=1`, `lang=ru`.
- [ ] Memory over a long session (hours of track changes and covers): no leaked object URLs or images.

## 4. Themes, shapes, palette, visualizer, own skins (P1/P2)

- [ ] Every skin × detail (`+`) × shape combination renders without overflow or clipped text: classic, minimal, Vikings, forest, elven, glass, corporate, police, retrowave × rect/square/circle.
- [ ] Every tint on classic and minimal; light tints (light yellow, mint, silver) have dark text with enough contrast; `kTintColors` / `kTintBases` / `kTintMix` in `overlay-url.hpp` match `overlay.html` (page test).
- [ ] Every visualizer style (bars, mirror, led, line, fire) in every shape; circle ring/ray geometry.
- [ ] Opacity, own colors, background image layouts (cover/contain/fill/tile, focus, zoom).
- [ ] Animations: no fading/blinking loops (project rule), no layout shift.
- [ ] `docs/SKINS.md`, `data/skins/_template.css` and the built-in `skin.css` files agree with the selectors the page really has; a user skin cannot load remote content (CSP).
- [ ] Russian and English texts on the card; very long and non-Latin titles (Cyrillic, CJK, emoji, RTL).

## 5. Audio analysis (P1)

Files: `src/core/audio-viz.{hpp,cpp}`, `tests/test_audio_viz.cpp`.

- [ ] FFT window, band mapping (64 bands), smoothing; silence gives zeros, clipping does not overflow.
- [ ] Sample rate and channel count changes; mono sources; very high sample rates.
- [ ] What is sent to the overlay matches SECURITY.md (64 bands ~50 times/s; waveform only where documented, not a recording).
- [ ] No allocation on the audio thread in the hot path (perf test).

## 6. Tests (P1)

Files: `tests/` (C++ unit tests, alloc-count leak check, perf), `tests/web/overlay.test.mjs`.

- [ ] Run everything: `cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests`, and `node --test tests/web/overlay.test.mjs`.
- [ ] Coverage gaps: list functions in `src/core/` without a test; the OBS/Qt/WinRT layer (`src/*.cpp`) has no automated tests, so section 10 covers it by hand.
- [ ] HTTP server tests cover every rejection (421/403/405/404) for every route, including `/api/audio` and `/background`.
- [ ] Perf tests are stable (not flaky on slow CI machines).
- [ ] CI runs tests with ASan/UBSan on Linux and MSVC on Windows (see 7: the tests job is not in `.github` yet).

## 7. Build, CI and release pipeline (P0)

Files: `CMakeLists.txt`, `CMakePresets.json`, `buildspec.json`, `cmake/`, `packaging/`, `.github/`,
`_github-update/github/` (git-ignored).

- [x] **Apply `_github-update/github/` to `.github/`** (by hand): tests job in push/PR workflows, `SHA256SUMS.txt` and build provenance attestation on tags, CodeQL, OpenSSF Scorecard, dependabot, CODEOWNERS, issue and PR templates. README.md, SECURITY.md, CONTRIBUTING.md and docs/MAINTAINING.md already describe these as present.
- [x] macOS build removed in 0.33.0 (never tested; the plugin only works on Windows, SMTC).
- [x] Decide on the Ubuntu build (decided 2026-11-24: keep it, for compiling and the tests): the plugin shows nothing on Linux (no MPRIS yet). Either drop its job, `cmake/linux` and `.github/scripts/*-ubuntu`, or keep it only for compiling and the tests and do not publish its package.
- [ ] Pin third-party actions by commit SHA (docs/MAINTAINING.md); least-privilege `permissions:` per job; no secrets in PR jobs.
- [ ] `buildspec.json`: OBS/obs-deps/Qt versions and SHA-256 hashes; `name`, `displayName`, `version`, `author`, `website` are final (repository URL `iTemik/obs-now-playing-skins`).
- [ ] Packages: both zips (OBS 33+ layout and legacy layout) contain the DLL, `data/`, both INSTALL guides, `LICENSE`, `THIRD-PARTY-NOTICES.md`; no PDB/debug files unless intended; no build paths leaked into the DLL.
- [ ] Clean install and uninstall following `packaging/INSTALL.en.txt` on OBS 30–32 and 33+; portable OBS.
- [ ] Windows version resource (`cmake/windows/resources/resource.rc.in`): product name, version, copyright.
- [ ] Optional: Authenticode signing (SmartScreen warnings otherwise).

## 8. Licensing and third parties (P0)

- [ ] `LICENSE` is GPL-2.0 text; every source file has `SPDX-License-Identifier: GPL-2.0-or-later` (run `git grep -L SPDX -- src tests data`).
- [ ] `THIRD-PARTY-NOTICES.md` lists cpp-httplib (MIT), obs-plugintemplate, OBS/Qt (linked, not shipped), and nothing else is vendored or embedded (fonts, images, SVG art all drawn in code).
- [ ] Trademark disclaimer (VK, Yandex Music, Spotify, YouTube, OBS) in README and notices; no logos of those services in the overlay.
- [ ] No secrets, personal paths or emails in the git history (`git log -p | grep -iE 'password|token|C:\\Users'`).

## 9. Documentation (P1)

- [ ] README.md / README.ru.md: features match the code (see docs/FEATURES.md), screenshots or GIFs of the themes, install table, links valid.
- [ ] packaging/INSTALL.en.txt and INSTALL.ru.txt match each other and the real package layout.
- [ ] SECURITY.md: route list includes `/background`; release verification section is true once 7 is done.
- [ ] CONTRIBUTING.md, docs/MAINTAINING.md, docs/SKINS.md current.
- [ ] CHANGELOG.md: readable for users (the first public release may need a summary entry instead of 0.1–0.28 internals).
- [ ] Russian copies are UTF-8 with BOM and CRLF (CLAUDE.md rule).

## 10. Manual test pass in OBS on Windows (P0)

- [ ] OBS 30.x (legacy zip) and 33+/latest (new zip); fresh profile and existing profile.
- [ ] Players: Chrome, Edge, Firefox (VK Music, Yandex Music, Spotify Web, YouTube), Spotify app, Yandex Music app; two players at once; player closed while selected; Explorer restart.
- [ ] Dock: Auto / pinned / hidden, ⏮ ⏯ ⏭, Russian and English OBS UI.
- [ ] Source: every theme/shape/tint/visualizer; background image; own skin folder (open, rescan); several sources in one scene with different settings; source duplicated, renamed, deleted.
- [ ] Visualizer with Desktop Audio muted, with Application Audio Capture, with no audio device.
- [ ] Long stream: 3+ hours with music, OBS CPU and memory stay flat; OBS exit is clean (no hang, no crash report).
- [ ] Security spot checks from a normal browser: `fetch('http://127.0.0.1:8765/api/state')` from any website fails; access from another PC on the LAN fails.

## Tools that help

- Claude Code `/security-review`: sections 1 and 3.
- Claude Code `/code-review` (high or xhigh effort) on `src/` and `data/web/`: sections 2–5.
- Claude Code `/simplify`: P2 items in section 2.
- An Explore subagent for sweeps (SPDX headers, locale keys, `innerHTML`, stale doc claims).
- Parallel review threads per area (server + overlay security; native/threads; CI and packaging; docs).

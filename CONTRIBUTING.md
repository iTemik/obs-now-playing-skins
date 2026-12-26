# Contributing

Thanks for helping! This plugin runs inside OBS on streamers' PCs while they are live, so
stability and safety come first. The rules below keep it that way.

## Before you start

- **Bugs and features:** open an issue first for anything bigger than a small fix, so we can agree
  on the approach before you spend time on it.
- **Security problems:** never in a public issue or pull request; see [SECURITY.md](SECURITY.md).
- Code, comments, docs and commit messages are in English. Only the README and the install guides
  also have Russian versions (`README.ru.md`, `packaging/INSTALL.ru.txt`): when you change one, update
  the other (or ask for help with the translation in the pull request). UI texts live in
  `data/locale/en-US.ini` and `ru-RU.ini`; overlay card texts in the `TEXT` table of `data/web/overlay.js`.

## Project layout

| Path | What |
| --- | --- |
| `src/core/` | OBS-independent logic: player state, JSON, HTTP server, audio analysis for the visualizer, helpers. **Unit tested.** |
| `src/*.cpp` | Glue to OBS (source, dock, settings), Qt, and Windows media sessions (`smtc.cpp`). |
| `data/web/` | The overlay page viewers see: `overlay.html` (markup), `overlay.css`, `overlay.js` (the card), `contrast.js` (keeps the text readable) and `viz.js` (the visualizer), joined into one page by the plugin. **Tested with Node.** |
| `data/skins/<id>/` | Built-in skins, one folder each (skin.css with a header, art.html): a new folder is a new skin. See docs/SKINS.md. |
| `tests/` | Tests: part of the plugin project (`ENABLE_TESTS`, on by default), also builds standalone without OBS/Qt. |
| `deps/httplib/` | Vendored cpp-httplib, pinned by hash (see its README). |

Put new logic in `src/core/` whenever it does not need libobs, Qt or WinRT, and test it there.

## Build and test

The plugin presets build the tests too, so VS Code (CMake Tools) and Visual Studio list them; run
them with `ctest --preset windows-x64` (or `ubuntu-x86_64`). `-DENABLE_TESTS=OFF` leaves
them out. Standalone, the tests need only CMake ≥ 3.16, a C++17 compiler and (optionally) Node.js ≥ 20:

```
cmake -S tests -B build-tests
cmake --build build-tests --config Release
ctest --test-dir build-tests -C Release --output-on-failure
```

- **Leaks:** every test counts heap blocks (`tests/alloc-count.cpp` replaces `operator new`/`delete`
  in the test programs) and fails if it leaves any behind, on every compiler.
- **Speed and memory:** `tests/test_perf.cpp` times the hot paths (audio push and analysis, state
  JSON, a request to the server) against budgets about 10x above normal (20x more in Debug and
  sanitizer builds) and checks that long runs keep memory flat. Add a case when you add a path that
  runs per audio block, per frame or per request.

On Linux add `-DNOWPLAYING_SANITIZE=ON` to the first command to run with AddressSanitizer and
UndefinedBehaviorSanitizer (CI does this). The overlay tests alone: `node --test tests/web/overlay.test.mjs`.

The plugin itself (Windows, Visual Studio 2022 + CMake): see "Build" in [README.md](README.md). The
package build makes two archives in `release/`: the `-legacy` one is made by CPack from the install
rules, the other by `packaging/make-packages.cmake` from the same files. In VS Code (CMake Tools) pick
the build preset "Windows x64: package".

That script also builds the installer (`packaging/installer.iss`) if
[Inno Setup 6](https://jrsoftware.org/isinfo.php) is installed. CMake does not download it; install it once:

```
winget install JRSoftware.InnoSetup
```

Without it the build still works and makes only the archives. CI always builds the installer, and installs,
updates and removes the plugin with it (`.github/scripts/Test-Installer.ps1`).

To install straight into OBS in the old layout (OBS closed, admin console):

```
cmake --install build_x64 --config RelWithDebInfo --prefix "C:/Program Files/obs-studio"
```

On Ubuntu: `sudo apt install libobs-dev qt6-base-dev cmake ninja-build`, then
`cmake -S . -B build && cmake --build build`.

CI (GitHub Actions, based on [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate))
builds for Windows and Ubuntu, runs the tests and the format check and CodeQL on every pull request
and push to `main`. The Ubuntu build only checks that the code compiles; packages are made for Windows.
The Release workflow makes a draft release with `SHA256SUMS.txt` and a provenance attestation. The HTTP
server is [cpp-httplib](https://github.com/yhirose/cpp-httplib) (MIT), vendored in `deps/httplib`
(version and SHA-256 in its README).

## Pull request rules

1. **One topic per pull request.** Keep it small; no drive-by reformatting. The description follows the
   template: what was before, what is after, then only the sections that apply.
2. **Tests and docs:** new logic comes with tests; a bug fix comes with a test that fails without it. A new
   feature gets a short description in [docs/FEATURES.md](docs/FEATURES.md) (skins: [docs/SKINS.md](docs/SKINS.md)).
3. **CI must be green:** formatting (clang-format 19, gersemi), tests (Linux with sanitizers and
   Windows MSVC), plugin builds, CodeQL.
4. **Version and changelog:** leave the version alone, it goes up by itself after the merge. If users will
   see the change, add a line under "Unreleased" in `CHANGELOG.md`. Details: [below](#version-and-changelog).
5. **Commits:** clear messages in English, signed off (`git commit -s`, the
   [DCO](https://developercertificate.org/)): you confirm you have the right to contribute the code
   under the project license (GPL-2.0-or-later).
6. **Review:** every pull request needs an approving review from a code owner. Changes to
   `src/core/`, `data/web/`, `.github/`, `cmake/` or `deps/` get a security review.

### Version and changelog

The version is `"version"` in `buildspec.json`. CMake puts it into `PLUGIN_VERSION` (the OBS log), the DLL
properties and the archive names.

- **After every merge** GitHub Actions raises PATCH and commits it to `main`, whatever the pull request changed.
  Pull requests merged at almost the same time can share one version.
- **To force a version** (a new MINOR or MAJOR, for example), change it in your pull request:
  `node .github/scripts/version.mjs set 0.38.0`. It stays as it is after the merge. The pull request check
  shows a warning so that nobody does this by accident, and fails only if the version goes down or is not X.Y.Z.
- **Conflicts:** if nobody changes the version by hand, git takes the one from `main` and there is nothing to
  resolve. If you forced a version and `main` moved on, keep the higher of the two.
- **Changelog:** write entries under "Unreleased", without a version or a date; the Release workflow adds them.
  Leave out tests, CI, refactors, docs and other internal changes. If two pull requests conflict there, keep
  both lines.
- **Local builds:** to tell builds apart, change `"version"` in `buildspec.json`; the next build picks it up. A
  fourth number works too (`0.37.3.1`). Do not commit it.

`node .github/scripts/version.mjs check` prints what the pull request check will say.

### Changes that need extra care

Explain these in the pull request description:

- anything in the HTTP server: new routes, headers, CORS, binding address or port;
  **state-changing routes (POST etc.) are not accepted**: player control stays in the OBS dock;
- saved settings, skin header keys and CSS variables that are renamed or removed: existing sources and own
  skins depend on them;
- anything that makes the plugin connect to the network, start processes, or read files outside
  its own data and config folders;
- the overlay page: no `innerHTML`, `eval`, or loading scripts, styles or images from other hosts;
- new third-party code. Prefer none. If needed: a well-known project, permissive license compatible
  with GPL-2.0, vendored at a release tag with its hash recorded, like `deps/httplib`;
- GitHub workflows: least-privilege `permissions:`, no `pull_request_target`, no secrets in pull
  request jobs, third-party actions pinned by commit SHA.

### Local server protections

Changes to the server or the overlay must keep these:

- **Network:** binds `127.0.0.1` only, with an exclusive bind so another program cannot share the port.
- **Other websites:** no CORS headers; a foreign `Origin` or cross-site `Sec-Fetch-Site` gets 403; a `Host` other
  than `127.0.0.1:8765` or `localhost:8765` gets 421 (DNS rebinding).
- **Requests:** GET/HEAD only, 5 s timeouts, 1 KB body limit, bounded storage.
- **Track texts:** escaped in JSON, written with `textContent` only, strict Content-Security-Policy.
- **Covers and background:** image type detected from the bytes, `nosniff`, `CSP: sandbox`. The server never
  takes a file path: the background (≤ 10 MB) is served from memory under a numeric id.
- **Own skins:** only `*.css` directly in the skins folder, names validated, ≤ 256 KB. The CSP blocks external
  images, fonts and connections, so a shared skin cannot track viewers.
- **Built-in skins:** files that could end the `<style>` or bring a `<script>` are refused.
- **Audio:** `/api/audio` exists only while a source has the visualizer on, and sends spectrum bands or averaged
  waveform points, never a recording.
- **Scene:** `/api/scene` sends two gray levels of the area below one source, never pixels or a picture.

## Code style

- Names: one word per thing, see [docs/GLOSSARY.md](docs/GLOSSARY.md) (theme, skin, detailed, own skin, palette, player choice, hidden players).
- C/C++: `.clang-format` (run `build-aux/run-clang-format`, needs clang-format 19); CMake: `gersemi`.
- No exceptions escaping into OBS callbacks; WinRT calls are wrapped in `try/catch`.
- Anything shared between threads goes through `State`, which locks internally.
- Keep strings shown to users in `data/locale/*.ini` (en-US and ru-RU).

## License

By contributing you agree that your contribution is licensed under GPL-2.0-or-later, like the
rest of the project.

# Notes for Claude

- Version: do not change `"version"` in `buildspec.json`; GitHub Actions raises PATCH after the merge. Force a version (MINOR, MAJOR) only when the user asks: `node .github/scripts/version.mjs set 0.38.0`. Rules: CONTRIBUTING.md, "Version and changelog".
- CHANGELOG.md: add changes users see or have to act on under `## Unreleased`, with no version or date (the Release workflow adds them). Extend an existing line about the same thing instead of adding small ones. Leave out tests, CI, refactors, docs-only and other internal changes. Never edit the sections of released versions.
- Before opening a pull request: `node .github/scripts/version.mjs check` (what the version and changelog check will say).
- A version conflict with `main`: take the version from `main`, unless the user asked to force one; then keep the higher.
- Never push to `main`, create tags or run the Release workflow yourself unless the user asks.
- Before committing: run the tests (`cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests`;
  the plugin presets build them too: `ctest --preset <preset>`)
  and add tests for new logic in `src/core/`. Rules for the HTTP server and overlay: CONTRIBUTING.md, SECURITY.md.
- Everything is in English (code, comments, docs, CHANGELOG). Only `README.ru.md` and `packaging/INSTALL.ru.txt` are Russian copies of `README.md` and `packaging/INSTALL.en.txt` (UTF-8 BOM, CRLF): change both languages together.
- Naming: use the terms in `docs/GLOSSARY.md` (UI, docs and code alike).
- License: GPL-2.0-or-later; new source files start with `SPDX-License-Identifier: GPL-2.0-or-later` (no copyright line).

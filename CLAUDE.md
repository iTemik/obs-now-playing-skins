# Notes for Claude

- Every change: bump `"version"` in `buildspec.json` (SemVer: fix → PATCH, feature → MINOR) and update `CHANGELOG.md`.
- CHANGELOG.md lists only changes users see or have to act on, grouped into batches (the top entry covers a version range; extend it instead of adding small entries). Leave out tests, CI, refactors, docs-only and other internal changes.
- One version bump per batch of related changes, not per commit.
- Local git only, no remote, until the owner says otherwise.
- Before committing: run the tests (`cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests`;
  the plugin presets build them too: `ctest --preset <preset>`)
  and add tests for new logic in `src/core/`. Rules for the HTTP server and overlay: CONTRIBUTING.md, SECURITY.md.
- Everything is in English (code, comments, docs, CHANGELOG). Only `README.ru.md` and `packaging/INSTALL.ru.txt` are Russian copies of `README.md` and `packaging/INSTALL.en.txt` (UTF-8 BOM, CRLF): change both languages together.
- Naming: use the terms in `docs/GLOSSARY.md` (UI, docs and code alike).
- License: GPL-2.0-or-later; new source files start with `SPDX-License-Identifier: GPL-2.0-or-later` and `Copyright (C) 2026 obs-now-playing-skins contributors` (names go in AUTHORS).

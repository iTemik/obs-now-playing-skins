# Notes for Claude

- Version: do not change `"version"` in `buildspec.json`; GitHub Actions raises PATCH after the merge. Force a version (MINOR, MAJOR) only when the user asks: `node .github/scripts/version.mjs set 0.38.0`. Rules: CONTRIBUTING.md, "Version and changelog".
- CHANGELOG.md: add changes users see or have to act on under `## Unreleased`, with no version or date (the Release workflow adds them). Extend an existing line about the same thing instead of adding small ones. Leave out tests, CI, refactors, docs-only and other internal changes. Never edit the sections of released versions.
- A version conflict with `main`: take the version from `main`, unless the user asked to force one; then keep the higher.
- Never push to `main`, create tags or run the Release workflow yourself unless the user asks.
- Before committing: run the tests (`cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests`;
  the plugin presets build them too: `ctest --preset <preset>`)
  and add tests for new logic in `src/core/`. Rules for the HTTP server and overlay: CONTRIBUTING.md ("Changes that need extra care", "Local server protections").
- Everything is in English (code, comments, docs, CHANGELOG). Only `README.ru.md` and `packaging/INSTALL.ru.txt` are Russian copies of `README.md` and `packaging/INSTALL.en.txt` (UTF-8 BOM, CRLF): change both languages together.
- Naming: use the terms in `docs/GLOSSARY.md` (UI, docs and code alike).
- License: GPL-2.0-or-later; new source files start with `SPDX-License-Identifier: GPL-2.0-or-later` (no copyright line).

## PR rules

- Prefer small changes; for bigger ones, describe the plan first.
- One task = one branch = one PR.
- PR description: follow `.github/pull_request_template.md` (Before / After). Keep it short, one item per bullet, no personal names. Delete the sections that do not apply; no "no change" filler bullets.
- API: only real interface changes of the local server (fields added, removed or retyped), grouped by route and JSON path, each field explained. Changes in how a value is formatted go in Plugin.
- Saved settings and skins: list every setting key, skin header key and CSS variable that is added, renamed or removed, and what happens to existing sources and own skins. Renaming or removing one needs the owner's approval. Add only keys that current code reads.
- Overlay or skin change: add or update the tests in `tests/web/` in the same PR; ask before skipping large ones. No tests that something removed is gone.
- New feature: describe it briefly in `docs/FEATURES.md` (skins: `docs/SKINS.md`).
- Before opening the PR: the tests, the formatters on the files you changed: `build-aux/run-clang-format --check <files>`, `build-aux/run-gersemi --check <files>` (zsh; clang-format 19, gersemi 0.21), and `node .github/scripts/version.mjs check`.

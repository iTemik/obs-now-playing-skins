# Notes for Claude

- Every change: bump `"version"` in `buildspec.json` (SemVer: fix → PATCH, feature → MINOR) and add an entry to `CHANGELOG.md`.
- One version bump per batch of related changes, not per commit.
- Local git only, no remote, until the owner says otherwise.
- Before committing: run the tests (`cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests`)
  and add tests for new logic in `src/core/`. Rules for the HTTP server and overlay: CONTRIBUTING.md, SECURITY.md.

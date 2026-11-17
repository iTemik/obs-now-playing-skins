# Notes for Claude

- Every change: bump `"version"` in `buildspec.json` (SemVer: fix → PATCH, feature → MINOR) and add an entry to `CHANGELOG.md`.
- Userscript changed → also bump `@version` in `data/userscript/vk-music-obs.user.js` (Tampermonkey updates by it).
- One version bump per batch of related changes, not per commit.
- Local git only, no remote, until the owner says otherwise.

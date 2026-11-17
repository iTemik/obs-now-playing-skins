# cpp-httplib (vendored)

- Upstream: https://github.com/yhirose/cpp-httplib
- Version: 0.60.1 (`CPPHTTPLIB_VERSION` in `httplib.h`)
- License: MIT (`LICENSE`)
- Only the single header is used. No TLS (`CPPHTTPLIB_OPENSSL_SUPPORT` is not defined).

`SHA256SUMS` records the exact files. CI (`tests.yaml`) fails if they change without the sums
being updated, so a pull request cannot slip a modified copy in unnoticed.

## Updating

1. Download `httplib.h` and `LICENSE` from the upstream **release tag** (not a branch).
2. Check the upstream release notes for security fixes and breaking changes.
3. Replace the files, run `sha256sum httplib.h LICENSE > SHA256SUMS` in this folder.
4. Run the tests (`tests/`), bump the plugin version, note the update in `CHANGELOG.md`.
5. Say in the pull request which tag you took; a maintainer re-downloads it and compares the hash.

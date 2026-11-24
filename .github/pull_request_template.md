## What and why

<!-- What does this change, and which problem does it solve? Link the issue: Fixes #123 -->

## How it was tested

<!-- Commands you ran and what you checked by hand (OBS version, Windows version, player app). -->
- [ ] `ctest --test-dir build-tests` passes (see CONTRIBUTING.md)
- [ ] Tried in OBS on Windows (if the change touches the plugin, not only tests/docs)

## Checklist

- [ ] One topic per pull request; no unrelated reformatting
- [ ] New logic has tests (`tests/`), or I explained why it cannot
- [ ] `buildspec.json` version bumped and `CHANGELOG.md` updated (SemVer: fix → PATCH, feature → MINOR)
- [ ] No new network access, open ports, or third-party code, **or** it is explained below
- [ ] No secrets, tokens, personal paths or logs with personal data in the diff

## Security notes

<!-- Does this touch the HTTP server (src/core/http-server.cpp), the overlay page (data/web/),
     the build/CI, or vendored code (deps/)? If yes, describe the impact. Otherwise write "none". -->

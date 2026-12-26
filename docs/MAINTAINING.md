# Maintaining the public repository

How to keep quality and security when other people send pull requests.
Rules for contributors are in [CONTRIBUTING.md](../CONTRIBUTING.md), vulnerability reports in
[SECURITY.md](../SECURITY.md). This page covers GitHub settings and releases.

## Before making the repository public

1. Check the history for secrets and personal data: `git log -p | grep -iE "token|secret|password|@gmail"`.
   Right now the history only has the placeholder `noreply@example.com` in `buildspec.json`, which is fine.
2. Pin third-party actions to commit SHAs (they use tags like `@v4`, `@v3` now):
   `pinact run` or `npx pin-github-action .github/workflows/*.yaml`. Dependabot then keeps the SHAs updated.
3. First CI run: make sure the Windows build (`smtc.cpp` has never been built with MSVC in CI yet)
   and the tests are green.
4. Docs are in English. Only the README (`README.md` / `README.ru.md`, with a language link at the top)
   and the install guides (`packaging/INSTALL.en.txt` / `.ru.txt`) have Russian versions; keep both in sync.

## GitHub settings

**General**
- Pull Requests: allow only *Squash merging*; *Always suggest updating pull request branches*;
  *Automatically delete head branches*.
- Features: Issues on; Discussions optional; Wiki off.

**Actions → General**
- *Allow actions created by GitHub and select non-GitHub actions*: allow `softprops/action-gh-release`,
  `ossf/scorecard-action`.
- *Workflow permissions*: **Read repository contents** (read-only by default; workflows request the
  permissions they need).
- *Fork pull request workflows*: **Require approval for all external contributors**.

**Branches → ruleset for `main`** (Rules → Rulesets → New branch ruleset)
- Restrict deletions, Block force pushes.
- Require a pull request before merging: 1 approval, *Dismiss stale approvals when new commits are pushed*,
  *Require review from Code Owners*, *Require conversation resolution*.
- Require status checks to pass:
  `Tests 🧪 / Unit tests (ubuntu-asan) 🧪`, `Tests 🧪 / Unit tests (windows-msvc) 🧪`,
  `Check Formatting 🔍 / clang-format`, `Build Project 🧱 / Build for Windows 🪟`,
  `Analyze (c-cpp) 🔬`, `Analyze (actions) 🔬`.
- Require signed commits: optional (signing with an SSH key is convenient).
- Leave *Require branches to be up to date* off: `main` gets a version commit after each merge, so every open
  pull request would need an update each time.
- **Version commits:** GitHub Actions commits the version to `main` with the built-in token. That works while the
  ruleset only restricts deletions and force pushes. Once pull requests or status checks are required, the
  push is refused. Then: create an SSH key, add the public part as a deploy key with write access, add *Deploy
  keys* to the bypass list, save the private part as the secret `VERSION_DEPLOY_KEY`, and pass it as `ssh-key:`
  to `actions/checkout` in the `bump-version` job (`push.yaml`) and the `prepare` job (`release.yaml`). A push
  with this key starts the Push workflow once more; it finds nothing to bump, so there is no loop.
- Bypass: nobody else, the admin included. Your own changes go through PRs too, so CI and review history are public.

**Rulesets for tags `*`**: Restrict creations/updates/deletions to the owner only. A tag marks a published
release; it appears when you publish the draft.

**Code security**
- Private vulnerability reporting: **on** (SECURITY.md points to it).
- Dependabot alerts and security updates: on.
- Secret scanning and **Push protection**: on.
- Code scanning: CodeQL is already in `.github/workflows/codeql.yaml` (do not also enable "default setup").

## Reviewing other people's PRs

- Read the whole diff, especially `.github/`, `cmake/`, `deps/`, `buildspec.json`: changes there affect
  what is downloaded during the build, from where, and what ends up in the release.
- New network routes, POST, CORS, a different server address or port: reject by default (see CONTRIBUTING).
- Updating `deps/httplib`: download the file from the upstream tag yourself and compare SHA-256.
- Hashes in `buildspec.json` (OBS sources, obs-deps, Qt): change them only together with the version and
  check them against official obsproject releases.
- For code from new contributors, approve their CI run only after reviewing workflow changes.

## Releasing

The version goes up by itself after each merge ([CONTRIBUTING.md](../CONTRIBUTING.md#version-and-changelog)).
A release is made by hand:

1. Everything is in `main`, CI is green, "Unreleased" in `CHANGELOG.md` reads well.
2. Actions → **Release** → *Run workflow*, branch `main`. Leave the version empty to release the one in `main`
   (or the next PATCH if that one is already released), or enter a higher one, for example `0.38.0` or `1.0.0`.
3. The workflow commits the version and moves the "Unreleased" entries under it with today's date, then builds
   the plugin and creates a **draft** release with these entries, the Windows installer and archives, `SHA256SUMS.txt` and a build
   provenance attestation (`gh attestation verify …`).
4. Download the installer (`…-windows-x64-setup.exe`) and the Windows archives from the draft (`…-windows-x64.zip` for OBS 33+ and
   `…-windows-x64-legacy.zip`), test them in OBS, publish the draft. Publishing creates the tag.

If the draft is no good, delete it, merge the fix and run the workflow again: the entries of the version that
never came out move into the new one. If the build failed after the version commit, run the workflow again.

**Signing the exe/dll (Authenticode).** Without it Windows SmartScreen and antivirus tools sometimes
complain about the installer and the DLL. Free for open source: [SignPath Foundation](https://signpath.org/); paid:
Azure Trusted Signing. It is added as a separate step in `build-project.yaml` after the Windows build.
Keys go only into GitHub Secrets of the `release` environment, available only to the Release workflow.

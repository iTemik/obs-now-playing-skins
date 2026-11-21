# Maintaining the public repository

**English** | [Русский](MAINTAINING.ru.md)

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
4. Docs come in two languages: English in `README.md`, `docs/*.md`, `CONTRIBUTING.md`, `SECURITY.md`;
   Russian in the same names with `.ru.md`. Each file starts with a link to the other language.
   When you change one, change the other too.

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
- Require status checks to pass (*Require branches to be up to date*):
  `Tests 🧪 / Unit tests (ubuntu-asan) 🧪`, `Tests 🧪 / Unit tests (windows-msvc) 🧪`,
  `Check Formatting 🔍 / clang-format`, `Build Project 🧱 / Build for Windows 🪟`,
  `Analyze (c-cpp) 🔬`, `Analyze (actions) 🔬`.
- Require signed commits: optional (signing with an SSH key is convenient).
- Bypass: nobody, the admin included. Your own changes go through PRs too, so CI and review history are public.

**Rulesets for tags `*`**: Restrict creations/updates/deletions to the owner only. Releases are built
from tags, so a tag is a release.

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

1. Everything is in `main`, CI is green. The version in `buildspec.json` and the `CHANGELOG.md` entry are ready.
2. Version tag: `git tag -s 0.7.0 -m "0.7.0" && git push origin 0.7.0` (signed tag).
3. The `Push` workflow builds Windows/macOS/Linux and creates a **draft** release with the files,
   `SHA256SUMS.txt` and a build provenance attestation (`gh attestation verify …`).
4. Download the Windows archives from the draft (`…-windows-x64.zip` for OBS 33+ and
   `…-windows-x64-legacy.zip`), test them in OBS, publish the draft. If the draft has only one Windows
   archive, fix the file pattern in `.github/workflows/push.yaml` (the `windows-x64;zip|exe` line) so both
   are included.

**Signing the exe/dll (Authenticode).** Without it Windows SmartScreen and antivirus tools sometimes
complain about the DLL. Free for open source: [SignPath Foundation](https://signpath.org/); paid:
Azure Trusted Signing. It is added as a separate step in `build-project.yaml` after the Windows build.
Keys go only into GitHub Secrets of the `release` environment, available only to the tag workflow.

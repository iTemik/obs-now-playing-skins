# Security policy

## Reporting a vulnerability

Please **do not open a public issue**. Report privately:
[Security → Report a vulnerability](https://github.com/iTemik/obs-now-playing-skins/security/advisories/new).
Include the plugin version, what an attacker can do, and steps to reproduce.
You should get a reply within 7 days.

Only the latest release gets security fixes, so please update before reporting.

## What the plugin can access

- It reads what Windows media controls show (title, artist, album, cover, play state). It controls the player
  only when you click the buttons in the OBS dock.
- It runs a read-only server on `127.0.0.1:8765` for the overlay. Other computers cannot reach it, and
  websites in your browser cannot read it.
- With the visualizer on, it listens to one OBS audio source: Desktop Audio or the one you pick. Nothing is
  recorded.
- It makes no outgoing connections, has no telemetry, and does not read browser data or cookies. The only file
  it reads outside its own folders is the background image you pick.

Not covered: programs already running on your PC (they can read the same media information from Windows), and
vulnerabilities in OBS, its browser source or Windows.

How the server is protected: [CONTRIBUTING.md](CONTRIBUTING.md#local-server-protections).

## Verifying downloads

Download the plugin only from this repository's
[Releases page](https://github.com/iTemik/obs-now-playing-skins/releases). To check that GitHub Actions built
the archive from this repository, use the [GitHub CLI](https://cli.github.com/):

```
gh attestation verify <downloaded file>.zip --repo iTemik/obs-now-playing-skins
```

Or compare the output of `certutil -hashfile <downloaded file>.zip SHA256` with `SHA256SUMS.txt` in the release.

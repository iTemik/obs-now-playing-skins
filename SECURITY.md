# Security policy

## Reporting a vulnerability

Please **do not open a public issue**. Report privately through GitHub:
**Security → Report a vulnerability** (https://github.com/iTemik/obs-now-playing-skins/security/advisories/new).

Include the plugin version, what an attacker can do, and steps to reproduce.
You should get a reply within 7 days. Fixes for confirmed issues are released as a new
version with a GitHub Security Advisory; you are credited unless you ask not to be.

## Supported versions

Only the latest release gets security fixes. Please update before reporting.

## What the plugin does (security model)

The plugin runs inside OBS on the streamer's PC (Windows). It:

- **reads** what Windows media controls show (title, artist, album, cover, play state) from
  browsers and player apps, and sends play / pause / next / previous **only when the streamer
  clicks the OBS dock buttons**;
- runs a small **read-only HTTP server on `127.0.0.1:8765`** so the OBS browser source can show
  the overlay page (`/overlay`, `/api/state`, `/api/audio`, `/cover`);
- when the audio visualizer is on, **listens to one OBS audio source** (Desktop Audio or the one the
  streamer picked) inside OBS and turns it into spectrum bands for the overlay;
- stores its settings (the selected player and the players hidden from "Auto") in the OBS plugin
  config folder.

It does not make outgoing network connections, does not read browser data, cookies or files
outside its own folders, and has no telemetry.

### Protections of the local server

| Threat | Protection |
| --- | --- |
| Other computers on the network | Bound to `127.0.0.1` only. |
| A website you visit reads what you listen to | No CORS headers; requests with a foreign `Origin` or `Sec-Fetch-Site: cross-site/same-site` get 403; `Cross-Origin-Resource-Policy: same-origin`. |
| DNS rebinding (`evil.example` resolving to 127.0.0.1) | `Host` must be `127.0.0.1:8765` or `localhost:8765`, otherwise 421. |
| A website controls the player | There are no state-changing routes; only GET/HEAD are accepted. |
| Script injection through track titles | JSON is escaped (incl. `<`, `>`, `&`, U+2028/9, invalid UTF-8); the overlay writes text with `textContent` only; strict Content-Security-Policy. |
| A malicious "cover" served as HTML/SVG | Cover type is detected from the bytes (PNG/JPEG/GIF/WebP/BMP only), `nosniff`, `CSP: sandbox`; the overlay loads covers only from `/cover`. |
| Reading files through the background image | The server never takes a path. The plugin reads only the file the streamer picked in the source properties, checks it is an image (≤ 10 MB) and serves it from memory under a numeric id, with `nosniff` and `CSP: sandbox`. |
| Own skin CSS files | Only `*.css` files directly in the user's skins folder (OBS plugin_config) and the plugin's `data/skins/_examples` are read; names are validated (no separators, `..`, `+`, control characters), ≤ 256 KB, no NUL bytes. The CSS goes into the browser source's own CSS setting; the server never serves files. The overlay CSP still blocks external images, fonts and connections, so a shared skin cannot load remote content or track viewers. CSS cannot run scripts. Built-in skin folders (`data/skins/<id>/`) ship with the plugin and are put into the page when it loads; a skin whose files could end the `<style>` or bring a `<script>` is refused. |
| A website listens to your audio through the visualizer | `/api/audio` has the same Host / Origin / `Sec-Fetch-Site` checks and no CORS. It exists only while a source has the visualizer on, is addressed by that source's numeric id, and sends 64 spectrum bands about 50 times a second; the waveform (only for the "line" style) is 128 averaged points of about 10 ms out of every 20 ms, not a recording. Nothing is stored. |
| Another program takes over port 8765 | Exclusive bind (`SO_EXCLUSIVEADDRUSE` on Windows). If the port is already taken, the plugin logs an error and the overlay stays empty. |
| Slow or huge requests | 5 s timeouts, 1 KB body limit, bounded player / command / cover storage. |

### Out of scope

- Programs already running on the same PC under your account. They can read the same media
  information from Windows directly, so the plugin cannot protect it from them.
- Anything a browser or player app chooses to publish to Windows media controls.
- Vulnerabilities in OBS, CEF (OBS browser source) or Windows.

## Verifying downloads

Release builds are made only by GitHub Actions from a version tag. Each release has
`SHA256SUMS.txt` and a signed build provenance attestation:

```
gh attestation verify obs-now-playing-skins-<version>-windows-x64.zip   # or …-windows-x64-legacy.zip --repo iTemik/obs-now-playing-skins
```

(`certutil -hashfile <file> SHA256` on Windows prints the hash to compare with `SHA256SUMS.txt`.)
Download the plugin only from this repository's Releases page.

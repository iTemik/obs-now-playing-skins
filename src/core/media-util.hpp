// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Pure helpers for the Windows media poller (no WinRT, no libobs), so they can be unit tested.
#pragma once

#include <string>
#include <string_view>

namespace nowplaying {

struct AppInfo {
	std::string service_name; // shown to viewers; empty for browsers (the site is unknown)
	std::string app;          // shown in the dock
};

// Maps a Windows AppUserModelId ("Chrome", "Spotify.exe", "308046B0AF4A39CB" ...) to names.
AppInfo app_info(const std::string &aumid);

// Percent-encodes everything except RFC 3986 unreserved characters.
std::string url_encode(std::string_view s);

// Current playback position in seconds from SMTC timeline values (all in seconds).
// `age` is how long ago the timeline was updated; it is added while playing.
// The result is clamped to [0, duration]; 0 when the duration is unknown.
double timeline_position(double start, double end, double position, double age, bool playing);

// Content type detected from the image bytes (PNG, JPEG, GIF, WebP, BMP), or "" when the bytes
// are not one of these. The type the media session reports is never trusted, so the cover
// endpoint cannot be made to serve HTML or SVG.
const char *sniff_image_type(std::string_view bytes);

constexpr size_t kMaxCoverBytes = 10 * 1024 * 1024;

} // namespace nowplaying

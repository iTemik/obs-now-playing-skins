// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
#include "media-util.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace nowplaying {

static std::string lower(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
	return s;
}

static bool has(const std::string &s, const char *needle)
{
	return s.find(needle) != std::string::npos;
}

AppInfo app_info(const std::string &aumid)
{
	std::string a = lower(aumid);
	if (has(a, "spotify"))
		return {"Spotify", "Spotify"};
	if (has(a, "yandex") && has(a, "music"))
		return {"Yandex Music", "Yandex Music"}; // the overlay shows "Яндекс Музыка" with ?lang=ru
	if (has(a, "chrome"))
		return {"", "Google Chrome"};
	if (has(a, "msedge") || has(a, "microsoftedge"))
		return {"", "Microsoft Edge"};
	// 308046B0AF4A39CB is the AUMID hash Firefox registers with.
	if (has(a, "firefox") || has(a, "308046b0af4a39cb"))
		return {"", "Firefox"};
	if (has(a, "opera"))
		return {"", "Opera"};
	if (has(a, "yandex"))
		return {"", "Yandex Browser"};
	return {"", aumid};
}

std::string url_encode(std::string_view s)
{
	static const char *hex = "0123456789ABCDEF";
	std::string out;
	out.reserve(s.size());
	for (unsigned char c : s) {
		if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
			out += (char)c;
		} else {
			out += '%';
			out += hex[c >> 4];
			out += hex[c & 15];
		}
	}
	return out;
}

double timeline_position(double start, double end, double position, double age, bool playing)
{
	double dur = end - start;
	if (!std::isfinite(dur) || dur <= 0)
		return 0;
	double pos = position - start;
	if (playing && std::isfinite(age) && age > 0)
		pos += age;
	if (!std::isfinite(pos))
		return 0;
	return std::clamp(pos, 0.0, dur);
}

static bool starts_with(std::string_view s, std::string_view p)
{
	return s.size() >= p.size() && s.compare(0, p.size(), p) == 0;
}

const char *sniff_image_type(std::string_view b)
{
	if (b.empty() || b.size() > kMaxCoverBytes)
		return "";
	if (starts_with(b, std::string_view("\x89PNG\r\n\x1a\n", 8)))
		return "image/png";
	if (starts_with(b, "\xFF\xD8\xFF"))
		return "image/jpeg";
	if (starts_with(b, "GIF87a") || starts_with(b, "GIF89a"))
		return "image/gif";
	if (b.size() >= 12 && starts_with(b, "RIFF") && b.compare(8, 4, "WEBP") == 0)
		return "image/webp";
	if (b.size() >= 26 && starts_with(b, "BM"))
		return "image/bmp";
	return "";
}

} // namespace nowplaying

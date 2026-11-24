// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
#include "overlay-url.hpp"

#include "audio-viz.hpp"
#include "skins.hpp"
#include "text.hpp"

#include <algorithm>
#include <cstdio>

namespace nowplaying {

std::string normalize_skin(const std::string &skin)
{
	return pick(skin, kSkins, "classic");
}

bool skin_has_detailed(const std::string &skin)
{
	return normalize_skin(skin) != "minimal";
}

bool skin_has_palette(const std::string &skin)
{
	std::string s = normalize_skin(skin);
	return s == "classic" || s == "minimal";
}

std::string normalize_palette(const std::string &palette)
{
	return pick(palette, kPalette, "blue");
}

std::string normalize_bg_fit(const std::string &fit)
{
	return pick(fit, kBgFits, "cover");
}

std::string normalize_shape(const std::string &shape)
{
	return pick(shape, kShapes, "rect");
}

Size shape_size(const std::string &shape, bool viz)
{
	std::string s = normalize_shape(shape);
	if (s == "square")
		return {300, 320};
	if (s == "circle")
		return {300, viz ? 420 : 390};
	return {480, 170};
}

Theme parse_theme(const std::string &theme)
{
	Theme s;
	constexpr size_t prefix_len = std::char_traits<char>::length(kOwnThemePrefix);
	if (theme.rfind(kOwnThemePrefix, 0) == 0) {
		std::string name = theme.substr(prefix_len);
		if (is_valid_skin_name(name))
			s.own_skin = name;
		return s;
	}
	std::string skin = theme;
	if (!skin.empty() && skin.back() == '+') {
		s.detailed = true;
		skin.pop_back();
	}
	s.skin = normalize_skin(skin);
	if (s.skin != skin || !skin_has_detailed(s.skin))
		s.detailed = false; // unknown skin: plain classic; minimal has no "+"
	return s;
}

std::string theme_id(const std::string &skin, bool detailed)
{
	return normalize_skin(skin) + (detailed && skin_has_detailed(skin) ? "+" : "");
}

std::string own_theme_id(const std::string &own_skin)
{
	return kOwnThemePrefix + own_skin;
}

std::string theme_id(const Theme &s)
{
	return s.own_skin.empty() ? theme_id(s.skin, s.detailed) : own_theme_id(s.own_skin);
}

std::string abgr_hex(uint32_t c)
{
	char hex[8];
	snprintf(hex, sizeof(hex), "%02x%02x%02x", (unsigned)(c & 0xff), (unsigned)((c >> 8) & 0xff),
		 (unsigned)((c >> 16) & 0xff));
	return hex;
}

std::string overlay_url(const OverlayOptions &o, int port)
{
	std::string url = "http://127.0.0.1:" + std::to_string(port) + "/overlay?x=1";
	if (!o.hide_on_pause)
		url += "&hideOnPause=0";
	if (!o.show_progress)
		url += "&progress=0";
	if (o.align_right)
		url += "&align=right";
	if (o.demo)
		url += "&demo=1";
	std::string skin = normalize_skin(o.skin);
	bool minimal = skin == "minimal"; // one line: no shape, detail or visualizer
	url += "&skin=" + skin;
	std::string shape = normalize_shape(o.shape);
	if (shape != "rect" && !minimal)
		url += "&shape=" + shape;
	if (o.detailed && !minimal)
		url += "&detailed=1";
	if (o.custom_colors) {
		url += "&accent=" + abgr_hex(o.accent_abgr);
		url += "&bg=" + abgr_hex(o.background_abgr);
		url += "&fg=" + abgr_hex(o.text_abgr);
	}
	int scale = std::clamp(o.scale, 1, 3);
	if (scale > 1)
		url += "&scale=" + std::to_string(scale);
	url += "&opacity=" + std::to_string(std::clamp(o.opacity, 0, 100));
	if (o.background_id > 0) {
		url += "&bgimg=" + std::to_string(o.background_id) + "&bgv=" + std::to_string(o.background_version);
		std::string fit = normalize_bg_fit(o.bg_fit);
		if (fit != "cover")
			url += "&bgfit=" + fit;
		url += "&bgx=" + std::to_string(std::clamp(o.bg_x, 0, 100));
		url += "&bgy=" + std::to_string(std::clamp(o.bg_y, 0, 100));
		int zoom = std::clamp(o.bg_zoom, 100, 400);
		if (zoom != 100)
			url += "&bgzoom=" + std::to_string(zoom);
	}
	if (o.lang.rfind("ru", 0) == 0)
		url += "&lang=ru";
	if (skin_has_palette(skin)) {
		std::string palette = normalize_palette(o.palette);
		if (palette != "blue") // the default color needs no parameter
			url += "&palette=" + palette;
	}
	if (!o.viz.empty() && o.viz_id > 0 && !minimal)
		url += "&viz=" + normalize_viz_style(o.viz) + "&vizid=" + std::to_string(o.viz_id);
	return url;
}

} // namespace nowplaying

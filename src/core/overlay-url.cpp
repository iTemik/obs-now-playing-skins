// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
#include "overlay-url.hpp"

#include "audio-viz.hpp"
#include "skins.hpp"

#include <algorithm>
#include <cstdio>

namespace nowplaying {

std::string normalize_skin(const std::string &skin)
{
	for (const char *s : kSkins)
		if (skin == s)
			return skin;
	return "classic";
}

bool skin_has_detail(const std::string &skin)
{
	return normalize_skin(skin) != "minimal";
}

bool skin_has_tint(const std::string &skin)
{
	std::string s = normalize_skin(skin);
	return s == "classic" || s == "minimal";
}

std::string normalize_tint(const std::string &tint)
{
	if (tint == "light")
		return "silver";
	for (const char *t : kTints)
		if (tint == t)
			return tint;
	return "blue";
}

std::string normalize_shape(const std::string &shape)
{
	for (const char *s : kShapes)
		if (shape == s)
			return shape;
	return "rect";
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

int fix_old_height(const std::string &shape, int height)
{
	// Up to 0.14.1 the sizes were 480x130, 300x300 and 300x380: too small for the detailed
	// skins and the card shadow, so the bottom edge was cut off.
	std::string s = normalize_shape(shape);
	int old = s == "square" ? 300 : s == "circle" ? 380 : 130;
	return height == old ? shape_size(s).height : height;
}

Theme parse_theme(const std::string &theme)
{
	Theme t;
	if (theme.rfind("user:", 0) == 0) {
		size_t plus = theme.find('+');
		std::string name = theme.substr(5, plus == std::string::npos ? std::string::npos : plus - 5);
		if (is_valid_skin_name(name))
			t.user_skin = name;
		t.shape = plus == std::string::npos ? "rect" : normalize_shape(theme.substr(plus + 1));
		return t;
	}
	size_t plus = theme.find('+');
	t.skin = normalize_skin(theme.substr(0, plus));
	t.shape = plus == std::string::npos ? "rect" : normalize_shape(theme.substr(plus + 1));
	return t;
}

std::string theme_id(const std::string &skin, const std::string &shape)
{
	std::string sh = normalize_shape(shape);
	return normalize_skin(skin) + (sh == "rect" ? "" : "+" + sh);
}

std::string user_theme_id(const std::string &user_skin, const std::string &shape)
{
	std::string sh = normalize_shape(shape);
	return "user:" + user_skin + (sh == "rect" ? "" : "+" + sh);
}

Style parse_style(const std::string &style)
{
	Style s;
	if (style.rfind("user:", 0) == 0) {
		std::string name = style.substr(5);
		if (is_valid_skin_name(name))
			s.user_skin = name;
		return s;
	}
	std::string skin = style;
	if (!skin.empty() && skin.back() == '+') {
		s.detailed = true;
		skin.pop_back();
	}
	s.skin = normalize_skin(skin);
	if (s.skin != skin || !skin_has_detail(s.skin))
		s.detailed = false; // unknown skin: plain classic; minimal has no "+"
	return s;
}

std::string style_id(const std::string &skin, bool detailed)
{
	return normalize_skin(skin) + (detailed && skin_has_detail(skin) ? "+" : "");
}

std::string user_style_id(const std::string &user_skin)
{
	return "user:" + user_skin;
}

std::string style_id(const Style &s)
{
	return s.user_skin.empty() ? style_id(s.skin, s.detailed) : user_style_id(s.user_skin);
}

Style legacy_style(const Theme &theme, const std::string &detail)
{
	Style s;
	s.skin = normalize_skin(theme.skin);
	s.user_skin = theme.user_skin;
	s.detailed = s.user_skin.empty() && detail == "rich";
	return s;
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
		url += "&detail=rich";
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
		std::string fit = "cover";
		for (const char *f : kBgFits)
			if (o.bg_fit == f)
				fit = f;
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
	if (skin_has_tint(skin)) {
		std::string tint = normalize_tint(o.tint);
		if (tint != "blue") // the default color needs no parameter
			url += "&tint=" + tint;
	}
	if (!o.viz.empty() && o.viz_id > 0 && !minimal)
		url += "&viz=" + normalize_viz_style(o.viz) + "&vizid=" + std::to_string(o.viz_id);
	return url;
}

} // namespace nowplaying

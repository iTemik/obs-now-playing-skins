// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
#include "core/overlay-url.hpp"
#include "test.hpp"

#include <iterator>

using namespace nowplaying;

TEST(defaults)
{
	CHECK_EQ(overlay_url(OverlayOptions{}, 8765),
		 std::string("http://127.0.0.1:8765/overlay?x=1&skin=classic&opacity=80"));
}

TEST(lang_ru_only_for_russian_obs)
{
	OverlayOptions o;
	CHECK(overlay_url(o, 1).find("lang=") == std::string::npos);
	o.lang = "en-US";
	CHECK(overlay_url(o, 1).find("lang=") == std::string::npos);
	o.lang = "ru-RU";
	CHECK(overlay_url(o, 1).find("&lang=ru") != std::string::npos);
}

TEST(visualizer)
{
	OverlayOptions o;
	CHECK(overlay_url(o, 1).find("viz") == std::string::npos);
	o.viz = "fire";
	CHECK(overlay_url(o, 1).find("viz") == std::string::npos); // no analyzer id: off
	o.viz_id = 7;
	CHECK(overlay_url(o, 1).find("&viz=fire&vizid=7") != std::string::npos);
	o.viz = "x&evil=1";
	CHECK(overlay_url(o, 1).find("&viz=bars&vizid=7") != std::string::npos);
	CHECK(overlay_url(o, 1).find("evil") == std::string::npos);
}

TEST(all_options)
{
	OverlayOptions o;
	o.hide_on_pause = false;
	o.show_progress = false;
	o.align_right = true;
	o.demo = true;
	o.skin = "nord";
	o.detailed = true;
	o.shape = "circle";
	o.custom_colors = true;
	o.accent_abgr = 0xFF5C3BFF;     // #ff3b5c
	o.background_abgr = 0xFF332211; // #112233
	o.text_abgr = 0x00ABCDEF;       // #efcdab, alpha ignored
	o.opacity = 35;
	o.background_id = 3;
	o.background_version = 7;
	CHECK_EQ(overlay_url(o, 1234),
		 std::string("http://127.0.0.1:1234/overlay?x=1&hideOnPause=0&progress=0"
			     "&align=right&demo=1&skin=nord&shape=circle&detail=rich&accent=ff3b5c&bg=112233"
			     "&fg=efcdab&opacity=35&bgimg=3&bgv=7&bgx=50&bgy=50"));
}

TEST(skin_colors_are_used_unless_custom)
{
	OverlayOptions o;
	o.accent_abgr = 0xFF000000;
	CHECK(overlay_url(o, 1).find("accent=") == std::string::npos);
}

TEST(unknown_skin_and_bad_opacity_are_normalized)
{
	OverlayOptions o;
	o.skin = "../../etc";
	o.opacity = 250;
	std::string u = overlay_url(o, 1);
	CHECK(u.find("&skin=classic") != std::string::npos);
	CHECK(u.find("&opacity=100") != std::string::npos);
	o.opacity = -5;
	CHECK(overlay_url(o, 1).find("&opacity=0") != std::string::npos);
}

TEST(all_skins_are_known)
{
	for (const char *s : kSkins)
		CHECK_EQ(normalize_skin(s), std::string(s));
	CHECK_EQ(normalize_skin(""), std::string("classic"));
	CHECK_EQ(normalize_skin("NORD"), std::string("classic"));
}

TEST(shapes)
{
	for (const char *s : kShapes)
		CHECK_EQ(normalize_shape(s), std::string(s));
	CHECK_EQ(normalize_shape("triangle"), std::string("rect"));
	OverlayOptions o;
	o.shape = "rect";
	CHECK(overlay_url(o, 1).find("shape=") == std::string::npos);
	o.shape = "square";
	CHECK(overlay_url(o, 1).find("&shape=square") != std::string::npos);
	o.shape = "x&demo=1";
	CHECK(overlay_url(o, 1).find("shape=") == std::string::npos);
	CHECK_EQ(shape_size("rect").width, 480);
	CHECK_EQ(shape_size("square").height, 320);
	CHECK_EQ(shape_size("circle").height, 390);
	CHECK_EQ(shape_size("bad").height, 170);
	CHECK_EQ(shape_size("circle", true).height, 420);
	CHECK_EQ(shape_size("rect", true).height, 170);
	CHECK_EQ(shape_size("square", true).height, 320);
	CHECK_EQ(fix_old_height("rect", 130), 170);
	CHECK_EQ(fix_old_height("square", 300), 320);
	CHECK_EQ(fix_old_height("circle", 380), 390);
	CHECK_EQ(fix_old_height("rect", 300), 300); // set by hand: kept
	CHECK_EQ(fix_old_height("circle", 130), 130);
}

TEST(themes)
{
	Theme t = parse_theme("nord+circle");
	CHECK_EQ(t.skin, std::string("nord"));
	CHECK_EQ(t.shape, std::string("circle"));
	t = parse_theme("glass");
	CHECK_EQ(t.skin, std::string("glass"));
	CHECK_EQ(t.shape, std::string("rect"));
	t = parse_theme("evil+../x");
	CHECK_EQ(t.skin, std::string("classic"));
	CHECK_EQ(t.shape, std::string("rect"));
	t = parse_theme("");
	CHECK_EQ(t.skin, std::string("classic"));
	CHECK_EQ(theme_id("nord", "rect"), std::string("nord"));
	CHECK_EQ(theme_id("forest", "square"), std::string("forest+square"));
	CHECK_EQ(theme_id("bad", "bad"), std::string("classic"));
	for (const char *sk : kSkins)
		for (const char *sh : kShapes) {
			Theme r = parse_theme(theme_id(sk, sh));
			CHECK_EQ(r.skin, std::string(sk));
			CHECK_EQ(r.shape, std::string(sh));
		}
}

TEST(scale)
{
	OverlayOptions o;
	CHECK(overlay_url(o, 1).find("scale=") == std::string::npos);
	o.scale = 2;
	CHECK(overlay_url(o, 1).find("&scale=2") != std::string::npos);
	o.scale = 9;
	CHECK(overlay_url(o, 1).find("&scale=3") != std::string::npos);
}

TEST(background_layout)
{
	OverlayOptions o;
	o.background_id = 2;
	o.background_version = 5;
	o.bg_fit = "contain";
	o.bg_x = 10;
	o.bg_y = 200;
	o.bg_zoom = 150;
	std::string u = overlay_url(o, 8765);
	CHECK(u.find("&bgimg=2&bgv=5&bgfit=contain&bgx=10&bgy=100&bgzoom=150") != std::string::npos);
	o.bg_fit = "evil&x=1";
	o.bg_zoom = 5;
	u = overlay_url(o, 8765);
	CHECK(u.find("bgfit") == std::string::npos);
	CHECK(u.find("bgzoom") == std::string::npos);
	o.background_id = 0; // no image: no layout params
	CHECK(overlay_url(o, 8765).find("bgx") == std::string::npos);
}

TEST(tint_only_for_classic)
{
	OverlayOptions o;
	o.tint = "red";
	CHECK(overlay_url(o, 8765).find("&tint=red") != std::string::npos);
	o.tint = "blue"; // the default color needs no parameter
	CHECK(overlay_url(o, 8765).find("tint") == std::string::npos);
	o.tint = "red&x";
	CHECK(overlay_url(o, 8765).find("tint") == std::string::npos);
	o.tint = "red";
	o.skin = "nord";
	CHECK(overlay_url(o, 8765).find("tint") == std::string::npos);
	CHECK(normalize_skin("police") == "police");
}

TEST(new_tints_and_minimal_skin)
{
	CHECK_EQ(std::size(kTints), std::size(kTintColors));
	CHECK_EQ(std::size(kTints), std::size(kTintBases));
	CHECK_EQ(std::size(kTints), std::size(kTintMix));
	CHECK_EQ(normalize_tint("light"), std::string("silver")); // renamed in 0.26.0
	CHECK_EQ(normalize_tint("evil"), std::string("blue"));
	CHECK_EQ(std::string(kSkins[1]), std::string("minimal")); // right after Classic / Classic+
	OverlayOptions o;
	o.tint = "light";
	CHECK(overlay_url(o, 8765).find("&tint=silver") != std::string::npos);
	for (const char *t : {"mint", "gray", "dark", "silver", "lightyellow"}) {
		o.tint = t;
		CHECK(overlay_url(o, 8765).find(std::string("&tint=") + t) != std::string::npos);
	}
	// minimal: classic palette, one line, so no shape, detail or visualizer; progress stays optional
	o.skin = "minimal";
	o.tint = "mint";
	o.shape = "circle";
	o.detailed = true;
	o.show_progress = false;
	o.viz = "bars";
	o.viz_id = 3;
	std::string u = overlay_url(o, 8765);
	CHECK(u.find("&skin=minimal") != std::string::npos);
	CHECK(u.find("&tint=mint") != std::string::npos);
	for (const char *no : {"shape=", "detail=", "viz="})
		CHECK(u.find(no) == std::string::npos);
	CHECK(u.find("&progress=0") != std::string::npos);
	CHECK(skin_has_tint("minimal") && skin_has_tint("classic") && !skin_has_tint("nord"));
	CHECK(!skin_has_detail("minimal") && skin_has_detail("classic"));
	CHECK_EQ(style_id("minimal", true), std::string("minimal"));
	CHECK(!parse_style("minimal+").detailed);
	CHECK_EQ(parse_style("minimal+").skin, std::string("minimal"));
	CHECK(kMinimalHeight < shape_size("rect").height && kMinimalWidth < shape_size("rect").width);
}

TEST(user_themes)
{
	Theme t = parse_theme("user:Неон+circle");
	CHECK_EQ(t.user_skin, std::string("Неон"));
	CHECK_EQ(t.shape, std::string("circle"));
	CHECK_EQ(t.skin, std::string("classic"));
	t = parse_theme("user:Neon");
	CHECK_EQ(t.user_skin, std::string("Neon"));
	CHECK_EQ(t.shape, std::string("rect"));
	CHECK_EQ(user_theme_id("Neon", "square"), std::string("user:Neon+square"));
	CHECK_EQ(parse_theme(user_theme_id("Neon", "square")).user_skin, std::string("Neon"));
	for (const char *bad : {"user:../x", "user:", "user:_template", "user:a\\b+circle"})
		CHECK(parse_theme(bad).user_skin.empty());
	CHECK(parse_theme("nord+circle").user_skin.empty());
}

TEST(styles)
{
	Style s = parse_style("nord+");
	CHECK_EQ(s.skin, std::string("nord"));
	CHECK(s.detailed);
	s = parse_style("nord");
	CHECK(!s.detailed);
	s = parse_style("evil+");
	CHECK_EQ(s.skin, std::string("classic"));
	CHECK(!s.detailed);
	CHECK(parse_style("+").skin == "classic" && !parse_style("+").detailed);
	CHECK_EQ(parse_style("user:Neon").user_skin, std::string("Neon"));
	CHECK(parse_style("user:../x").user_skin.empty());
	for (const char *sk : kSkins)
		for (bool d : {false, true}) {
			Style r = parse_style(style_id(sk, d));
			CHECK_EQ(r.skin, std::string(sk));
			CHECK_EQ(r.detailed, d && skin_has_detail(sk));
		}
	CHECK_EQ(style_id(parse_style("user:Neon")), std::string("user:Neon"));
}

TEST(legacy_styles)
{
	Style s = legacy_style(parse_theme("nord+circle"), "rich");
	CHECK_EQ(style_id(s), std::string("nord+"));
	CHECK_EQ(style_id(legacy_style(parse_theme("glass+square"), "simple")), std::string("glass"));
	CHECK_EQ(style_id(legacy_style(parse_theme("user:Neon+circle"), "rich")), std::string("user:Neon"));
	CHECK_EQ(style_id(legacy_style(parse_theme(""), "")), std::string("classic"));
}

TEST(hex)
{
	CHECK_EQ(abgr_hex(0xFFF58727), std::string("2787f5"));
	CHECK_EQ(abgr_hex(0), std::string("000000"));
}

int main()
{
	return run_tests();
}

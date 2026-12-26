// SPDX-License-Identifier: GPL-2.0-or-later
#include "core/audio-viz.hpp"
#include "core/overlay-url.hpp"
#include "core/text.hpp"
#include "repo-skins.hpp"
#include "test.hpp"

#include <iterator>

using namespace nowplaying;

// ids of the built-in skins, in Theme list order (loaded from data/skins in main)
static std::vector<std::string> skin_ids()
{
	std::vector<std::string> ids;
	for (const BuiltinSkin &s : *builtin_skins())
		ids.push_back(s.id);
	return ids;
}

TEST(defaults)
{
	CHECK_EQ(overlay_url(OverlayOptions{}, 8765),
		 std::string("http://127.0.0.1:8765/overlay?x=1&skin=classic&opacity=80&palette=blue"));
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
	CHECK(overlay_url(o, 1).find("&scene=") == std::string::npos);
	o.scene_id = 7;
	CHECK(overlay_url(o, 1).find("&scene=7") != std::string::npos);
	o.shape = "square"; // the cover hides the scene
	CHECK(overlay_url(o, 1).find("&scene=") == std::string::npos);
	o.shape = "rect";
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
			     "&align=right&demo=1&skin=nord&shape=circle&detailed=1&accent=ff3b5c&bg=112233"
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
	CHECK_EQ(skin_ids().size(), size_t(11));
	for (const std::string &s : skin_ids())
		CHECK_EQ(normalize_skin(s), s);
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
	o.bg_zoom = 5000;
	CHECK(overlay_url(o, 8765).find("&bgzoom=1000") != std::string::npos);
	o.background_id = 0; // no image: no layout params
	CHECK(overlay_url(o, 8765).find("bgx") == std::string::npos);
}

TEST(palette_only_for_classic)
{
	OverlayOptions o;
	o.palette = "red";
	CHECK(overlay_url(o, 8765).find("&palette=red") != std::string::npos);
	o.palette = "blue"; // the default color is sent too: the page applies only the color it gets
	CHECK(overlay_url(o, 8765).find("&palette=blue") != std::string::npos);
	o.palette = "red&x";
	CHECK(overlay_url(o, 8765).find("&palette=blue") != std::string::npos);
	CHECK(overlay_url(o, 8765).find("red&x") == std::string::npos);
	o.palette = ""; // own skins: no palette
	CHECK(overlay_url(o, 8765).find("palette") == std::string::npos);
	o.palette = "red";
	o.skin = "nord";
	CHECK(overlay_url(o, 8765).find("palette") == std::string::npos);
	CHECK(normalize_skin("police") == "police");
}

TEST(palette_and_minimal_skin)
{
	CHECK_EQ(std::size(kPalette), std::size(kPaletteAccents));
	CHECK_EQ(std::size(kPalette), std::size(kPaletteCards));
	CHECK_EQ(std::size(kPalette), std::size(kPaletteCardsTo));
	CHECK_EQ(std::size(kPalette), std::size(kPaletteCardsFrom));
	CHECK_EQ(normalize_palette("evil"), std::string("blue"));
	const std::vector<std::string> ids = skin_ids();
	CHECK_EQ(ids[0], std::string("classic"));
	CHECK_EQ(ids[1], std::string("minimal")); // right after Classic / Classic+
	OverlayOptions o;
	o.palette = "light"; // unknown: the default color
	CHECK(overlay_url(o, 8765).find("&palette=blue") != std::string::npos);
	for (const char *t : {"mint", "gray", "dark", "silver", "lightyellow"}) {
		o.palette = t;
		CHECK(overlay_url(o, 8765).find(std::string("&palette=") + t) != std::string::npos);
	}
	// minimal: classic palette, one line, so no shape, detail or visualizer; progress stays optional
	o.skin = "minimal";
	o.palette = "mint";
	o.shape = "circle";
	o.detailed = true;
	o.show_progress = false;
	o.viz = "bars";
	o.viz_id = 3;
	std::string u = overlay_url(o, 8765);
	CHECK(u.find("&skin=minimal&line=1") != std::string::npos);
	CHECK(u.find("&palette=mint") != std::string::npos);
	for (const char *no : {"shape=", "detailed=", "viz="})
		CHECK(u.find(no) == std::string::npos);
	CHECK(u.find("&progress=0") != std::string::npos);
	CHECK(skin_caps("minimal").palette && skin_caps("classic").palette && !skin_caps("nord").palette);
	CHECK(!skin_caps("minimal").detailed && skin_caps("classic").detailed);
	CHECK_EQ(theme_id("minimal", true), std::string("minimal"));
	CHECK(!parse_theme("minimal+").detailed);
	CHECK_EQ(parse_theme("minimal+").skin, std::string("minimal"));
	const BuiltinSkin *m = find_builtin_skin(*builtin_skins(), "minimal");
	CHECK(m && m->one_line && m->size.width == 320 && m->size.height == 42);
	CHECK(overlay_url(OverlayOptions{}, 1).find("line=") == std::string::npos);
}

TEST(skin_caps_table)
{
	// minimal: a fixed-size strip with the palette, nothing else
	const SkinCaps m = skin_caps("minimal");
	CHECK(!m.detailed && m.palette && !m.shape && !m.viz);
	const SkinCaps c = skin_caps("classic");
	CHECK(c.detailed && c.palette && c.shape && c.viz);
	// every other skin: shapes and visualizer; the themed ones are detailed with their own colors,
	// Neon has no "+" variant, Outline takes the palette
	for (const std::string &s : skin_ids()) {
		if (s == "classic" || s == "minimal")
			continue;
		const SkinCaps k = skin_caps(s);
		CHECK(k.shape && k.viz);
		CHECK_EQ(k.detailed, s != "neon" && s != "outline");
		CHECK_EQ(k.palette, s == "outline");
	}
	// unknown skins are drawn as classic
	for (const char *bad : {"", "evil", "Minimal", "minimal+"}) {
		const SkinCaps k = skin_caps(bad);
		CHECK(k.detailed == c.detailed && k.palette == c.palette && k.shape == c.shape && k.viz == c.viz);
	}
	// the overlay URL sends exactly what the caps allow
	for (const std::string &sk : skin_ids()) {
		OverlayOptions o;
		o.skin = sk;
		o.shape = "square";
		o.detailed = true;
		o.palette = "red";
		o.viz = "led";
		o.viz_id = 2;
		std::string u = overlay_url(o, 8765);
		const SkinCaps k = skin_caps(sk);
		CHECK_EQ(u.find("&shape=square") != std::string::npos, k.shape);
		CHECK_EQ(u.find("&detailed=1") != std::string::npos, k.detailed);
		CHECK_EQ(u.find("&palette=red") != std::string::npos, k.palette);
		CHECK_EQ(u.find("&viz=led&vizid=2") != std::string::npos, k.viz);
	}
}

TEST(themes)
{
	Theme s = parse_theme("nord+");
	CHECK_EQ(s.skin, std::string("nord"));
	CHECK(s.detailed);
	s = parse_theme("nord");
	CHECK(!s.detailed);
	s = parse_theme("evil+");
	CHECK_EQ(s.skin, std::string("classic"));
	CHECK(!s.detailed);
	CHECK(parse_theme("+").skin == "classic" && !parse_theme("+").detailed);
	CHECK_EQ(parse_theme("own:Neon").own_skin, std::string("Neon"));
	CHECK_EQ(parse_theme("own:Неон").own_skin, std::string("Неон"));
	for (const char *bad : {"own:../x", "own:", "own:_template", "own:a\\b"})
		CHECK(parse_theme(bad).own_skin.empty());
	for (const std::string &sk : skin_ids())
		for (bool d : {false, true}) {
			Theme r = parse_theme(theme_id(sk, d));
			CHECK_EQ(r.skin, sk);
			CHECK_EQ(r.detailed, d && skin_caps(sk).detailed);
		}
	CHECK_EQ(theme_id(parse_theme("own:Neon")), std::string("own:Neon"));
}

TEST(pick_and_normalize)
{
	CHECK_EQ(pick("b", std::initializer_list<const char *>{"a", "b"}, "z"), std::string("b"));
	CHECK_EQ(pick("c", std::initializer_list<const char *>{"a", "b"}, "z"), std::string("z"));
	CHECK_EQ(pick("", kShapes, "rect"), std::string("rect"));
	for (const char *f : kBgFits)
		CHECK_EQ(normalize_bg_fit(f), std::string(f));
	for (const char *bad : {"", "COVER", "tile ", "x;}"})
		CHECK_EQ(normalize_bg_fit(bad), std::string("cover"));
	CHECK_EQ(normalize_shape("circle"), std::string("circle"));
	CHECK_EQ(normalize_shape("Circle"), std::string("rect"));
	CHECK_EQ(normalize_palette("mint"), std::string("mint"));
	CHECK_EQ(normalize_palette("light"), std::string("blue"));
	CHECK_EQ(normalize_viz_style("fire"), std::string("fire"));
	CHECK_EQ(normalize_viz_style("rainbow"), std::string("bars"));
	CHECK_EQ(normalize_skin("retro"), std::string("retro"));
	CHECK_EQ(normalize_skin("own:Neon"), std::string("classic"));
}

TEST(ascii_lower_changes_only_ascii_letters)
{
	CHECK_EQ(ascii_lower("LocalHost:8765"), std::string("localhost:8765"));
	CHECK_EQ(ascii_lower("Неон.CSS"), std::string("Неон.css")); // UTF-8 bytes stay as they are
	CHECK_EQ(ascii_lower("@[`{"), std::string("@[`{"));
	CHECK_EQ(ascii_lower(""), std::string(""));
}

TEST(own_theme_prefix)
{
	CHECK_EQ(own_theme_id("Neon"), std::string(kOwnThemePrefix) + "Neon");
	CHECK_EQ(parse_theme(own_theme_id("Neon")).own_skin, std::string("Neon"));
}

TEST(hex)
{
	CHECK_EQ(abgr_hex(0xFFF58727), std::string("2787f5"));
	CHECK_EQ(abgr_hex(0), std::string("000000"));
}

int main()
{
	load_repo_skins();
	return run_tests();
}

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
#include "core/skins.hpp"
#include "repo-skins.hpp"
#include "test.hpp"

using namespace nowplaying;

TEST(names)
{
	CHECK(is_valid_skin_name("Neon"));
	CHECK(is_valid_skin_name("Мой скин 2"));
	for (const char *bad : {"", ".hidden", "_template", "a/b", "a\\b", "..", "a..b", "c:x", "nord+square", "a\tb"})
		CHECK(!is_valid_skin_name(bad));
	CHECK(!is_valid_skin_name(std::string(65, 'a')));
}

TEST(files)
{
	CHECK_EQ(skin_name_from_file("Neon.css"), std::string("Neon"));
	CHECK_EQ(skin_name_from_file("Neon.CSS"), std::string("Neon"));
	CHECK_EQ(skin_name_from_file("Неон.css"), std::string("Неон"));
	CHECK_EQ(skin_name_from_file("_template.css"), std::string(""));
	CHECK_EQ(skin_name_from_file(".css"), std::string(""));
	CHECK_EQ(skin_name_from_file("readme.txt"), std::string(""));
	CHECK_EQ(skin_name_from_file("a+b.css"), std::string(""));
}

TEST(meta)
{
	SkinMeta m = parse_skin_meta("/* name: Неон\n   base: nord */\n.card{}", "neon");
	CHECK_EQ(m.title, std::string("Неон"));
	CHECK_EQ(m.base, std::string("nord"));
	CHECK(!m.detailed);
	m = parse_skin_meta("/* base: retro+ */", "x");
	CHECK_EQ(m.base, std::string("retro"));
	CHECK(m.detailed);
	m = parse_skin_meta("/* base: minimal+ */", "x"); // minimal has no detailed variant
	CHECK_EQ(m.base, std::string("minimal"));
	CHECK(!m.detailed);
	m = parse_skin_meta("/* base: evil+ */", "x");
	CHECK_EQ(m.base, std::string("classic"));
	CHECK(!m.detailed);
	m = parse_skin_meta(".card{} /* name: Late */", "file");
	CHECK_EQ(m.title, std::string("file"));
	CHECK_EQ(m.base, std::string("classic"));
	m = parse_skin_meta("\xEF\xBB\xBF/* base: evil */", "x"); // BOM is not stripped here: not a header
	CHECK_EQ(m.base, std::string("classic"));
	m = parse_skin_meta("  /* Base: GLASS\n name:\n*/", "x");
	CHECK_EQ(m.base, std::string("classic")); // unknown skin names fall back
	CHECK_EQ(m.title, std::string("x"));
	for (const char *own : {"/* base: own:Neon */", "/* base: own: */", "/* base: nord\n base: own:x+ */"}) {
		m = parse_skin_meta(own, "x"); // an own skin is no base: classic (a later line wins)
		CHECK_EQ(m.base, std::string("classic"));
		CHECK(!m.detailed);
	}
	CHECK(!m.palette);
	m = parse_skin_meta("/* base: minimal\n   palette: Yes */", "x");
	CHECK(m.palette);
	CHECK_EQ(m.base, std::string("minimal"));
	for (const char *off :
	     {"/* palette: no */", "/* palette: */", "/* palette: yess */", ".a{} /* palette: yes */"})
		CHECK(!parse_skin_meta(off, "x").palette);
	m = parse_skin_meta("/* base: */", "x");
	CHECK_EQ(m.base, std::string("classic"));
	m = parse_skin_meta("/* base: nord+ */", "x");
	CHECK_EQ(m.base, std::string("nord"));
	CHECK(m.detailed);
	m = parse_skin_meta("/* base: glass", "x"); // unterminated
	CHECK_EQ(m.base, std::string("classic"));
}

TEST(clean)
{
	std::string css = "\xEF\xBB\xBF.card{}";
	CHECK(clean_skin_css(css));
	CHECK_EQ(css, std::string(".card{}"));
	std::string nul(".a{}\0", 5);
	CHECK(!clean_skin_css(nul));
	std::string empty;
	CHECK(!clean_skin_css(empty));
	std::string big(kMaxSkinBytes + 1, 'a');
	CHECK(!clean_skin_css(big));
}

TEST(builtin_header)
{
	SkinMeta m = parse_skin_meta("/* name: Minimal\n order: 20\n palette: yes\n shapes: no\n visualizer: no\n"
				     " one-line: yes\n size: 312x42 */",
				     "minimal");
	CHECK_EQ(m.order, 20);
	CHECK(m.palette && !m.shapes && !m.viz && m.one_line);
	CHECK(m.size.width == 312 && m.size.height == 42);
	m = parse_skin_meta("/* name: X */", "x"); // defaults: shapes and visualizer, no palette
	CHECK(m.order == 1000 && m.shapes && m.viz && !m.one_line && !m.palette && m.size.width == 0);
	for (const char *bad : {"/* order: -1 */", "/* order: 12a */", "/* order: 9999999 */", "/* order: */"})
		CHECK_EQ(parse_skin_meta(bad, "x").order, 1000);
	for (const char *bad : {"/* size: 10x42 */", "/* size: 312 */", "/* size: 312x */", "/* size: ax42 */"})
		CHECK_EQ(parse_skin_meta(bad, "x").size.width, 0);
	CHECK_EQ(parse_skin_meta("/* size: 300 X 50 */", "x").size.height, 50);
}

TEST(builtin_ids)
{
	for (const char *ok : {"classic", "nord", "a", "retro-2", "x_y", "0skin"})
		CHECK(is_builtin_skin_id(ok));
	for (const char *bad : {"", "Nord", "-a", "_template", "a b", "a/b", "..", "a.b", "nord+", "own:x"})
		CHECK(!is_builtin_skin_id(bad));
	CHECK(!is_builtin_skin_id(std::string(33, 'a')));
}

TEST(make_builtin)
{
	BuiltinSkin s;
	CHECK(make_builtin_skin("nord", "/* name: Vikings\n order: 30 */\n.a{}",
				"<div class=a></div>\n<!-- ring -->\n<svg></svg>", s));
	CHECK_EQ(s.title, std::string("Vikings"));
	CHECK(s.caps.detailed && !s.caps.palette && s.caps.shape && s.caps.viz);
	CHECK_EQ(s.art, std::string("<div class=a></div>\n"));
	CHECK_EQ(s.ring, std::string("\n<svg></svg>"));
	CHECK(make_builtin_skin("plain", "/* shapes: no */ .a{}", "", s));
	CHECK(!s.caps.detailed && !s.caps.shape);
	CHECK(s.size.width == shape_size("rect").width); // a strip without a size
	CHECK(!make_builtin_skin("Bad", ".a{}", "", s));
	CHECK(!make_builtin_skin("x", "", "", s));
	CHECK(!make_builtin_skin("x", ".a{} </STYLE><script>alert(1)</script>", "", s));
	CHECK(!make_builtin_skin("x", ".a{}", "<svg><script>x</script></svg>", s));
	CHECK(!make_builtin_skin("x", ".a{}", "<style>.b{}</style>", s));
	CHECK(!make_builtin_skin("x", ".a{} /* <!-- skin:art --> */", "", s));
	CHECK(!make_builtin_skin("x", ".a{}", std::string("<i>\0</i>", 8), s));
}

TEST(registry_and_compose)
{
	std::vector<BuiltinSkin> skins(2);
	CHECK(make_builtin_skin("zeta", "/* order: 5 */\n.z{}\n", "", skins[0]));
	CHECK(make_builtin_skin("alpha", "/* order: 5 */\n.a{}",
				"  <div class=\"art art-alpha\"></div>\n<!-- ring --><svg class=rim></svg>\n",
				skins[1]));
	set_builtin_skins(std::move(skins));
	auto now = builtin_skins();
	CHECK_EQ(now->size(), size_t(3)); // classic is added
	CHECK_EQ((*now)[0].id, std::string("classic"));
	CHECK_EQ((*now)[1].id, std::string("alpha")); // same order: by id
	CHECK_EQ((*now)[2].id, std::string("zeta"));
	CHECK(find_builtin_skin(*now, "zeta") && !find_builtin_skin(*now, "beta"));
	CHECK_EQ(normalize_skin("zeta"), std::string("zeta"));
	CHECK_EQ(normalize_skin("nord"), std::string("classic"));
	CHECK(parse_theme("alpha+").detailed && !parse_theme("zeta+").detailed);
	std::string page =
		"<style>core</style>\n<!-- skin:css -->\n<div>\n    <!-- skin:art -->\n<div class=ring><!-- skin:ring --></div>";
	CHECK_EQ(
		compose_overlay(page, *now),
		std::string(
			"<style>core</style>\n<style>\n/* order: 5 */\n.a{}\n/* order: 5 */\n.z{}\n</style>\n<div>\n    "
			"<div class=\"art art-alpha\"></div>\n<div class=ring><svg class=rim></svg></div>"));
	load_repo_skins();
}

TEST(page_parts)
{
	auto read = [](const std::string &name, std::string &out) {
		if (name == "missing.js")
			return false;
		out = name == "a.css"     ? ".a{}"
		      : name == "bad.css" ? "</STYLE>"
		      : name == "bad.js"  ? "x='</script>'"
					  : "f();";
		return true;
	};
	std::string page = "<style>\n<!-- page:a.css -->\n</style><script>\n<!-- page:x.js -->\n</script>";
	CHECK(include_page_parts(page, read));
	CHECK_EQ(page, std::string("<style>\n.a{}\n</style><script>\nf();\n</script>"));
	for (const char *bad :
	     {"<!-- page:missing.js -->", "<!-- page:bad.css -->", "<!-- page:bad.js -->", "<!-- page:../x.js -->",
	      "<!-- page:x.html -->", "<!-- page:.js -->", "<!-- page:x.js"}) {
		page = bad;
		CHECK(!include_page_parts(page, read));
	}
	page = "<p>no parts</p>";
	CHECK(include_page_parts(page, read));
	CHECK_EQ(page, std::string("<p>no parts</p>"));
}

TEST(repo_skins)
{
	// every folder in data/skins is a usable built-in skin; the template is a file
	std::vector<std::string> ids = load_repo_skins();
	auto now = builtin_skins();
	CHECK_EQ(now->size(), ids.size());
	CHECK_EQ(now->size(), size_t(11));
	for (const BuiltinSkin &s : *now) {
		CHECK(!s.title.empty() && s.title != s.id);
		CHECK(s.css.find("[data-skin=\"" + s.id + "\"]") != std::string::npos || s.id == "classic");
		if (s.caps.detailed) // the page shows the art of the detailed variant only through the skin's own rule
			CHECK(s.css.find("[data-detailed=\"1\"][data-skin=\"" + s.id + "\"] .art-" + s.id +
					 " { display: block; }") != std::string::npos);
		CHECK_EQ(s.caps.detailed, s.art.find("art-" + s.id) != std::string::npos);
		CHECK(s.caps.shape || s.size.width > 0);
	}
	std::string page = read_repo_page();
	CHECK(!page.empty());
	CHECK(page.find("<!-- page:") == std::string::npos);
	for (const char *mark : {"<!-- skin:css -->", "<!-- skin:art -->", "<!-- skin:ring -->"})
		CHECK(page.find(mark) != std::string::npos);
	std::string out = compose_overlay(page, *now);
	CHECK(out.find("<!-- skin:") == std::string::npos);
	CHECK(out.find("class=\"art art-nord\"") != std::string::npos);
	CHECK(out.find("class='rim'") != std::string::npos || out.find("class=\"rim\"") != std::string::npos);
}

int main()
{
	load_repo_skins();
	return run_tests();
}

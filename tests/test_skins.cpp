// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
#include "core/skins.hpp"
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
	for (const char *off : {"/* palette: no */", "/* palette: */", "/* palette: yess */", ".a{} /* palette: yes */"})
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

int main()
{
	return run_tests();
}

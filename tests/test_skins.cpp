// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
#include "core/skins.hpp"
#include "test.hpp"

using namespace vkmusic;

TEST(legacy_config_folder)
{
	CHECK_EQ(legacy_config_dir("C:/Users/a/AppData/Roaming/obs-studio/plugin_config/obs-now-playing-skins/"),
		 std::string("C:/Users/a/AppData/Roaming/obs-studio/plugin_config/obs-vk-music"));
	CHECK_EQ(legacy_config_dir("/home/a/.config/obs-studio/plugin_config/obs-now-playing-skins"),
		 std::string("/home/a/.config/obs-studio/plugin_config/obs-vk-music"));
	CHECK_EQ(legacy_config_dir("C:\\obs\\plugin_config\\new\\"), std::string("C:\\obs\\plugin_config\\obs-vk-music"));
	CHECK_EQ(legacy_config_dir("new"), std::string(""));
	CHECK_EQ(legacy_config_dir(""), std::string(""));
	CHECK_EQ(legacy_config_dir("/"), std::string(""));
}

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

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
#include "core/media-util.hpp"
#include "test.hpp"

#include <limits>

using namespace nowplaying;

TEST(app_names_from_aumid)
{
	CHECK_EQ(app_info("Spotify.exe").app, std::string("Spotify"));
	CHECK_EQ(app_info("Spotify.exe").service_name, std::string("Spotify"));
	CHECK_EQ(app_info("Chrome").app, std::string("Google Chrome"));
	CHECK_EQ(app_info("Chrome").service_name, std::string(""));
	CHECK_EQ(app_info("MSEdge").app, std::string("Microsoft Edge"));
	CHECK_EQ(app_info("308046B0AF4A39CB").app, std::string("Firefox"));
	CHECK_EQ(app_info("Yandex.Music_xyz!App").service_name, std::string("Yandex Music"));
	CHECK_EQ(app_info("Yandex.LU6Z").app, std::string("Yandex Browser"));
	CHECK_EQ(app_info("Opera.1234").app, std::string("Opera"));
	// Unknown apps keep their id; "browser" alone no longer means Yandex Browser.
	CHECK_EQ(app_info("Brave.Browser").app, std::string("Brave.Browser"));
	CHECK_EQ(app_info("").app, std::string(""));
}

TEST(url_encoding)
{
	CHECK_EQ(url_encode("sys:Chrome"), std::string("sys%3AChrome"));
	CHECK_EQ(url_encode("a b&c=d/e?#"), std::string("a%20b%26c%3Dd%2Fe%3F%23"));
	CHECK_EQ(url_encode("AZaz09-_.~"), std::string("AZaz09-_.~"));
	CHECK_EQ(url_encode("\xD0\xAF"), std::string("%D0%AF"));
}

TEST(timeline_position_is_clamped)
{
	CHECK_EQ(timeline_position(0, 200, 42, 0, true), 42.0);
	CHECK_EQ(timeline_position(0, 200, 42, 3, true), 45.0);   // playing: add the age
	CHECK_EQ(timeline_position(0, 200, 42, 3, false), 42.0);  // paused: do not
	CHECK_EQ(timeline_position(10, 210, 52, 0, false), 42.0); // relative to start
	CHECK_EQ(timeline_position(0, 200, 199, 50, true), 200.0);
	CHECK_EQ(timeline_position(0, 200, -5, 0, true), 0.0);
	CHECK_EQ(timeline_position(0, 0, 42, 0, true), 0.0); // unknown duration
	CHECK_EQ(timeline_position(0, 200, 42, -10, true), 42.0);
	CHECK_EQ(timeline_position(0, std::numeric_limits<double>::infinity(), 42, 0, true), 0.0);
}

TEST(sniffs_only_raster_images)
{
	CHECK_EQ(sniff_image_type(std::string("\x89PNG\r\n\x1a\n....", 12)), std::string("image/png"));
	CHECK_EQ(sniff_image_type("\xFF\xD8\xFF\xE0...."), std::string("image/jpeg"));
	CHECK_EQ(sniff_image_type("GIF89a...."), std::string("image/gif"));
	CHECK_EQ(sniff_image_type(std::string("RIFF\x10\x00\x00\x00WEBPVP8 ", 16)), std::string("image/webp"));
	CHECK_EQ(sniff_image_type("BM" + std::string(30, 'x')), std::string("image/bmp"));
	CHECK_EQ(sniff_image_type("<html><script>alert(1)</script>"), std::string(""));
	CHECK_EQ(sniff_image_type("<svg xmlns='http://www.w3.org/2000/svg'/>"), std::string(""));
	CHECK_EQ(sniff_image_type(""), std::string(""));
	CHECK_EQ(sniff_image_type("BM"), std::string(""));
	CHECK_EQ(sniff_image_type(std::string(kMaxCoverBytes + 1, '\xFF')), std::string(""));
}

int main()
{
	return run_tests();
}

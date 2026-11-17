#include "core/overlay-url.hpp"
#include "test.hpp"

using namespace vkmusic;

TEST(defaults)
{
	CHECK_EQ(overlay_url(OverlayOptions{}, 8765), std::string("http://127.0.0.1:8765/overlay?x=1&accent=2787f5"));
}

TEST(all_options)
{
	OverlayOptions o;
	o.hide_on_pause = false;
	o.show_progress = false;
	o.align_right = true;
	o.demo = true;
	o.accent_abgr = 0xFF5C3BFF; // ABGR of #ff3b5c
	CHECK_EQ(
		overlay_url(o, 1234),
		std::string(
			"http://127.0.0.1:1234/overlay?x=1&hideOnPause=0&progress=0&align=right&demo=1&accent=ff3b5c"));
}

TEST(alpha_is_ignored)
{
	OverlayOptions o;
	o.accent_abgr = 0x00000000;
	CHECK(overlay_url(o, 1).find("&accent=000000") != std::string::npos);
}

int main()
{
	return run_tests();
}

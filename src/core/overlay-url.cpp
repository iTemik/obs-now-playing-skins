#include "overlay-url.hpp"

#include <cstdio>

namespace vkmusic {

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
	uint32_t c = o.accent_abgr;
	char hex[8];
	snprintf(hex, sizeof(hex), "%02x%02x%02x", (unsigned)(c & 0xff), (unsigned)((c >> 8) & 0xff),
		 (unsigned)((c >> 16) & 0xff));
	url += "&accent=";
	url += hex;
	return url;
}

} // namespace vkmusic

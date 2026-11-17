#pragma once

#include <cstdint>
#include <string>

namespace vkmusic {

struct OverlayOptions {
	bool hide_on_pause = true;
	bool show_progress = true;
	bool align_right = false;
	bool demo = false;
	uint32_t accent_abgr = 0xFFF58727; // OBS color property format 0xAABBGGRR
};

// URL of the overlay page the browser source shows.
std::string overlay_url(const OverlayOptions &o, int port);

} // namespace vkmusic

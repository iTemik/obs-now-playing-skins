// SPDX-License-Identifier: GPL-2.0-or-later
// How light the scene is below an overlay source. The page cannot see the game, so the plugin
// measures it (src/scene-sampler.cpp) and the HTTP server gives the two numbers to the page
// (GET /api/scene), which picks how opaque the panes behind the text and the visualizer are.
// No libobs here: unit tested in tests/test_scene_light.cpp.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>

namespace nowplaying {

// Gray levels 0..255 of the dark and the light end of the picture (10 % and 90 % of its pixels).
struct SceneLight {
	bool known = false; // false: could not be measured (see SceneSampler)
	int dark = 0;
	int light = 0;
};

// Measures 8-bit RGBA (or BGRA) pixels, rows `linesize` bytes apart. Large pictures are sampled on
// a grid of at most 64x64 points.
SceneLight measure_light(const uint8_t *pixels, uint32_t width, uint32_t height, size_t linesize, bool bgra);

// {"dark":20,"light":230}, or {"dark":null,"light":null} when not known.
std::string scene_light_json(const SceneLight &light);

// The last measurement of each overlay source, by source id (?scene= in the overlay URL).
class SceneLightRegistry {
public:
	static SceneLightRegistry &get();
	void set(int id, const SceneLight &light);
	void remove(int id);
	bool find(int id, SceneLight &light) const; // false: no such source

private:
	mutable std::mutex mutex_;
	std::map<int, SceneLight> items_;
};

} // namespace nowplaying

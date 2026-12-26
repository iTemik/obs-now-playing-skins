// SPDX-License-Identifier: GPL-2.0-or-later
#include "scene-light.hpp"

#include <algorithm>
#include <array>

namespace nowplaying {

SceneLight measure_light(const uint8_t *pixels, uint32_t width, uint32_t height, size_t linesize, bool bgra)
{
	SceneLight result;
	if (!pixels || !width || !height)
		return result;
	constexpr uint32_t kGrid = 64;
	const uint32_t columns = std::min(width, kGrid), rows = std::min(height, kGrid);
	std::array<uint32_t, 256> histogram = {};
	for (uint32_t y = 0; y < rows; y++) {
		// the middle of each grid cell
		const uint8_t *row = pixels + (size_t)((y * 2 + 1) * (uint64_t)height / (rows * 2)) * linesize;
		for (uint32_t x = 0; x < columns; x++) {
			const uint8_t *p = row + (size_t)((x * 2 + 1) * (uint64_t)width / (columns * 2)) * 4;
			const uint32_t r = p[bgra ? 2 : 0], g = p[1], b = p[bgra ? 0 : 2];
			histogram[(r * 54 + g * 183 + b * 19) >> 8]++; // Rec. 709 weights, sum 256
		}
	}
	// the gray level that `percent` of the points do not exceed
	const uint32_t total = columns * rows;
	auto level = [&](uint32_t percent) {
		uint32_t seen = 0;
		for (int i = 0; i < 256; i++) {
			seen += histogram[i];
			if (seen * 100 >= total * percent)
				return i;
		}
		return 255;
	};
	result.known = true;
	result.dark = level(10);
	result.light = level(90);
	return result;
}

std::string scene_light_json(const SceneLight &light)
{
	if (!light.known)
		return "{\"dark\":null,\"light\":null}";
	return "{\"dark\":" + std::to_string(light.dark) + ",\"light\":" + std::to_string(light.light) + "}";
}

SceneLightRegistry &SceneLightRegistry::get()
{
	static SceneLightRegistry registry;
	return registry;
}

void SceneLightRegistry::set(int id, const SceneLight &light)
{
	std::lock_guard<std::mutex> lock(mutex_);
	items_[id] = light;
}

void SceneLightRegistry::remove(int id)
{
	std::lock_guard<std::mutex> lock(mutex_);
	items_.erase(id);
}

bool SceneLightRegistry::find(int id, SceneLight &light) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	auto it = items_.find(id);
	if (it == items_.end())
		return false;
	light = it->second;
	return true;
}

} // namespace nowplaying

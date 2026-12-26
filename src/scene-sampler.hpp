// SPDX-License-Identifier: GPL-2.0-or-later
// Measures how light the scene is below an overlay source, twice a second, for SceneLightRegistry.
#pragma once

#include <cstdint>

#include <obs-module.h>

namespace nowplaying {

class SceneSampler {
public:
	SceneSampler() = default;
	SceneSampler(const SceneSampler &) = delete;
	SceneSampler &operator=(const SceneSampler &) = delete;
	~SceneSampler();

	// Call from video_render before the source draws itself (graphics thread): the render target
	// then holds only what is below it. `width` and `height` are the size of the source.
	void sample(int source_id, uint32_t width, uint32_t height);

private:
	void read_staged(int source_id);
	bool stage(uint32_t width, uint32_t height);

	gs_texture_t *copy_ = nullptr; // the part of the render target below the source
	gs_stagesurf_t *staged_ = nullptr;
	bool pending_ = false;      // staged_ holds a picture that was not read yet
	uint64_t last_try_ns_ = 0;  // last picture taken
	uint64_t last_good_ns_ = 0; // last time a picture could be taken
};

} // namespace nowplaying

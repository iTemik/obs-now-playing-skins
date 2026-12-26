// SPDX-License-Identifier: GPL-2.0-or-later
#include "scene-sampler.hpp"

#include "core/scene-light.hpp"

#include <graphics/matrix4.h>
#include <util/platform.h>

#include <algorithm>
#include <cmath>

namespace nowplaying {

constexpr uint64_t kIntervalNs = 500'000'000;
// Not measured for this long: the page is told that the light is not known.
constexpr uint64_t kForgetNs = 3'000'000'000;

SceneSampler::~SceneSampler()
{
	obs_enter_graphics();
	gs_stagesurface_destroy(staged_);
	gs_texture_destroy(copy_);
	obs_leave_graphics();
}

// The picture staged half a second ago: the GPU is done with it, so mapping it does not wait.
void SceneSampler::read_staged(int source_id)
{
	pending_ = false;
	uint8_t *data = nullptr;
	uint32_t linesize = 0;
	if (!gs_stagesurface_map(staged_, &data, &linesize))
		return;
	const gs_color_format format = gs_stagesurface_get_color_format(staged_);
	const SceneLight light = measure_light(data, gs_stagesurface_get_width(staged_),
					       gs_stagesurface_get_height(staged_), linesize,
					       format != GS_RGBA && format != GS_RGBA_UNORM);
	gs_stagesurface_unmap(staged_);
	SceneLightRegistry::get().set(source_id, light);
}

// Copies the pixels below the source. False when they are not in the render target: with a crop, a
// filter or a scale filter OBS draws the source into a texture of its own first, and a preview
// window or an HDR canvas has another size or format.
bool SceneSampler::stage(uint32_t width, uint32_t height)
{
	gs_texture_t *target = gs_get_render_target();
	obs_video_info video = {};
	if (!target || !obs_get_video_info(&video))
		return false;
	const uint32_t target_width = gs_texture_get_width(target), target_height = gs_texture_get_height(target);
	if (target_width != video.base_width || target_height != video.base_height)
		return false;
	const gs_color_format format = gs_texture_get_color_format(target);
	if (format != GS_RGBA && format != GS_RGBA_UNORM && format != GS_BGRA && format != GS_BGRA_UNORM &&
	    format != GS_BGRX && format != GS_BGRX_UNORM)
		return false;

	// the box around the source on the canvas (it can be scaled, turned or flipped)
	matrix4 m;
	gs_matrix_get(&m);
	const float ax = m.x.x * (float)width, ay = m.x.y * (float)width;
	const float bx = m.y.x * (float)height, by = m.y.y * (float)height;
	const float left = m.t.x + std::min({0.0f, ax, bx, ax + bx}), right = m.t.x + std::max({0.0f, ax, bx, ax + bx});
	const float top = m.t.y + std::min({0.0f, ay, by, ay + by}), bottom = m.t.y + std::max({0.0f, ay, by, ay + by});
	const auto inside = [](float v, uint32_t limit) {
		return (uint32_t)std::lround(std::clamp(v, 0.0f, (float)limit));
	};
	const uint32_t x = inside(left, target_width), y = inside(top, target_height);
	const uint32_t w = inside(right, target_width) - x, h = inside(bottom, target_height) - y;
	if (w < 8 || h < 8)
		return false; // outside the canvas

	if (!copy_ || gs_texture_get_width(copy_) != w || gs_texture_get_height(copy_) != h ||
	    gs_texture_get_color_format(copy_) != format) {
		gs_stagesurface_destroy(staged_);
		gs_texture_destroy(copy_);
		copy_ = gs_texture_create(w, h, format, 1, nullptr, 0);
		staged_ = gs_stagesurface_create(w, h, format);
	}
	if (!copy_ || !staged_)
		return false;
	gs_copy_texture_region(copy_, 0, 0, target, x, y, w, h);
	gs_stage_texture(staged_, copy_);
	return true;
}

void SceneSampler::sample(int source_id, uint32_t width, uint32_t height)
{
	const uint64_t now = os_gettime_ns();
	if (now - last_try_ns_ < kIntervalNs)
		return;
	if (pending_)
		read_staged(source_id);
	// The source can be drawn several times per frame, also into windows that cannot be measured:
	// those do not use up the turn.
	if (stage(width, height)) {
		pending_ = true;
		last_try_ns_ = last_good_ns_ = now;
	} else if (now - last_good_ns_ > kForgetNs) {
		SceneLightRegistry::get().set(source_id, SceneLight{});
		last_try_ns_ = now;
	}
}

} // namespace nowplaying

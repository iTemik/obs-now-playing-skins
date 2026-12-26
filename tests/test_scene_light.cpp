// SPDX-License-Identifier: GPL-2.0-or-later
// Light of the scene below a source (src/core/scene-light.cpp) and its /api/scene route.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#endif
#include <httplib.h>

#include "core/http-server.hpp"
#include "core/scene-light.hpp"
#include "core/state.hpp"
#include "test.hpp"

#include <vector>

using namespace nowplaying;

namespace {

struct Picture {
	uint32_t width, height;
	size_t linesize;
	std::vector<uint8_t> bytes;
	Picture(uint32_t w, uint32_t h, size_t padding = 0)
		: width(w),
		  height(h),
		  linesize((size_t)w * 4 + padding),
		  bytes(linesize * h, 255) // the padding is white: it must not be read
	{
	}
	void fill(uint32_t x0, uint32_t x1, uint8_t c0, uint8_t c1, uint8_t c2)
	{
		for (uint32_t y = 0; y < height; y++)
			for (uint32_t x = x0; x < x1; x++) {
				uint8_t *p = &bytes[y * linesize + (size_t)x * 4];
				p[0] = c0, p[1] = c1, p[2] = c2;
			}
	}
	SceneLight measure(bool bgra = false) const
	{
		return measure_light(bytes.data(), width, height, linesize, bgra);
	}
};

} // namespace

TEST(measures_the_dark_and_the_light_end)
{
	Picture flat(480, 170, 64);
	flat.fill(0, 480, 20, 20, 20);
	CHECK(flat.measure().known);
	CHECK_EQ(flat.measure().dark, 20);
	CHECK_EQ(flat.measure().light, 20);

	Picture halves(480, 170);
	halves.fill(0, 240, 20, 20, 20);
	halves.fill(240, 480, 230, 230, 230);
	CHECK_EQ(halves.measure().dark, 20);
	CHECK_EQ(halves.measure().light, 230);

	// a few odd pixels do not count
	Picture spot(100, 20);
	spot.fill(0, 100, 40, 40, 40);
	spot.fill(0, 4, 255, 255, 255);
	CHECK_EQ(spot.measure().light, 40);
}

TEST(knows_the_channel_order)
{
	Picture p(16, 16);
	p.fill(0, 16, 255, 0, 0); // red in RGBA, blue in BGRA
	CHECK_EQ(p.measure(false).light, 53);
	CHECK_EQ(p.measure(true).light, 18);
}

TEST(small_and_empty_pictures)
{
	Picture one(1, 1);
	one.fill(0, 1, 90, 90, 90);
	CHECK_EQ(one.measure().dark, 90);
	CHECK(!measure_light(nullptr, 10, 10, 40, false).known);
	CHECK(!measure_light(one.bytes.data(), 0, 1, 4, false).known);
}

TEST(serves_the_light_of_a_source)
{
	State state;
	HttpServer server(state, nullptr);
	CHECK(server.start(0));
	httplib::Client cli("127.0.0.1", server.port());
	httplib::Headers h{{"Host", "127.0.0.1:" + std::to_string(server.port())}};
	SceneLightRegistry::get().set(5, SceneLight{});
	for (const char *bad : {"/api/scene", "/api/scene?id=6", "/api/scene?id=abc", "/api/scene?id=1234567890"}) {
		auto r = cli.Get(bad, h);
		CHECK(r && r->status == 404);
	}
	auto r = cli.Get("/api/scene?id=5", h);
	CHECK(r && r->status == 200 && r->body == "{\"dark\":null,\"light\":null}");
	SceneLightRegistry::get().set(5, SceneLight{true, 20, 230});
	r = cli.Get("/api/scene?id=5", h);
	CHECK(r && r->body == "{\"dark\":20,\"light\":230}");
	CHECK(r && r->get_header_value("Access-Control-Allow-Origin").empty());
	h.emplace("Sec-Fetch-Site", "cross-site");
	r = cli.Get("/api/scene?id=5", h);
	CHECK(r && r->status == 403);
	SceneLightRegistry::get().remove(5);
	server.stop();
}

int main()
{
	return run_tests();
}

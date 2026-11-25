// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Speed and memory of the hot paths: what runs on every audio block, every overlay frame and every
// state poll. Budgets are about 10x what an optimized build needs on an ordinary PC, so a test fails
// only on a real slowdown (an extra copy per sample, a lock held too long), not on a busy machine.
// Debug and sanitizer builds get kSlow times more. Each test prints what it measured.
// Memory: test.hpp fails any test that leaks; the *_memory_is_flat tests also check that a long
// run keeps no more heap blocks than a short one (no buffer grows with time).
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#endif
#include <httplib.h>

#include "core/audio-viz.hpp"
#include "core/http-server.hpp"
#include "core/json.hpp"
#include "core/state.hpp"
#include "test.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

using namespace nowplaying;

namespace {

#ifdef NOWPLAYING_SLOW_BUILD
constexpr double kSlow = 20;
#else
constexpr double kSlow = 1;
#endif

// Average microseconds per call of fn() over n calls (after a few warm-up calls).
template<class F> double us_per_call(int n, F &&fn)
{
	for (int i = 0; i < 3; i++)
		fn();
	auto t0 = std::chrono::steady_clock::now();
	for (int i = 0; i < n; i++)
		fn();
	auto t1 = std::chrono::steady_clock::now();
	return std::chrono::duration<double, std::micro>(t1 - t0).count() / n;
}

void check_budget(const char *what, double us, double budget_us)
{
	double limit = budget_us * kSlow;
	printf("     %-34s %9.2f us (limit %.0f us)\n", what, us, limit);
	if (!(us <= limit))
		t::fail(__FILE__, __LINE__, std::string(what) + " is too slow");
}

// One OBS audio block: 480 stereo frames at 48 kHz (10 ms of sound).
struct Block {
	std::vector<float> l = std::vector<float>(480), r = std::vector<float>(480);
	const float *planes[2];
	Block()
	{
		for (size_t i = 0; i < l.size(); i++)
			l[i] = r[i] = (float)(0.5 * std::sin(2 * 3.14159265358979 * 440.0 * (double)i / 48000.0));
		planes[0] = l.data();
		planes[1] = r.data();
	}
	void push(AudioAnalyzer &a, uint64_t now) const { a.push(planes, 2, l.size(), 48000, false, now); }
};

TrackInfo track(int i)
{
	TrackInfo t;
	t.title = "Song number " + std::to_string(i) + " with a long enough title";
	t.artist = "Artist \"" + std::to_string(i) + "\"";
	t.album = "Album";
	t.status = i == 0 ? "playing" : "paused";
	t.app = "App";
	t.position = 12.5;
	t.duration = 215;
	return t;
}

} // namespace

// Runs in OBS's audio thread for every block: must be far below the block's 10 ms.
TEST(audio_push_is_fast)
{
	AudioAnalyzer a;
	Block b;
	uint64_t now = viz_now_ms();
	check_budget("push (480 stereo frames)", us_per_call(20000, [&] { b.push(a, now); }), 50);
}

// Runs for every overlay that shows the visualizer, about 50 times a second.
TEST(audio_analyze_is_fast)
{
	AudioAnalyzer a;
	Block b;
	uint64_t now = viz_now_ms();
	for (int i = 0; i < 10; i++)
		b.push(a, now);
	VizFrame f;
	check_budget("analyze (2048-point FFT, 64 bands)", us_per_call(500, [&] { f = a.analyze(now); }), 2000);
	CHECK(f.active);
	check_budget("frame_json with wave", us_per_call(20000, [&] { (void)AudioAnalyzer::frame_json(f, true); }),
		     50);
}

// The overlay polls the state about 4 times a second; the dock and the media poller use it too.
TEST(state_is_fast)
{
	State s;
	for (int i = 0; i < 20; i++)
		s.set_track("sys:App" + std::to_string(i), track(i));
	check_budget("state_json (20 players)", us_per_call(20000, [&] { (void)s.state_json(); }), 100);
	TrackInfo t = track(0);
	check_budget("set_track (same player)", us_per_call(20000, [&] { s.set_track("sys:App0", t); }), 50);
	check_budget("json_quote (60 chars)",
		     us_per_call(50000, [&] { (void)json_quote("A \"quoted\" title </script> with \\ and \n"); }), 10);
}

// A whole request through the real server on 127.0.0.1 (keep-alive client, like the browser source).
TEST(http_state_request_is_fast)
{
	State s;
	s.set_track("sys:App", track(0));
	HttpServer srv(s, nullptr);
	CHECK(srv.start(0));
	{
		httplib::Client cli("127.0.0.1", srv.port());
		cli.set_keep_alive(true);
		httplib::Headers h{{"Host", "127.0.0.1:" + std::to_string(srv.port())}};
		int ok = 0;
		double us = us_per_call(300, [&] {
			auto r = cli.Get("/api/state", h);
			ok += r && r->status == 200;
		});
		CHECK_EQ(ok, 303);
		check_budget("GET /api/state", us, 5000);
	}
	srv.stop();
}

// Hours of sound: the analyzer keeps a fixed ring buffer, so memory does not grow with time.
TEST(audio_memory_is_flat)
{
	AudioAnalyzer a;
	Block b;
	uint64_t now = viz_now_ms();
	auto run = [&](int blocks) {
		for (int i = 0; i < blocks; i++) {
			b.push(a, now);
			if (i % 10 == 0)
				(void)a.analyze(now);
		}
	};
	run(100);
	long long short_run = alloc_count::live();
	run(20000); // about 3 minutes of sound
	long long long_run = alloc_count::live();
	printf("     live heap blocks: %lld after 100 blocks, %lld after 20100\n", short_run, long_run);
	CHECK_EQ(long_run, short_run);
}

// Tracks change, players come and go, covers are replaced: the state keeps only what is current.
TEST(state_memory_is_flat)
{
	State s;
	const std::string png = std::string("\x89PNG\r\n\x1a\n", 8) + std::string(20000, 'x');
	auto run = [&](int n) {
		for (int i = 0; i < n; i++) {
			std::string id = "sys:App" + std::to_string(i % 3);
			s.set_track(id, track(i));
			s.set_cover(id, png);
			(void)s.state_json();
			if (i % 7 == 0)
				s.remove_player("sys:App2");
		}
		s.remove_player("sys:App2"); // end both runs with the same players
	};
	run(100);
	long long short_run = alloc_count::live();
	run(10000);
	long long long_run = alloc_count::live();
	printf("     live heap blocks: %lld after 100 updates, %lld after 10100\n", short_run, long_run);
	CHECK(long_run <= short_run);
}

// Overlays reconnect (scene switches, OBS restarts the browser): each closed stream frees its memory.
TEST(audio_streams_do_not_pile_up)
{
	State s;
	HttpServer srv(s, nullptr);
	CHECK(srv.start(0));
	auto a = std::make_shared<AudioAnalyzer>();
	AudioRegistry::get().set(7, a);
	httplib::Headers h{{"Host", "127.0.0.1:" + std::to_string(srv.port())}};
	auto stream = [&] {
		httplib::Client cli("127.0.0.1", srv.port());
		cli.set_read_timeout(2);
		size_t got = 0;
		cli.Get("/api/audio?id=7&wave=1", h, [&](const char *, size_t len) {
			got += len;
			return got < 600; // a few events, then the client hangs up
		});
		return got;
	};
	// The server notices a closed stream on its next write (every 20 ms).
	auto settled = [&](long long target) {
		long long live = alloc_count::live();
		for (int i = 0; i < 50 && live > target; i++) {
			std::this_thread::sleep_for(std::chrono::milliseconds(20));
			live = alloc_count::live();
		}
		return live;
	};
	// Warm-up: each of the server's worker threads keeps a little memory after its first request.
	for (int i = 0; i < 20; i++)
		CHECK(stream() >= 600);
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
	long long after_one = alloc_count::live();
	for (int i = 0; i < 20; i++)
		stream();
	long long after_more = settled(after_one);
	printf("     live heap blocks: %lld after 20 streams, %lld after 40\n", after_one, after_more);
	CHECK(after_more <= after_one);
	AudioRegistry::get().remove(7);
	srv.stop();
}

int main()
{
	return run_tests();
}

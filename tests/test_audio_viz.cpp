// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Audio visualizer analysis (src/core/audio-viz.cpp) and its /api/audio event stream.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#endif
#include <httplib.h>

#include "core/audio-viz.hpp"
#include "core/http-server.hpp"
#include "core/state.hpp"
#include "test.hpp"

#include <algorithm>
#include <chrono>
#include <complex>
#include <iterator>
#include <cmath>
#include <thread>
#include <vector>

using namespace nowplaying;

namespace {

// Pushes `ms` milliseconds of a stereo sine (amplitude `amp`) in 480-frame blocks.
void push_sine(AudioAnalyzer &a, double hz, double amp, int ms, uint64_t now, bool muted = false)
{
	const uint32_t rate = 48000;
	std::vector<float> l(480), r(480);
	static double phase = 0;
	for (int block = 0; block < ms / 10; block++) {
		for (size_t i = 0; i < l.size(); i++) {
			l[i] = r[i] = (float)(amp * std::sin(phase));
			phase += 2 * 3.14159265358979 * hz / rate;
		}
		const float *planes[2] = {l.data(), r.data()};
		a.push(planes, 2, l.size(), rate, muted, now);
	}
}

int loudest_band(const VizFrame &f)
{
	int best = 0;
	for (int b = 1; b < kVizBands; b++)
		if (f.bands[b] > f.bands[best])
			best = b;
	return best;
}

// Band index whose range holds `hz` (same spacing as the analyzer: 40 Hz .. 16 kHz, log).
int band_of(double hz)
{
	return (int)(std::log(hz / 40.0) / std::log(16000.0 / 40.0) * kVizBands);
}

} // namespace

TEST(viz_style_names)
{
	CHECK_EQ(normalize_viz_style("bars"), std::string("bars"));
	CHECK_EQ(normalize_viz_style("fire"), std::string("fire"));
	CHECK_EQ(normalize_viz_style("line"), std::string("line"));
	CHECK_EQ(normalize_viz_style("mirror"), std::string("mirror"));
	CHECK_EQ(normalize_viz_style("led"), std::string("led"));
	CHECK_EQ(normalize_viz_style("wave"), std::string("bars")); // removed in 0.21.0
	CHECK_EQ(normalize_viz_style("<script>"), std::string("bars"));
	CHECK_EQ(normalize_viz_style(""), std::string("bars"));
}

TEST(no_audio_is_inactive)
{
	AudioAnalyzer a;
	VizFrame f = a.analyze(1000);
	CHECK(!f.active);
	CHECK_EQ((int)f.bands[10], 0);
	CHECK_EQ(AudioAnalyzer::frame_json(f, false).substr(0, 7), std::string("{\"a\":0,"));
}

TEST(sine_peaks_in_its_band)
{
	for (double hz : {100.0, 1000.0, 5000.0}) {
		AudioAnalyzer a;
		push_sine(a, hz, 0.5, 100, 1000);
		VizFrame f = a.analyze(1010);
		CHECK(f.active);
		int b = loudest_band(f);
		CHECK(std::abs(b - band_of(hz)) <= 1);
		CHECK(f.bands[b] > 200);
		// far away from the tone the spectrum is low
		int far_band = band_of(hz) > 32 ? 2 : 60;
		CHECK(f.bands[far_band] < 60);
	}
}

TEST(quiet_and_muted_audio)
{
	AudioAnalyzer loud, quiet, muted;
	push_sine(loud, 1000, 0.5, 100, 1000);
	push_sine(quiet, 1000, 0.01, 100, 1000);
	push_sine(muted, 1000, 0.5, 100, 1000, true);
	int b = band_of(1000);
	CHECK(loud.analyze(1000).bands[b] > quiet.analyze(1000).bands[b]);
	VizFrame m = muted.analyze(1000);
	CHECK(m.active); // the source still sends audio, it is just muted
	CHECK_EQ((int)m.bands[b], 0);
	CHECK_EQ((int)m.wave[5], 128);
}

TEST(stale_audio_becomes_inactive)
{
	AudioAnalyzer a;
	push_sine(a, 440, 0.5, 100, 1000);
	CHECK(a.analyze(1000 + AudioAnalyzer::kStaleMs).active);
	CHECK(!a.analyze(1001 + AudioAnalyzer::kStaleMs).active);
}

TEST(waveform_starts_at_rising_zero_crossing)
{
	AudioAnalyzer a;
	push_sine(a, 200, 0.8, 100, 1000);
	VizFrame f = a.analyze(1000);
	CHECK(std::abs((int)f.wave[0] - 128) < 20);
	CHECK(f.wave[3] > f.wave[0]); // rising
	int lo = 255, hi = 0;
	for (uint8_t v : f.wave) {
		lo = std::min(lo, (int)v);
		hi = std::max(hi, (int)v);
	}
	CHECK(hi > 200 && lo < 55);
}

TEST(nan_samples_are_ignored)
{
	AudioAnalyzer a;
	std::vector<float> bad(480, NAN);
	const float *planes[1] = {bad.data()};
	a.push(planes, 1, bad.size(), 48000, false, 1000);
	VizFrame f = a.analyze(1000);
	CHECK(f.active);
	CHECK_EQ((int)f.bands[20], 0);
}

namespace {

// The analysis written the plain way (as before 0.30.0: twiddles by recurrence, std::abs, the band
// limits worked out on every call), to check the cached tables against.
void reference_bands(const std::vector<float> &samples, uint32_t rate, double out[kVizBands])
{
	const size_t n = AudioAnalyzer::kFftSize, half = n / 2;
	const double pi = 3.14159265358979323846;
	std::vector<std::complex<float>> a(n);
	for (size_t i = 0; i < n; i++)
		a[i] = {samples[i] * (float)(0.5 - 0.5 * std::cos(2 * pi * (double)i / (double)(n - 1))), 0.0f};
	for (size_t i = 1, j = 0; i < n; i++) {
		size_t bit = n >> 1;
		for (; j & bit; bit >>= 1)
			j ^= bit;
		j ^= bit;
		if (i < j)
			std::swap(a[i], a[j]);
	}
	for (size_t len = 2; len <= n; len <<= 1) {
		const double ang = -2 * pi / (double)len;
		const std::complex<float> wl((float)std::cos(ang), (float)std::sin(ang));
		for (size_t i = 0; i < n; i += len) {
			std::complex<float> w(1, 0);
			for (size_t k = 0; k < len / 2; k++) {
				std::complex<float> u = a[i + k], v = a[i + k + len / 2] * w;
				a[i + k] = u + v;
				a[i + k + len / 2] = u - v;
				w *= wl;
			}
		}
	}
	std::vector<double> mag(half);
	for (size_t i = 0; i < half; i++)
		mag[i] = 4.0 * std::abs(a[i]) / (double)n;
	const double bin_hz = (double)rate / (double)n, top = std::min(16000.0, rate / 2.0 - bin_hz);
	for (int b = 0; b < kVizBands; b++) {
		double lo = 40 * std::pow(top / 40, (double)b / kVizBands);
		double hi = 40 * std::pow(top / 40, (double)(b + 1) / kVizBands);
		double center = std::sqrt(lo * hi), m = 0;
		size_t ilo = (size_t)std::ceil(lo / bin_hz), ihi = std::min(half - 1, (size_t)std::floor(hi / bin_hz));
		if (ihi > ilo) {
			for (size_t i = ilo; i <= ihi; i++)
				m = std::max(m, mag[i]);
		} else {
			double x = center / bin_hz;
			size_t i = (size_t)x;
			m = i + 1 >= half ? mag[half - 1]
					  : mag[i] * (1 - (x - (double)i)) + mag[i + 1] * (x - (double)i);
		}
		double db = 20 * std::log10(m + 1e-9) + 3 * std::log2(center / 1000.0);
		out[b] = std::clamp((db + 66) / 60, 0.0, 1.0) * 255.0;
	}
}

// One analyzer-sized block of music-like test sound: a few tones and some noise.
std::vector<float> test_sound(uint32_t rate, uint32_t seed)
{
	std::vector<float> s(AudioAnalyzer::kFftSize);
	uint32_t x = seed;
	for (size_t i = 0; i < s.size(); i++) {
		x = x * 1664525u + 1013904223u;
		double t = (double)i / rate, noise = ((double)(x >> 8) / (1 << 24) - 0.5) * 0.05;
		s[i] = (float)(0.4 * std::sin(2 * 3.14159265358979 * 55 * t) +
			       0.2 * std::sin(2 * 3.14159265358979 * 880 * t) +
			       0.05 * std::sin(2 * 3.14159265358979 * 7000 * t) + noise);
	}
	return s;
}

} // namespace

TEST(analysis_matches_the_plain_reference)
{
	AudioAnalyzer a; // one analyzer: its band table is rebuilt when the rate changes
	uint64_t now = 1000;
	for (uint32_t rate : {48000u, 44100u, 96000u, 48000u}) {
		std::vector<float> s = test_sound(rate, rate);
		const float *planes[1] = {s.data()};
		a.push(planes, 1, s.size(), rate, false, now);
		VizFrame f = a.analyze(now);
		double want[kVizBands];
		reference_bands(s, rate, want);
		for (int b = 0; b < kVizBands; b++)
			CHECK(std::abs((double)f.bands[b] - want[b]) <= 1.0); // rounding of a value a hair apart
		// the same input gives the same output, also from a new analyzer
		VizFrame again = a.analyze(now);
		AudioAnalyzer fresh;
		fresh.push(planes, 1, s.size(), rate, false, now);
		VizFrame other = fresh.analyze(now);
		CHECK(std::equal(std::begin(f.bands), std::end(f.bands), std::begin(again.bands)));
		CHECK(std::equal(std::begin(f.wave), std::end(f.wave), std::begin(again.wave)));
		CHECK(std::equal(std::begin(f.bands), std::end(f.bands), std::begin(other.bands)));
		now += 10;
	}
}

TEST(analyze_from_several_threads)
{
	AudioAnalyzer a;
	std::vector<float> s = test_sound(48000, 7);
	const float *planes[1] = {s.data()};
	a.push(planes, 1, s.size(), 48000, false, 1000);
	const VizFrame want = a.analyze(1000);
	std::vector<std::thread> threads;
	std::vector<int> bad(4, 0);
	for (size_t t = 0; t < bad.size(); t++)
		threads.emplace_back([&, t] {
			for (int i = 0; i < 50; i++) {
				VizFrame f = a.analyze(1000);
				if (!std::equal(std::begin(f.bands), std::end(f.bands), std::begin(want.bands)) ||
				    !std::equal(std::begin(f.wave), std::end(f.wave), std::begin(want.wave)))
					bad[t]++;
			}
		});
	for (std::thread &th : threads)
		th.join();
	for (int b : bad)
		CHECK_EQ(b, 0);
}

TEST(frame_json_format)
{
	VizFrame f;
	f.active = true;
	f.bands[0] = 0xab;
	f.wave[0] = 0x80;
	std::string j = AudioAnalyzer::frame_json(f, true);
	CHECK_EQ(j.substr(0, 14), std::string("{\"a\":1,\"b\":\"ab"));
	CHECK_EQ(j.size(), std::string("{\"a\":1,\"b\":\"\",\"w\":\"\"}").size() + 2 * (kVizBands + kVizWavePoints));
	CHECK(AudioAnalyzer::frame_json(f, false).find("\"w\"") == std::string::npos);
}

TEST(registry_set_find_remove)
{
	auto a = std::make_shared<AudioAnalyzer>();
	AudioRegistry::get().set(77, a);
	CHECK(AudioRegistry::get().find(77) == a);
	CHECK(AudioRegistry::get().contains(77, a));
	CHECK(!AudioRegistry::get().contains(78, a));
	CHECK(!AudioRegistry::get().contains(77, std::make_shared<AudioAnalyzer>()));
	AudioRegistry::get().remove(77);
	CHECK(!AudioRegistry::get().find(77));
	CHECK(!AudioRegistry::get().contains(77, a));
}

TEST(audio_stream_over_http)
{
	State state;
	HttpServer server(state, nullptr);
	CHECK(server.start(0));
	std::string host = "127.0.0.1:" + std::to_string(server.port());
	httplib::Client cli("127.0.0.1", server.port());
	cli.set_read_timeout(2);
	httplib::Headers h{{"Host", host}};

	for (const char *bad : {"/api/audio", "/api/audio?id=5", "/api/audio?id=abc", "/api/audio?id=1234567890"}) {
		auto r = cli.Get(bad, h);
		CHECK(r && r->status == 404);
	}

	auto a = std::make_shared<AudioAnalyzer>();
	AudioRegistry::get().set(5, a);
	auto x = cli.Get("/api/audio?id=5", httplib::Headers{{"Host", host}, {"Sec-Fetch-Site", "cross-site"}});
	CHECK(x && x->status == 403);

	// Read a few events, then stop reading (the client closes the connection).
	std::string body;
	int status = 0;
	std::string type;
	auto r = cli.Get(
		"/api/audio?id=5&wave=1", h,
		[&](const httplib::Response &resp) {
			status = resp.status;
			type = resp.get_header_value("Content-Type");
			return true;
		},
		[&](const char *data, size_t len) {
			body.append(data, len);
			return body.size() < 1500;
		});
	CHECK_EQ(status, 200);
	CHECK_EQ(type, std::string("text/event-stream"));
	CHECK_EQ(body.substr(0, 13), std::string("data: {\"a\":0,"));
	CHECK(body.find("\"w\":\"") != std::string::npos);
	CHECK(body.find("\n\n") != std::string::npos);

	// Turning the visualizer off ends the stream.
	std::thread off([] {
		std::this_thread::sleep_for(std::chrono::milliseconds(150));
		AudioRegistry::get().remove(5);
	});
	size_t got = 0;
	auto r2 = cli.Get("/api/audio?id=5", h, [&](const char *, size_t len) {
		got += len;
		return true;
	});
	off.join();
	CHECK(r2);
	CHECK(got > 0);
	server.stop();
}

int main()
{
	return run_tests();
}

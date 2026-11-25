// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Audio visualizer data: the plugin taps an OBS audio source (Desktop Audio by default), this
// analyzer keeps the last samples and turns them into spectrum bands and a short waveform, and the
// HTTP server streams them to the overlay page (GET /api/audio, server-sent events).
// The browser source cannot hear the sound itself, so the analysis is done here, in the plugin.
// No libobs here: unit tested in tests/test_audio_viz.cpp.
#pragma once

#include <complex>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace nowplaying {

// Visualizer styles (?viz=): spectrum bars, mirrored bars, LED matrix, waveform line, fire.
constexpr const char *kVizStyles[] = {"bars", "mirror", "led", "line", "fire"};
// Milliseconds of std::chrono::steady_clock: the one clock for push() and analyze().
uint64_t viz_now_ms();

// Returns `style` if it is one of kVizStyles, otherwise "bars".
std::string normalize_viz_style(const std::string &style);

constexpr int kVizBands = 64;      // log-spaced spectrum bands, 40 Hz .. 16 kHz
constexpr int kVizWavePoints = 128; // waveform points (about 10 ms of sound)

struct VizFrame {
	bool active = false; // false: no sound came for a while (source muted, removed or silent)
	uint8_t bands[kVizBands] = {};        // 0..255, about -66..-6 dB
	uint8_t wave[kVizWavePoints] = {};    // 128 = zero, 0..255 = -1..+1
};

class AudioAnalyzer {
public:
	static constexpr size_t kFftSize = 2048;
	// No samples for this long: the frame is inactive.
	static constexpr uint64_t kStaleMs = 300;

	AudioAnalyzer();

	// Planar float audio as OBS gives it to capture callbacks. Channels are mixed to mono;
	// a muted source counts as silence. `now_ms` is any monotonic clock.
	void push(const float *const *planes, size_t channels, size_t frames, uint32_t sample_rate, bool muted,
		  uint64_t now_ms);
	VizFrame analyze(uint64_t now_ms) const;

	// One server-sent event payload: {"a":1,"b":"<hex bands>","w":"<hex wave>"} ("w" only if asked).
	static std::string frame_json(const VizFrame &f, bool with_wave);

private:
	// Per-band part of the analysis that depends only on the sample rate.
	struct Band {
		size_t lo = 0, hi = 0; // bins of a wide band: the loudest one is taken
		bool wide = false;
		size_t i0 = 0, i1 = 0; // narrow band: interpolated between these bins at its center
		double t = 0;
		double tilt = 0; // dB added for the band's center frequency
	};
	void build_bands(uint32_t rate) const;
	void fft() const;

	mutable std::mutex mutex_; // guards the samples below: push (audio thread) and analyze
	std::vector<float> ring_;  // last kFftSize mono samples, ring_[pos_] is the oldest
	size_t pos_ = 0;
	uint32_t rate_ = 48000;
	uint64_t last_ms_ = 0;
	bool any_ = false;
	// Constant tables.
	std::vector<float> window_;                 // Hann
	std::vector<std::complex<float>> twiddles_; // e^(-2 pi i k / kFftSize), k < kFftSize / 2
	std::vector<uint32_t> bitrev_;              // FFT input order
	// analyze() may run on several HTTP threads at once: its tables for the current sample rate
	// and its scratch buffers (no allocation per call) are guarded by work_mutex_. Taken before
	// mutex_, never the other way round; push() takes only mutex_.
	mutable std::mutex work_mutex_;
	mutable uint32_t bands_rate_ = 0; // sample rate bands_ was built for (0: not yet)
	mutable std::vector<Band> bands_;
	mutable std::vector<float> samples_;
	mutable std::vector<std::complex<float>> spectrum_;
	mutable std::vector<double> mag_;
};

// Analyzers of the overlay sources that have the visualizer on, by source id (the id is in the
// overlay URL as ?vizid=). The HTTP server looks them up here.
class AudioRegistry {
public:
	static AudioRegistry &get();
	void set(int id, std::shared_ptr<AudioAnalyzer> analyzer);
	void remove(int id);
	std::shared_ptr<AudioAnalyzer> find(int id) const;
	// Is `analyzer` still registered under `id` (the source has not turned the visualizer off)?
	// A map lookup by id, O(log n): the /api/audio streams ask this every 20 ms.
	bool contains(int id, const std::shared_ptr<AudioAnalyzer> &analyzer) const;

private:
	mutable std::mutex mutex_;
	std::map<int, std::shared_ptr<AudioAnalyzer>> items_;
};

} // namespace nowplaying

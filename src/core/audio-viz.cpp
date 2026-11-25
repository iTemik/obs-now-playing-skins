// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
#include "audio-viz.hpp"

#include "text.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace nowplaying {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kMinHz = 40, kMaxHz = 16000;
// dB range shown: a band at kDbTop or louder is full height. The +3 dB/octave tilt
// (relative to 1 kHz) evens out music, which has less energy in the high bands.
constexpr double kDbTop = -6, kDbRange = 60, kTiltPerOctave = 3;
constexpr size_t kWaveSamples = 512; // samples behind the waveform (about 10.7 ms at 48 kHz)

uint8_t to_byte(double v)
{
	return (uint8_t)std::clamp((int)std::lround(v * 255.0), 0, 255);
}

const char kHex[] = "0123456789abcdef";

void append_hex(std::string &out, const uint8_t *p, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		out += kHex[p[i] >> 4];
		out += kHex[p[i] & 15];
	}
}

} // namespace

uint64_t viz_now_ms()
{
	return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
		       std::chrono::steady_clock::now().time_since_epoch())
		.count();
}

std::string normalize_viz_style(const std::string &style)
{
	return pick(style, kVizStyles, "bars");
}

AudioAnalyzer::AudioAnalyzer()
	: ring_(kFftSize, 0.0f),
	  window_(kFftSize),
	  twiddles_(kFftSize / 2),
	  bitrev_(kFftSize),
	  bands_(kVizBands),
	  samples_(kFftSize),
	  spectrum_(kFftSize),
	  mag_(kFftSize / 2)
{
	for (size_t i = 0; i < kFftSize; i++)
		window_[i] = (float)(0.5 - 0.5 * std::cos(2 * kPi * (double)i / (double)(kFftSize - 1)));
	for (size_t k = 0; k < kFftSize / 2; k++) {
		const double ang = -2 * kPi * (double)k / (double)kFftSize;
		twiddles_[k] = {(float)std::cos(ang), (float)std::sin(ang)};
	}
	for (size_t i = 1, j = 0; i < kFftSize; i++) {
		size_t bit = kFftSize >> 1;
		for (; j & bit; bit >>= 1)
			j ^= bit;
		j ^= bit;
		bitrev_[i] = (uint32_t)j;
	}
}

// In-place iterative radix-2 FFT of spectrum_ with the precomputed tables.
void AudioAnalyzer::fft() const
{
	std::complex<float> *a = spectrum_.data();
	const size_t n = kFftSize;
	for (size_t i = 1; i < n; i++)
		if (i < bitrev_[i])
			std::swap(a[i], a[bitrev_[i]]);
	for (size_t len = 2; len <= n; len <<= 1) {
		const size_t half = len / 2, stride = n / len;
		for (size_t i = 0; i < n; i += len)
			for (size_t k = 0; k < half; k++) {
				std::complex<float> u = a[i + k], v = a[i + k + half] * twiddles_[k * stride];
				a[i + k] = u + v;
				a[i + k + half] = u - v;
			}
	}
}

// Bin ranges, interpolation points and tilt of every band for this sample rate.
void AudioAnalyzer::build_bands(uint32_t rate) const
{
	const size_t half = kFftSize / 2;
	const double bin_hz = (double)rate / (double)kFftSize;
	const double top = std::min(kMaxHz, rate / 2.0 - bin_hz);
	for (int b = 0; b < kVizBands; b++) {
		Band &band = bands_[(size_t)b];
		double lo = kMinHz * std::pow(top / kMinHz, (double)b / kVizBands);
		double hi = kMinHz * std::pow(top / kMinHz, (double)(b + 1) / kVizBands);
		double center = std::sqrt(lo * hi);
		size_t ilo = (size_t)std::ceil(lo / bin_hz), ihi = (size_t)std::floor(hi / bin_hz);
		if (ihi >= half)
			ihi = half - 1;
		band.wide = ihi > ilo; // wide band: its loudest bin
		band.lo = ilo;
		band.hi = ihi;
		// narrower than a bin (low notes): interpolate at the center
		double x = center / bin_hz;
		size_t i = (size_t)x;
		if (i + 1 >= half) {
			band.i0 = band.i1 = half - 1;
			band.t = 0;
		} else {
			band.i0 = i;
			band.i1 = i + 1;
			band.t = x - (double)i;
		}
		band.tilt = kTiltPerOctave * std::log2(center / 1000.0);
	}
	bands_rate_ = rate;
}

void AudioAnalyzer::push(const float *const *planes, size_t channels, size_t frames, uint32_t sample_rate,
			 bool muted, uint64_t now_ms)
{
	size_t used = 0;
	for (size_t c = 0; c < channels; c++)
		if (planes[c])
			used++;
	std::lock_guard<std::mutex> lock(mutex_);
	if (sample_rate >= 8000)
		rate_ = sample_rate;
	for (size_t i = 0; i < frames; i++) {
		float s = 0;
		if (!muted && used) {
			for (size_t c = 0; c < channels; c++)
				if (planes[c])
					s += planes[c][i];
			s /= (float)used;
			if (!std::isfinite(s))
				s = 0;
		}
		ring_[pos_] = s;
		pos_ = (pos_ + 1) % kFftSize;
	}
	last_ms_ = now_ms;
	any_ = true;
}

VizFrame AudioAnalyzer::analyze(uint64_t now_ms) const
{
	VizFrame f;
	std::lock_guard<std::mutex> work(work_mutex_);
	std::vector<float> &samples = samples_;
	uint32_t rate;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (!any_ || now_ms < last_ms_ || now_ms - last_ms_ > kStaleMs)
			return f;
		for (size_t i = 0; i < kFftSize; i++)
			samples[i] = ring_[(pos_ + i) % kFftSize]; // oldest first
		rate = rate_;
	}
	f.active = true;

	// Spectrum
	for (size_t i = 0; i < kFftSize; i++)
		spectrum_[i] = {samples[i] * window_[i], 0.0f};
	fft();
	const size_t half = kFftSize / 2;
	for (size_t i = 0; i < half; i++) {
		const double re = spectrum_[i].real(), im = spectrum_[i].imag();
		mag_[i] = 4.0 * std::sqrt(re * re + im * im) / (double)kFftSize; // full-scale sine = 1 (Hann gain 1/2)
	}
	if (rate != bands_rate_)
		build_bands(rate);
	for (int b = 0; b < kVizBands; b++) {
		const Band &band = bands_[(size_t)b];
		double m;
		if (band.wide) {
			m = 0;
			for (size_t i = band.lo; i <= band.hi; i++)
				m = std::max(m, mag_[i]);
		} else {
			m = mag_[band.i0] * (1 - band.t) + mag_[band.i1] * band.t;
		}
		double db = 20 * std::log10(m + 1e-9) + band.tilt;
		f.bands[b] = to_byte((db - (kDbTop - kDbRange)) / kDbRange);
	}

	// Waveform: the last kWaveSamples, starting at a rising zero crossing so the line stands still
	// on steady tones instead of jittering left and right.
	size_t start = kFftSize - kWaveSamples;
	for (size_t i = start; i > kFftSize - 2 * kWaveSamples; i--) {
		if (samples[i - 1] <= 0 && samples[i] > 0) {
			start = i;
			break;
		}
	}
	const size_t step = kWaveSamples / kVizWavePoints;
	for (int p = 0; p < kVizWavePoints; p++) {
		double sum = 0;
		for (size_t k = 0; k < step; k++)
			sum += samples[start + (size_t)p * step + k];
		f.wave[p] = to_byte((sum / (double)step + 1.0) / 2.0);
	}
	return f;
}

std::string AudioAnalyzer::frame_json(const VizFrame &f, bool with_wave)
{
	std::string out = f.active ? "{\"a\":1,\"b\":\"" : "{\"a\":0,\"b\":\"";
	append_hex(out, f.bands, kVizBands);
	out += '"';
	if (with_wave) {
		out += ",\"w\":\"";
		append_hex(out, f.wave, kVizWavePoints);
		out += '"';
	}
	out += '}';
	return out;
}

AudioRegistry &AudioRegistry::get()
{
	static AudioRegistry r;
	return r;
}

void AudioRegistry::set(int id, std::shared_ptr<AudioAnalyzer> analyzer)
{
	std::lock_guard<std::mutex> lock(mutex_);
	items_[id] = std::move(analyzer);
}

void AudioRegistry::remove(int id)
{
	std::lock_guard<std::mutex> lock(mutex_);
	items_.erase(id);
}

std::shared_ptr<AudioAnalyzer> AudioRegistry::find(int id) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	auto it = items_.find(id);
	return it == items_.end() ? nullptr : it->second;
}

bool AudioRegistry::contains(int id, const std::shared_ptr<AudioAnalyzer> &analyzer) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	auto it = items_.find(id);
	return it != items_.end() && it->second == analyzer;
}

} // namespace nowplaying

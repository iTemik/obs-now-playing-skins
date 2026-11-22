// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
#include "audio-viz.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>

namespace nowplaying {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kMinHz = 40, kMaxHz = 16000;
// dB range shown: a band at kDbTop or louder is full height. The +3 dB/octave tilt
// (relative to 1 kHz) evens out music, which has less energy in the high bands.
constexpr double kDbTop = -6, kDbRange = 60, kTiltPerOctave = 3;
constexpr size_t kWaveSamples = 512; // samples behind the waveform (about 10.7 ms at 48 kHz)

// In-place iterative radix-2 FFT; a.size() must be a power of two.
void fft(std::vector<std::complex<float>> &a)
{
	const size_t n = a.size();
	for (size_t i = 1, j = 0; i < n; i++) {
		size_t bit = n >> 1;
		for (; j & bit; bit >>= 1)
			j ^= bit;
		j ^= bit;
		if (i < j)
			std::swap(a[i], a[j]);
	}
	for (size_t len = 2; len <= n; len <<= 1) {
		const double ang = -2 * kPi / (double)len;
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
}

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
	for (const char *s : kVizStyles)
		if (style == s)
			return style;
	return "bars";
}

AudioAnalyzer::AudioAnalyzer() : ring_(kFftSize, 0.0f), window_(kFftSize)
{
	for (size_t i = 0; i < kFftSize; i++)
		window_[i] = (float)(0.5 - 0.5 * std::cos(2 * kPi * (double)i / (double)(kFftSize - 1)));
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
	std::vector<float> samples(kFftSize);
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
	std::vector<std::complex<float>> a(kFftSize);
	for (size_t i = 0; i < kFftSize; i++)
		a[i] = {samples[i] * window_[i], 0.0f};
	fft(a);
	const size_t half = kFftSize / 2;
	std::vector<double> mag(half);
	for (size_t i = 0; i < half; i++)
		mag[i] = 4.0 * std::abs(a[i]) / (double)kFftSize; // full-scale sine = 1 (Hann gain 1/2)
	const double bin_hz = (double)rate / (double)kFftSize;
	const double top = std::min(kMaxHz, rate / 2.0 - bin_hz);
	auto mag_at = [&](double hz) {
		double x = hz / bin_hz;
		size_t i = (size_t)x;
		if (i + 1 >= half)
			return mag[half - 1];
		double t = x - (double)i;
		return mag[i] * (1 - t) + mag[i + 1] * t;
	};
	for (int b = 0; b < kVizBands; b++) {
		double lo = kMinHz * std::pow(top / kMinHz, (double)b / kVizBands);
		double hi = kMinHz * std::pow(top / kMinHz, (double)(b + 1) / kVizBands);
		double center = std::sqrt(lo * hi);
		double m;
		size_t ilo = (size_t)std::ceil(lo / bin_hz), ihi = (size_t)std::floor(hi / bin_hz);
		if (ihi >= half)
			ihi = half - 1;
		if (ihi > ilo) { // wide band: its loudest bin
			m = 0;
			for (size_t i = ilo; i <= ihi; i++)
				m = std::max(m, mag[i]);
		} else { // narrower than a bin (low notes): interpolate
			m = mag_at(center);
		}
		double db = 20 * std::log10(m + 1e-9) + kTiltPerOctave * std::log2(center / 1000.0);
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

bool AudioRegistry::contains(const std::shared_ptr<AudioAnalyzer> &analyzer) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	for (const auto &[id, a] : items_)
		if (a == analyzer)
			return true;
	return false;
}

} // namespace nowplaying

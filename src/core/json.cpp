// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
#include "json.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>

namespace nowplaying {

namespace {

// Length of the valid UTF-8 sequence starting at s[i], or 0 if it is invalid
// (overlong forms, surrogates and code points above U+10FFFF are rejected).
size_t utf8_seq_len(std::string_view s, size_t i, uint32_t &cp)
{
	auto b = [&](size_t k) {
		return (unsigned char)s[i + k];
	};
	unsigned char c = b(0);
	size_t n;
	if (c < 0x80) {
		cp = c;
		return 1;
	} else if ((c & 0xE0) == 0xC0) {
		n = 2;
		cp = c & 0x1F;
	} else if ((c & 0xF0) == 0xE0) {
		n = 3;
		cp = c & 0x0F;
	} else if ((c & 0xF8) == 0xF0) {
		n = 4;
		cp = c & 0x07;
	} else {
		return 0;
	}
	if (i + n > s.size())
		return 0;
	for (size_t k = 1; k < n; k++) {
		if ((b(k) & 0xC0) != 0x80)
			return 0;
		cp = (cp << 6) | (b(k) & 0x3F);
	}
	static const uint32_t min_cp[] = {0, 0, 0x80, 0x800, 0x10000};
	if (cp < min_cp[n] || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
		return 0;
	return n;
}

void append_u(std::string &out, uint32_t cp)
{
	char buf[8];
	snprintf(buf, sizeof(buf), "\\u%04x", (unsigned)cp);
	out += buf;
}

} // namespace

std::string json_quote(std::string_view s)
{
	std::string out;
	out.reserve(s.size() + 2);
	out += '"';
	for (size_t i = 0; i < s.size();) {
		uint32_t cp = 0;
		size_t n = utf8_seq_len(s, i, cp);
		if (n == 0) {
			out += "\\ufffd";
			i++;
			continue;
		}
		switch (cp) {
		case '"':
			out += "\\\"";
			break;
		case '\\':
			out += "\\\\";
			break;
		case '\n':
			out += "\\n";
			break;
		case '\r':
			out += "\\r";
			break;
		case '\t':
			out += "\\t";
			break;
		case '<':
		case '>':
		case '&':
		case 0x2028:
		case 0x2029:
			append_u(out, cp);
			break;
		default:
			if (cp < 0x20 || cp == 0x7F)
				append_u(out, cp);
			else
				out.append(s.data() + i, n);
		}
		i += n;
	}
	out += '"';
	return out;
}

std::string json_number(double v)
{
	// Millisecond precision, written by hand: snprintf("%f") follows the C locale ("1,5"),
	// and std::to_chars(double) is missing on older macOS deployment targets.
	if (!std::isfinite(v) || std::fabs(v) >= 9.0e12)
		return "0";
	long long ms = std::llround(v * 1000.0);
	if (ms == 0)
		return "0";
	std::string out = ms < 0 ? "-" : "";
	unsigned long long a = ms < 0 ? 0ULL - (unsigned long long)ms : (unsigned long long)ms;
	out += std::to_string(a / 1000);
	unsigned frac = (unsigned)(a % 1000);
	if (frac) {
		char buf[5];
		snprintf(buf, sizeof(buf), ".%03u", frac);
		std::string f = buf;
		while (f.back() == '0')
			f.pop_back();
		out += f;
	}
	return out;
}

} // namespace nowplaying

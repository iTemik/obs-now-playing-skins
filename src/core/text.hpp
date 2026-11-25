// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Small string helpers shared by src/core (no libobs, unit tested).
#pragma once

#include <string>

namespace nowplaying {

// `value` if it is one of `list` (an array of C strings, e.g. kShapes), otherwise `fallback`.
template<class List> std::string pick(const std::string &value, const List &list, const char *fallback)
{
	for (const char *item : list)
		if (value == item)
			return value;
	return fallback;
}

// Lowercases ASCII letters only, whatever the C locale is (other bytes, e.g. UTF-8, stay as they are).
inline std::string ascii_lower(std::string s)
{
	for (char &c : s)
		if (c >= 'A' && c <= 'Z')
			c = (char)(c - 'A' + 'a');
	return s;
}

} // namespace nowplaying

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
#pragma once

#include <string>

namespace nowplaying {

// Own skins are .css files in a skins folder (the plugin's data/skins and the user's
// plugin config folder). The theme list shows them by file name; nothing in overlay.html changes.

constexpr size_t kMaxSkinBytes = 256 * 1024;

// A skin name is the file name without ".css": 1..64 bytes, no path separators, no "+"
// (it marks the detailed variant in a theme id), not starting with "." or "_" (hidden / templates),
// no control characters. UTF-8 names (e.g. Cyrillic) are fine.
bool is_valid_skin_name(const std::string &name);

// "Neon.css" -> "Neon"; returns "" if the file is not a usable skin.
std::string skin_name_from_file(const std::string &file_name);

// Header comment of a skin file, e.g.
//   /* name: Neon
//      base: classic */
// `name` is shown in the theme list (default: the file name), `base` is the built-in skin
// it is drawn on top of (default: classic). `palette: yes` lets the Palette list color the skin
// (only on a base that has the palette: classic or minimal).
struct SkinMeta {
	std::string title;
	std::string base = "classic";
	bool detailed = false; // "base: nord+" draws on the detailed variant
	bool palette = false;  // "palette: yes"
};
SkinMeta parse_skin_meta(const std::string &css, const std::string &file_name);

// Checks the bytes read from a skin file: not empty, at most kMaxSkinBytes, no NUL bytes.
// Strips a UTF-8 BOM. Returns false if the file must not be used.
bool clean_skin_css(std::string &css);

} // namespace nowplaying

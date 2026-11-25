// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
#pragma once

#include "overlay-url.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nowplaying {

// Skins (docs/SKINS.md):
// - built-in skins are folders in the plugin's data/skins: data/skins/<id>/skin.css, plus art.html
//   for a detailed ("+") variant. The plugin reads them once at load (BuiltinSkin), puts them all
//   into the overlay page (compose_overlay) and takes the Theme list and what each skin can do
//   (SkinCaps) from their headers. A new built-in skin is a new folder: no code changes.
// - own skins are single .css files in a skins folder (the plugin's data/skins and the user's
//   plugin config folder), drawn over a built-in skin (their "base"); their CSS goes into the
//   browser source's "css" setting.

constexpr size_t kMaxSkinBytes = 256 * 1024;

// A skin name is the file name without ".css": 1..64 bytes, no path separators, no "+"
// (it marks the detailed variant in a theme id), not starting with "." or "_" (hidden / templates),
// no control characters. UTF-8 names (e.g. Cyrillic) are fine.
bool is_valid_skin_name(const std::string &name);

// "Neon.css" -> "Neon"; returns "" if the file is not a usable skin.
std::string skin_name_from_file(const std::string &file_name);

// Header comment of a skin file: "key: value" lines in the comment at the very top, e.g.
//   /* name: Neon
//      base: classic */
// `name` is shown in the theme list (default: the file name). `palette: yes` lets the Palette list
// color the skin (an own skin: only on a base that has the palette, classic or minimal).
// Own skins: `base` is the built-in skin it is drawn on top of (default: classic).
// Built-in skins: `order` in the Theme list, and what the skin can do besides the palette
// (`shapes: no`, `visualizer: no`, `one-line: yes`, and `size: 312x42` for the browser source size
// of a skin without shapes).
struct SkinMeta {
	std::string title;
	std::string base = "classic";
	bool detailed = false; // "base: nord+" draws on the detailed variant
	bool palette = false;  // "palette: yes"
	int order = 1000;
	bool shapes = true;
	bool viz = true;
	bool one_line = false;
	Size size{0, 0}; // 0: not given
};
SkinMeta parse_skin_meta(const std::string &css, const std::string &file_name);

// Checks the bytes read from a skin file: not empty, at most kMaxSkinBytes, no NUL bytes.
// Strips a UTF-8 BOM. Returns false if the file must not be used.
bool clean_skin_css(std::string &css);

// A built-in skin, read from its folder data/skins/<id>/.
struct BuiltinSkin {
	std::string id;    // the folder name: [a-z0-9][a-z0-9_-]{0,31}, used in theme ids and the URL
	std::string title; // header `name` (the locale files may translate Source.Skin.<id>)
	int order = 1000;
	SkinCaps caps{false, false, true, true};
	bool one_line = false; // "artist - title" in one line (?line=1)
	Size size{0, 0};       // browser source size of a skin without shapes
	std::string css;       // skin.css
	std::string art;       // art.html up to "<!-- ring -->": the .art layer of the detailed variant
	std::string ring;      // art.html after "<!-- ring -->": drawn inside the circle shape's ring
};

bool is_builtin_skin_id(const std::string &id);

// Fills `out` from the folder name and the files (art: "" when there is no art.html). False when
// the skin cannot be used: a bad id, a file clean_skin_css rejects, or text that could end the
// <style> or open a <script> in the page.
bool make_builtin_skin(const std::string &id, std::string css, std::string art, BuiltinSkin &out);

// The built-in skins every part of the plugin sees (Theme list, overlay URL, page), sorted by
// `order`, then id. Set once when the plugin loads; "classic" is always there (added plain if its
// folder is missing), so an unknown skin can always fall back to it.
void set_builtin_skins(std::vector<BuiltinSkin> skins);
std::shared_ptr<const std::vector<BuiltinSkin>> builtin_skins();
// The skin with this id; nullptr when there is none.
const BuiltinSkin *find_builtin_skin(const std::vector<BuiltinSkin> &skins, const std::string &id);

// The overlay page is data/web/overlay.html (markup) with its parts put in at "<!-- page:NAME -->"
// marks: overlay.css (in a <style>), overlay.js and viz.js (in the one <script>). `read` gets a
// part by NAME. False when a part is missing, the name is not a plain .css / .js file name, or the
// text could end its <style> / <script> or holds a mark.
bool include_page_parts(std::string &page, const std::function<bool(const std::string &name, std::string &out)> &read);

// The overlay page with every built-in skin put in at its marks: "<!-- skin:css -->" (one <style>),
// "<!-- skin:art -->" (the .art layers) and "<!-- skin:ring -->" (inside the ring).
std::string compose_overlay(const std::string &page, const std::vector<BuiltinSkin> &skins);

} // namespace nowplaying

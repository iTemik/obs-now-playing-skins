// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
#pragma once

#include <cstdint>
#include <string>

namespace nowplaying {

// Built-in skins of the overlay card (CSS in data/web/overlay.html).
// "minimal" is a one-line strip: no cover, no detailed variant, no shape or visualizer.
// Order of the Theme list: Classic, Classic+, Minimal, Vikings, ...
constexpr const char *kSkins[] = {"classic", "minimal", "nord", "forest", "fantasy", "glass", "corporate", "police",
				  "retro"};
// True when the skin has a detailed ("+") variant (all but minimal).
bool skin_has_detailed(const std::string &skin);
// True when the skin uses the classic palette (?palette=): classic and minimal.
bool skin_has_palette(const std::string &skin);
// Browser source size for the minimal skin (one-line strip).
constexpr int kMinimalWidth = 312, kMinimalHeight = 42;

// Palette of the classic and minimal skins (?palette=), by hue: warm, green, cool, then the neutrals.
constexpr const char *kPalette[] = {"red", "orange", "gold", "lightyellow", "green", "mint", "teal", "blue", "purple", "pink", "silver", "gray", "dark"};
// Accent color of each palette, same order; must match [data-palette] in overlay.html (checked by the page tests).
constexpr const char *kPaletteAccents[] = {"#f2444b", "#ff7417", "#d9a521", "#8c6d00", "#3cb94a", "#18b48f", "#1fc7c1", "#2787f5", "#9b6bff", "#ff5fa8", "#78828f", "#a3aab4", "#d6dae0"};
// Card base color of each palette, same order: the dark palette colors share #0e1016, the others have their own
// (lightyellow, mint and silver are light cards with dark text); must match --palette-base in overlay.html.
constexpr const char *kPaletteBases[] = {"#0e1016", "#0e1016", "#0e1016", "#fff7b8", "#0e1016", "#d6f8ec", "#0e1016", "#0e1016", "#0e1016", "#0e1016", "#dde1e7", "#2a2d33", "#050506"};
// How much of the accent is mixed into the card base, percent, same order (--palette-mix, default 24).
constexpr int kPaletteMix[] = {24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 30, 24, 8};
// A known palette, anything else "blue".
std::string normalize_palette(const std::string &palette);

// How the background image is laid out (?bgfit=).
constexpr const char *kBgFits[] = {"cover", "contain", "fill", "tile"};
// A known layout, anything else "cover".
std::string normalize_bg_fit(const std::string &fit);

// Widget shapes: rect (card), square (cover fills the card), circle (round cover, text below).
constexpr const char *kShapes[] = {"rect", "square", "circle"};
std::string normalize_shape(const std::string &shape);
// Browser source size that fits the shape: {width, height}. The circle with the visualizer is
// taller: the rays around the cover need room above and below it.
struct Size {
	int width, height;
};
Size shape_size(const std::string &shape, bool viz = false);

// The "Theme" list is a skin plus its detail level (the shape is a separate list):
// "classic" (not detailed), "classic+" (detailed), "own:Neon" (own skin; its header picks the detail).
constexpr const char *kOwnThemePrefix = "own:";
struct Theme {
	std::string skin = "classic";
	bool detailed = false;
	std::string own_skin;
};
Theme parse_theme(const std::string &theme);
std::string theme_id(const std::string &skin, bool detailed);
std::string own_theme_id(const std::string &own_skin);
std::string theme_id(const Theme &s);

// Returns `skin` if it is one of kSkins, otherwise "classic".
std::string normalize_skin(const std::string &skin);

struct OverlayOptions {
	bool hide_on_pause = true;
	bool show_progress = true;
	bool align_right = false;
	bool demo = false;
	std::string skin = "classic";
	std::string shape = "rect";
	bool detailed = false; // detailed ("+") variant of the skin: ornaments, figures, animation
	// Own colors instead of the skin's (OBS color property format 0xAABBGGRR).
	bool custom_colors = false;
	uint32_t accent_abgr = 0xFFF58727;     // #2787f5
	uint32_t background_abgr = 0xFF16100E; // #0e1016
	uint32_t text_abgr = 0xFFFFFFFF;
	// Render scale: the page is drawn at scale× resolution and shown at the same size, so it
	// stays sharp when the source is enlarged in the scene. 1..3.
	int scale = 1;
	int opacity = 80; // card background opacity, percent 0..100
	// Background image registered in State under this id (0 = none); `background_version`
	// changes the URL so the browser source reloads it.
	int background_id = 0;
	int background_version = 0;
	std::string bg_fit = "cover";
	// OBS UI language ("ru-RU", "en-US", ...): card texts are Russian for "ru*", English otherwise.
	std::string lang;
	int bg_x = 50, bg_y = 50;  // focus point of the image, percent
	int bg_zoom = 100;         // percent, 100..400
	std::string palette = "blue"; // classic skin only
	// Audio visualizer: style from kVizStyles (audio-viz.hpp), empty = off. `viz_id` is the
	// source's key in AudioRegistry; the page reads /api/audio?id=<viz_id>.
	std::string viz;
	int viz_id = 0;
};

// "rrggbb" from an OBS color (alpha ignored).
std::string abgr_hex(uint32_t abgr);

// URL of the overlay page the browser source shows.
std::string overlay_url(const OverlayOptions &o, int port);

} // namespace nowplaying

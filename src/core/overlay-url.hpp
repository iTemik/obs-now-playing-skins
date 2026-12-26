// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>
#include <string>

namespace nowplaying {

// What a skin can do; the source properties show only the settings that have an effect, and the
// overlay URL sends only these parameters. Built-in skins state it in their skin.css header
// (skins.hpp, BuiltinSkin); detailed = the skin folder has art.html.
struct SkinCaps {
	bool detailed; // has a detailed ("+") variant
	bool palette;  // uses the palette (?palette=)
	bool shape;    // can be a square or circle; without it the skin is a fixed-size strip (BuiltinSkin::size)
	bool viz;      // can show the visualizer
};
// Capabilities of a built-in skin; an unknown skin is drawn as classic and gets classic's.
SkinCaps skin_caps(const std::string &skin); // by value: 4 bools

// Palette of the skins with "palette: yes" in their header (classic, minimal, outline; ?palette=), by hue: warm, green, cool, then the neutrals.
constexpr const char *kPalette[] = {"red",  "orange", "gold", "lightyellow", "green", "mint", "teal",
				    "blue", "purple", "pink", "silver",      "gray",  "dark"};
// Each palette color, same order as kPalette; must match [data-palette] in overlay.css (checked by the
// page tests). Accent: label, progress and art. Card: the flat Classic / Minimal card color.
// CardFrom / CardTo: where the Classic+ gradient starts and ends (Card fills the middle half). gold, lightyellow, mint and silver are light cards.
constexpr const char *kPaletteAccents[] = {"#ffc2c5", "#ffd2b0", "#4a3000", "#5f4a00", "#b9f5c3", "#075643", "#b8fffb",
					   "#c6dcff", "#e0d2ff", "#ffd0e6", "#3a414d", "#d5d9df", "#d6dae0"};
constexpr const char *kPaletteCardsFrom[] = {"#ff5a63", "#ff8a3d", "#f7d77a", "#fffbe0", "#4cc466",
					     "#e8fff5", "#2fc9c3", "#4f8dff", "#9a74ff", "#ff7ab5",
					     "#f6f7f9", "#8a919b", "#2a2e36"};
constexpr const char *kPaletteCards[] = {"#c0262f", "#c8520f", "#d9a92c", "#fff3a0", "#23843a", "#bff2df", "#138a87",
					 "#1f5fd0", "#6a3fd1", "#d63f86", "#dde1e7", "#4a4f57", "#0b0c0f"};
constexpr const char *kPaletteCardsTo[] = {"#2a0009", "#4a0c00", "#7a4600", "#d4a015", "#021a0a", "#2a9f7b", "#040b2e",
					   "#070224", "#0c022a", "#2c021b", "#6c7784", "#1e2125", "#000000"};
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

// Returns `skin` if it is a built-in skin (builtin_skins() in skins.hpp), otherwise "classic".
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
	int bg_x = 50, bg_y = 50;     // focus point of the image, percent
	int bg_zoom = 100;            // percent, 100..1000
	std::string palette = "blue"; // skins with the palette only; empty: no palette (own skins)
	// Audio visualizer: style from kVizStyles (audio-viz.hpp), empty = off. `viz_id` is the
	// source's key in AudioRegistry; the page reads /api/audio?id=<viz_id>.
	std::string viz;
	int viz_id = 0;
	// The source's key in SceneLightRegistry (0: none); the page reads /api/scene?id=<scene_id>.
	int scene_id = 0;
};

// "rrggbb" from an OBS color (alpha ignored).
std::string abgr_hex(uint32_t abgr);

// URL of the overlay page the browser source shows.
std::string overlay_url(const OverlayOptions &o, int port);

} // namespace nowplaying

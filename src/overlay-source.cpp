// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
// "Music: now playing" source (type id "now_playing_widget"). Wraps a private browser source that shows
// http://127.0.0.1:8765/overlay with options taken from the source properties.
#include "core/audio-viz.hpp"
#include "core/overlay-url.hpp"
#include "core/skins.hpp"
#include "plugin.hpp"

#include "core/media-util.hpp"

#include <obs-module.h>
#include <plugin-support.h>
#include <util/platform.h>

#include <QDesktopServices>
#include <QUrl>

#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <vector>
#include <cstdio>
#include <algorithm>
#include <cstring>
#include <string>

namespace nowplaying {

struct OverlaySource {
	obs_source_t *self = nullptr;
	obs_source_t *browser = nullptr;
	int bg_id = 0;      // key of this source in State (background image) and AudioRegistry
	int bg_version = 0; // bumped on every reload, so the page fetches the new image
	bool has_bg = false;
	int scale = 1;         // the browser renders scale× larger; we draw it back at 1/scale
	std::string skin_css;  // own skin from the skins folder, added to the browser source CSS
	std::string skin_base; // built-in skin the own skin is drawn on top of
	bool skin_detailed = false;

	// Audio visualizer. The analyzer lives as long as the source (the audio callback uses it);
	// it is in AudioRegistry only while the visualizer is on.
	std::shared_ptr<AudioAnalyzer> analyzer = std::make_shared<AudioAnalyzer>();
	std::mutex audio_mutex;  // guards the fields below: update (UI thread) and tick (graphics thread)
	bool viz_on = false;
	std::string audio_want;  // UUID of the audio source to listen to; "" = Desktop Audio
	obs_weak_source_t *audio_weak = nullptr; // the source the callback is attached to
	float audio_check = 0;   // seconds since the attachment was last checked
};

static std::atomic<int> next_bg_id{1};

// Reads the background image the user picked in the properties. Only this path (chosen in the
// OBS file dialog) is ever read; the HTTP server serves the bytes from memory, by id.
static bool read_image_file(const char *path, std::string &out)
{
	FILE *f = os_fopen(path, "rb");
	if (!f)
		return false;
	out.clear();
	char buf[64 * 1024];
	size_t n;
	bool ok = true;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
		if (out.size() + n > kMaxCoverBytes) {
			ok = false;
			break;
		}
		out.append(buf, n);
	}
	fclose(f);
	return ok && !out.empty();
}

static void update_background(OverlaySource *ctx, obs_data_t *s)
{
	const char *path = obs_data_get_string(s, "bg_image");
	ctx->has_bg = false;
	if (!path || !*path) {
		State::get().remove_background(std::to_string(ctx->bg_id));
		return;
	}
	std::string bytes;
	if (!read_image_file(path, bytes)) {
		obs_log(LOG_WARNING, "background image cannot be read or is larger than 10 MB");
		State::get().remove_background(std::to_string(ctx->bg_id));
		return;
	}
	if (!State::get().set_background(std::to_string(ctx->bg_id), std::move(bytes))) {
		obs_log(LOG_WARNING, "background image is not PNG, JPEG, GIF, WebP or BMP");
		return;
	}
	ctx->has_bg = true;
	ctx->bg_version++;
}

// --- Audio visualizer -------------------------------------------------------------------------
// The overlay is a browser source and cannot hear the sound, so the plugin taps an OBS audio
// source with a capture callback (the same data the mixer's level meter uses, before the volume
// fader) and the page gets spectrum bands and a waveform from /api/audio.

static void audio_captured(void *param, obs_source_t *, const struct audio_data *data, bool muted)
{
	auto *ctx = static_cast<OverlaySource *>(param);
	audio_t *audio = obs_get_audio();
	if (!audio || !data || !data->frames)
		return;
	size_t channels = std::min<size_t>(audio_output_get_channels(audio), MAX_AV_PLANES);
	const float *planes[MAX_AV_PLANES] = {};
	for (size_t c = 0; c < channels; c++)
		planes[c] = reinterpret_cast<const float *>(data->data[c]);
	// The mute button in the mixer is ignored: many streamers keep Desktop Audio muted (or an
	// Application Audio Capture muted so the music is not heard twice), and the visualizer should
	// still follow the music that plays.
	(void)muted;
	ctx->analyzer->push(planes, channels, data->frames, audio_output_get_sample_rate(audio), false, viz_now_ms());
}

// The wanted audio source, with a reference (release it), or null.
static obs_source_t *find_audio_source(const std::string &want)
{
	if (want.empty()) {
		// Settings > Audio: channels 1 and 2 are "Desktop Audio" and "Desktop Audio 2"
		for (uint32_t ch : {1u, 2u})
			if (obs_source_t *s = obs_get_output_source(ch))
				return s;
		return nullptr;
	}
	return obs_get_source_by_uuid(want.c_str());
}

static void detach_audio_locked(OverlaySource *ctx)
{
	if (!ctx->audio_weak)
		return;
	obs_source_t *s = obs_weak_source_get_source(ctx->audio_weak);
	if (s) {
		// Synchronous: OBS holds its callback lock while calling us, so no call is in flight after this.
		obs_source_remove_audio_capture_callback(s, audio_captured, ctx);
		obs_source_release(s);
	}
	obs_weak_source_release(ctx->audio_weak);
	ctx->audio_weak = nullptr;
}

// Attaches to the wanted source if it is not attached already (it may appear later: the scene
// collection loads sources one by one, the user may add it afterwards, or change the device).
static void sync_audio_locked(OverlaySource *ctx)
{
	obs_source_t *want = ctx->viz_on ? find_audio_source(ctx->audio_want) : nullptr;
	if (want && !(obs_source_get_output_flags(want) & OBS_SOURCE_AUDIO)) {
		obs_source_release(want);
		want = nullptr;
	}
	obs_source_t *have = ctx->audio_weak ? obs_weak_source_get_source(ctx->audio_weak) : nullptr;
	if (want != have || (!have && ctx->audio_weak)) {
		detach_audio_locked(ctx);
		if (want) {
			obs_source_add_audio_capture_callback(want, audio_captured, ctx);
			ctx->audio_weak = obs_source_get_weak_source(want);
			obs_log(LOG_INFO, "visualizer listens to \"%s\"", obs_source_get_name(want));
		}
	}
	obs_source_release(have);
	obs_source_release(want);
}

// The minimal skin has no visualizer; the setting is kept for when another skin is picked.
static bool is_minimal(obs_data_t *s)
{
	Style st = parse_style(obs_data_get_string(s, "style"));
	return st.user_skin.empty() && st.skin == "minimal";
}

static void update_viz(OverlaySource *ctx, obs_data_t *s)
{
	std::lock_guard<std::mutex> lock(ctx->audio_mutex);
	ctx->viz_on = obs_data_get_bool(s, "viz") && !is_minimal(s) && ctx->skin_base != "minimal";
	ctx->audio_want = obs_data_get_string(s, "viz_audio");
	if (ctx->viz_on)
		AudioRegistry::get().set(ctx->bg_id, ctx->analyzer);
	else
		AudioRegistry::get().remove(ctx->bg_id);
	sync_audio_locked(ctx);
}

static void src_tick(void *data, float seconds)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	ctx->audio_check += seconds;
	if (ctx->audio_check < 1.0f)
		return;
	ctx->audio_check = 0;
	std::lock_guard<std::mutex> lock(ctx->audio_mutex);
	sync_audio_locked(ctx);
}

// "Desktop audio" first, then every source that has sound, by name.
static void fill_audio_list(obs_property_t *list)
{
	obs_property_list_clear(list);
	obs_property_list_add_string(list, obs_module_text("Source.VizAudio.Desktop"), "");
	struct Item {
		std::string name, uuid;
	};
	std::vector<Item> items;
	obs_enum_sources(
		[](void *param, obs_source_t *src) {
			if (obs_source_get_output_flags(src) & OBS_SOURCE_AUDIO) {
				const char *name = obs_source_get_name(src);
				const char *uuid = obs_source_get_uuid(src);
				if (name && uuid)
					static_cast<std::vector<Item> *>(param)->push_back({name, uuid});
			}
			return true;
		},
		&items);
	std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return a.name < b.name; });
	for (const Item &it : items)
		obs_property_list_add_string(list, it.name.c_str(), it.uuid.c_str());
}

// Own skins: .css files in the skins folders. The user's folder (OBS config, plugin_config/
// obs-now-playing-skins/skins) wins over the one shipped with the plugin (data/skins). Only files in these
// folders, with names checked by is_valid_skin_name, are read. The CSS goes into the browser
// source's own "css" setting (the standard OBS way to restyle a page), so the HTTP server never
// serves files, and the overlay CSP still blocks external images, fonts and connections.
static std::string user_skins_dir()
{
	char *dir = obs_module_config_path("skins");
	std::string out = dir ? dir : "";
	bfree(dir);
	if (!out.empty() && !os_file_exists(out.c_str())) {
		os_mkdirs(out.c_str());
		// first run: put the template next to the user's skins
		char *tpl = obs_module_file("skins/_template.css");
		if (tpl)
			os_copyfile(tpl, (out + "/_template.css").c_str());
		bfree(tpl);
	}
	return out;
}

static std::vector<std::string> skin_dirs()
{
	std::vector<std::string> dirs;
	std::string user = user_skins_dir();
	if (!user.empty())
		dirs.push_back(user);
	char *builtin = obs_module_file("skins");
	if (builtin)
		dirs.push_back(builtin);
	bfree(builtin);
	return dirs;
}

static bool read_skin(const std::string &name, std::string &css)
{
	if (!is_valid_skin_name(name))
		return false;
	for (const std::string &dir : skin_dirs()) {
		std::string path = dir + "/" + name + ".css";
		FILE *f = os_fopen(path.c_str(), "rb");
		if (!f)
			continue;
		css.clear();
		char buf[16 * 1024];
		size_t n;
		while ((n = fread(buf, 1, sizeof(buf), f)) > 0 && css.size() <= kMaxSkinBytes)
			css.append(buf, n);
		fclose(f);
		if (clean_skin_css(css))
			return true;
		obs_log(LOG_WARNING, "skin \"%s\" is larger than 256 KB or is not a text file", name.c_str());
		return false;
	}
	return false;
}

// name -> header of every own skin, user folder first
static std::map<std::string, SkinMeta> list_skins()
{
	std::map<std::string, SkinMeta> skins;
	for (const std::string &dir : skin_dirs()) {
		os_dir_t *d = os_opendir(dir.c_str());
		if (!d)
			continue;
		while (os_dirent *ent = os_readdir(d)) {
			if (ent->directory)
				continue;
			std::string name = skin_name_from_file(ent->d_name);
			std::string css;
			if (name.empty() || skins.count(name) || !read_skin(name, css))
				continue;
			skins[name] = parse_skin_meta(css, name);
		}
		os_closedir(d);
	}
	return skins;
}

static void update_skin_css(OverlaySource *ctx, const Style &th)
{
	ctx->skin_css.clear();
	ctx->skin_base = "classic";
	ctx->skin_detailed = false;
	if (th.user_skin.empty())
		return;
	std::string css;
	if (!read_skin(th.user_skin, css)) {
		obs_log(LOG_WARNING, "skin \"%s\" not found in the skins folders", th.user_skin.c_str());
		return;
	}
	SkinMeta meta = parse_skin_meta(css, th.user_skin);
	ctx->skin_base = meta.base;
	ctx->skin_detailed = meta.detailed;
	ctx->skin_css = std::move(css);
}

// 0.11-0.15: "theme" (skin + shape) and a separate "detail"; before 0.11, "skin" and "shape".
static Theme legacy_theme(obs_data_t *s)
{
	if (obs_data_has_user_value(s, "theme") ||
	    !(obs_data_has_user_value(s, "skin") || obs_data_has_user_value(s, "shape")))
		return parse_theme(obs_data_get_string(s, "theme"));
	return parse_theme(theme_id(obs_data_get_string(s, "skin"), obs_data_get_string(s, "shape")));
}

// Since 0.16: "style" (skin + detail: "nord", "nord+", "user:Neon") and "shape". Older settings
// are converted once, when the source is created (loaded).
static void migrate_style(obs_data_t *s)
{
	if (obs_data_has_user_value(s, "style"))
		return;
	Theme th = legacy_theme(s);
	obs_data_set_string(s, "style", style_id(legacy_style(th, obs_data_get_string(s, "detail"))).c_str());
	obs_data_set_string(s, "shape", th.shape.c_str());
}

static Style source_style(obs_data_t *s)
{
	return parse_style(obs_data_get_string(s, "style"));
}

static std::string source_shape(obs_data_t *s)
{
	return normalize_shape(obs_data_get_string(s, "shape"));
}

// The page is always rendered at 3x and drawn back at 1/3, so it stays sharp when the source
// is enlarged in the scene. (0.11-0.14 had a "quality" setting 1x/2x/3x; it is ignored now.)
static int source_scale(obs_data_t *)
{
	return 3;
}

static std::string build_url(OverlaySource *ctx, obs_data_t *s)
{
	OverlayOptions o;
	o.hide_on_pause = obs_data_get_bool(s, "hide_on_pause");
	o.show_progress = obs_data_get_bool(s, "show_progress");
	o.demo = obs_data_get_bool(s, "demo");
	Style st = source_style(s);
	o.skin = st.user_skin.empty() ? st.skin : ctx->skin_base;
	o.detailed = st.user_skin.empty() ? st.detailed : ctx->skin_detailed;
	o.shape = source_shape(s);
	o.scale = ctx->scale;
	// Up to 0.7 only the accent color existed: keep a changed accent working after the update.
	o.custom_colors = obs_data_get_bool(s, "custom_colors") ||
			  (!obs_data_has_user_value(s, "custom_colors") && obs_data_has_user_value(s, "accent"));
	o.accent_abgr = (uint32_t)obs_data_get_int(s, "accent");
	o.background_abgr = (uint32_t)obs_data_get_int(s, "bg_color");
	o.text_abgr = (uint32_t)obs_data_get_int(s, "text_color");
	o.opacity = (int)obs_data_get_int(s, "opacity");
	o.tint = obs_data_get_string(s, "tint");
	o.lang = obs_get_locale() ? obs_get_locale() : "";
	if (obs_data_get_bool(s, "viz")) {
		o.viz = obs_data_get_string(s, "viz_style");
		o.viz_id = ctx->bg_id;
	}
	if (ctx->has_bg) {
		o.background_id = ctx->bg_id;
		o.background_version = ctx->bg_version;
		o.bg_fit = obs_data_get_string(s, "bg_fit");
		o.bg_x = (int)obs_data_get_int(s, "bg_x");
		o.bg_y = (int)obs_data_get_int(s, "bg_y");
		o.bg_zoom = (int)obs_data_get_int(s, "bg_zoom");
	}
	return overlay_url(o, kPort);
}

static void fill_browser_settings(OverlaySource *ctx, obs_data_t *bs, obs_data_t *s)
{
	obs_data_set_bool(bs, "is_local_file", false);
	obs_data_set_string(bs, "url", build_url(ctx, s).c_str());
	obs_data_set_int(bs, "width", obs_data_get_int(s, "width") * ctx->scale);
	obs_data_set_int(bs, "height", obs_data_get_int(s, "height") * ctx->scale);
	obs_data_set_bool(bs, "reroute_audio", false);
	obs_data_set_bool(bs, "shutdown", false);
	std::string css = "body { background-color: rgba(0, 0, 0, 0); margin: 0px auto; overflow: hidden; }";
	if (!ctx->skin_css.empty())
		css += "\n/* user skin */\n" + ctx->skin_css;
	obs_data_set_string(bs, "css", css.c_str());
}

static const char *src_get_name(void *)
{
	return obs_module_text("Source.Name");
}

static void src_update(void *data, obs_data_t *settings)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	ctx->scale = source_scale(settings);
	update_background(ctx, settings);
	update_skin_css(ctx, source_style(settings));
	update_viz(ctx, settings);
	if (!ctx->browser)
		return;
	obs_data_t *bs = obs_data_create();
	fill_browser_settings(ctx, bs, settings);
	obs_source_update(ctx->browser, bs);
	obs_data_release(bs);
}

static void *src_create(obs_data_t *settings, obs_source_t *source)
{
	auto *ctx = new OverlaySource;
	ctx->self = source;
	ctx->bg_id = next_bg_id++;
	ctx->scale = source_scale(settings);
	migrate_style(settings);
	// 0.25.x "light" is "silver" since 0.26.0
	if (strcmp(obs_data_get_string(settings, "tint"), "light") == 0)
		obs_data_set_string(settings, "tint", normalize_tint("light").c_str());
	int h = (int)obs_data_get_int(settings, "height");
	int fixed = fix_old_height(source_shape(settings), h);
	if (fixed != h)
		obs_data_set_int(settings, "height", fixed);
	update_background(ctx, settings);
	update_skin_css(ctx, source_style(settings));
	update_viz(ctx, settings);
	obs_data_t *bs = obs_data_create();
	fill_browser_settings(ctx, bs, settings);
	ctx->browser = obs_source_create_private("browser_source", "now-playing-widget-browser", bs);
	obs_data_release(bs);
	if (!ctx->browser)
		obs_log(LOG_ERROR, "browser_source is not available (obs-browser plugin missing?)");
	return ctx;
}

static void src_destroy(void *data)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	{
		std::lock_guard<std::mutex> lock(ctx->audio_mutex);
		detach_audio_locked(ctx);
		AudioRegistry::get().remove(ctx->bg_id);
	}
	obs_source_release(ctx->browser);
	State::get().remove_background(std::to_string(ctx->bg_id));
	delete ctx;
}

static uint32_t src_width(void *data)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	return ctx->browser ? obs_source_get_width(ctx->browser) / (uint32_t)ctx->scale : 0;
}

static uint32_t src_height(void *data)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	return ctx->browser ? obs_source_get_height(ctx->browser) / (uint32_t)ctx->scale : 0;
}

static void src_render(void *data, gs_effect_t *)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	if (!ctx->browser)
		return;
	if (ctx->scale == 1) {
		obs_source_video_render(ctx->browser);
		return;
	}
	// The page is rendered scale× larger; drawing it scaled down keeps the detail when the
	// scene item is enlarged (the GPU samples the bigger texture).
	gs_matrix_push();
	gs_matrix_scale3f(1.0f / (float)ctx->scale, 1.0f / (float)ctx->scale, 1.0f);
	obs_source_video_render(ctx->browser);
	gs_matrix_pop();
}

static void src_enum_sources(void *data, obs_source_enum_proc_t cb, void *param)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	if (ctx->browser)
		cb(ctx->self, ctx->browser, param);
}

static void src_defaults(obs_data_t *s)
{
	obs_data_set_default_int(s, "width", 480);
	obs_data_set_default_int(s, "height", 170);
	obs_data_set_default_bool(s, "hide_on_pause", true);
	obs_data_set_default_bool(s, "show_progress", true);
	obs_data_set_default_string(s, "skin", "classic");
	obs_data_set_default_string(s, "detail", "simple");
	obs_data_set_default_string(s, "shape", "rect");
	obs_data_set_default_string(s, "theme", "classic");
	obs_data_set_default_string(s, "style", "classic");
	obs_data_set_default_bool(s, "custom_colors", false);
	obs_data_set_default_int(s, "accent", 0xFFF58727);   // #2787f5 as ABGR
	obs_data_set_default_int(s, "bg_color", 0xFF16100E); // #0e1016
	obs_data_set_default_int(s, "text_color", 0xFFFFFFFF);
	obs_data_set_default_int(s, "opacity", 80);
	obs_data_set_default_string(s, "bg_image", "");
	obs_data_set_default_string(s, "bg_fit", "cover");
	obs_data_set_default_int(s, "bg_x", 50);
	obs_data_set_default_int(s, "bg_y", 50);
	obs_data_set_default_int(s, "bg_zoom", 100);
	obs_data_set_default_string(s, "tint", "blue");
	obs_data_set_default_bool(s, "demo", false);
	obs_data_set_default_bool(s, "viz", false);
	obs_data_set_default_string(s, "viz_style", "bars");
	obs_data_set_default_string(s, "viz_audio", "");
}

static bool viz_changed(obs_properties_t *p, obs_property_t *, obs_data_t *s)
{
	bool on = obs_data_get_bool(s, "viz");
	for (const char *name : {"viz_style", "viz_audio"})
		obs_property_set_visible(obs_properties_get(p, name), on && !is_minimal(s));
	// The circle needs more height for the rays; only the default sizes are changed, so a size set
	// by hand stays. Only when the checkbox really changed (not every time the dialog opens).
	bool last = obs_data_get_bool(s, "last_viz");
	if (on != last && source_shape(s) == "circle") {
		int h = (int)obs_data_get_int(s, "height");
		if (h == shape_size("circle", last).height)
			obs_data_set_int(s, "height", shape_size("circle", on).height);
	}
	obs_data_set_bool(s, "last_viz", on);
	return true;
}

static bool custom_colors_changed(obs_properties_t *p, obs_property_t *, obs_data_t *s)
{
	bool on = obs_data_get_bool(s, "custom_colors");
	for (const char *name : {"accent", "bg_color", "text_color"})
		obs_property_set_visible(obs_properties_get(p, name), on);
	return true;
}

// The image layout settings only matter when an image is set.
static bool bg_image_changed(obs_properties_t *p, obs_property_t *, obs_data_t *s)
{
	bool on = *obs_data_get_string(s, "bg_image") != '\0';
	for (const char *name : {"bg_fit", "bg_x", "bg_y", "bg_zoom", "bg_clear"})
		obs_property_set_visible(obs_properties_get(p, name), on);
	return true;
}

static bool bg_clear_clicked(obs_properties_t *p, obs_property_t *, void *data)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	obs_data_t *s = obs_source_get_settings(ctx->self);
	obs_data_set_string(s, "bg_image", "");
	obs_source_update(ctx->self, s);
	bg_image_changed(p, nullptr, s);
	obs_data_release(s);
	return true;
}

// Picking another shape also picks a fitting source size (only when the shape really changed,
// so a size the user set by hand is kept when the properties are reopened).
static bool style_changed(obs_properties_t *p, obs_property_t *, obs_data_t *s)
{
	// the palette belongs to the classic and minimal skins only
	Style st = source_style(s);
	obs_property_set_visible(obs_properties_get(p, "tint"), skin_has_tint(st.skin) && st.user_skin.empty());
	// minimal: one line, no shape or visualizer
	bool minimal = is_minimal(s);
	for (const char *name : {"shape", "viz"})
		obs_property_set_visible(obs_properties_get(p, name), !minimal);
	bool viz = obs_data_get_bool(s, "viz");
	for (const char *name : {"viz_style", "viz_audio"})
		obs_property_set_visible(obs_properties_get(p, name), viz && !minimal);
	// Switching to or from minimal picks a fitting size, once (not every time the dialog opens).
	if (!obs_data_has_user_value(s, "last_minimal")) {
		obs_data_set_bool(s, "last_minimal", minimal);
		return true;
	}
	if (minimal != obs_data_get_bool(s, "last_minimal")) {
		Size sz = minimal ? Size{kMinimalWidth, kMinimalHeight} : shape_size(source_shape(s), viz);
		obs_data_set_int(s, "width", sz.width);
		obs_data_set_int(s, "height", sz.height);
		obs_data_set_bool(s, "last_minimal", minimal);
	}
	return true;
}

static bool shape_changed(obs_properties_t *, obs_property_t *, obs_data_t *s)
{
	std::string shape = source_shape(s);
	const char *last = obs_data_get_string(s, "last_shape");
	if (!*last) {
		obs_data_set_string(s, "last_shape", shape.c_str());
		return true;
	}
	if (shape == last || is_minimal(s))
		return true;
	Size sz = shape_size(shape, obs_data_get_bool(s, "viz"));
	obs_data_set_int(s, "width", sz.width);
	obs_data_set_int(s, "height", sz.height);
	obs_data_set_string(s, "last_shape", shape.c_str());
	return true;
}

// "Classic", "Classic+", "Vikings", "Vikings+", ..., then the own skins
// found in the skins folders, "Own: Neon", ... ("+" = detailed: ornaments, art, animation).
static void fill_theme_list(obs_property_t *list)
{
	obs_property_list_clear(list);
	for (const char *sk : kSkins)
		for (bool detailed : {false, true}) {
			if (detailed && !skin_has_detail(sk))
				continue;
			std::string name = obs_module_text((std::string("Source.Skin.") + sk).c_str());
			if (detailed)
				name += "+";
			obs_property_list_add_string(list, name.c_str(), style_id(sk, detailed).c_str());
		}
	for (const auto &[name, meta] : list_skins())
		obs_property_list_add_string(list,
					     (std::string(obs_module_text("Source.UserSkin")) + meta.title).c_str(),
					     user_style_id(name).c_str());
}

static bool skins_open_clicked(obs_properties_t *, obs_property_t *, void *)
{
	std::string dir = user_skins_dir();
	if (!dir.empty())
		QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromUtf8(dir.c_str())));
	return false;
}

// Re-reads the folders: new files appear in the list, and the current skin is reloaded.
static bool skins_refresh_clicked(obs_properties_t *p, obs_property_t *, void *data)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	fill_theme_list(obs_properties_get(p, "style"));
	obs_source_update(ctx->self, nullptr);
	return true;
}

static obs_properties_t *src_properties(void *data)
{
	obs_properties_t *p = obs_properties_create();
	obs_properties_add_int(p, "width", obs_module_text("Source.Width"), 100, 4096, 1);
	obs_properties_add_int(p, "height", obs_module_text("Source.Height"), 50, 2160, 1);

	obs_property_t *style = obs_properties_add_list(p, "style", obs_module_text("Source.Theme"),
							OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	fill_theme_list(style);
	obs_property_set_modified_callback(style, style_changed);
	obs_property_set_long_description(style, obs_module_text("Source.Theme.Tip"));
	obs_property_t *shape = obs_properties_add_list(p, "shape", obs_module_text("Source.Shape"),
							OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	for (const char *id : kShapes)
		obs_property_list_add_string(shape, obs_module_text((std::string("Source.Shape.") + id).c_str()), id);
	obs_property_set_modified_callback(shape, shape_changed);
	obs_property_t *viz = obs_properties_add_bool(p, "viz", obs_module_text("Source.Viz"));
	obs_property_set_long_description(viz, obs_module_text("Source.Viz.Tip"));
	obs_property_set_modified_callback(viz, viz_changed);
	obs_property_t *viz_style = obs_properties_add_list(p, "viz_style", obs_module_text("Source.VizStyle"),
							    OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	for (const char *id : kVizStyles)
		obs_property_list_add_string(viz_style, obs_module_text((std::string("Source.VizStyle.") + id).c_str()),
					     id);
	obs_property_t *viz_audio = obs_properties_add_list(p, "viz_audio", obs_module_text("Source.VizAudio"),
							    OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	fill_audio_list(viz_audio);
	obs_property_set_long_description(viz_audio, obs_module_text("Source.VizAudio.Tip"));
	obs_properties_add_button2(p, "skins_open", obs_module_text("Source.SkinsOpen"), skins_open_clicked, data);
	obs_properties_add_button2(p, "skins_refresh", obs_module_text("Source.SkinsRefresh"), skins_refresh_clicked,
				   data);
	obs_property_t *tint = obs_properties_add_list(p, "tint", obs_module_text("Source.Tint"), OBS_COMBO_TYPE_LIST,
						       OBS_COMBO_FORMAT_STRING);
	for (const char *id : kTints)
		obs_property_list_add_string(tint, obs_module_text((std::string("Source.Tint.") + id).c_str()), id);
	obs_properties_add_int_slider(p, "opacity", obs_module_text("Source.Opacity"), 0, 100, 1);
	obs_property_t *custom = obs_properties_add_bool(p, "custom_colors", obs_module_text("Source.CustomColors"));
	obs_property_set_modified_callback(custom, custom_colors_changed);
	obs_properties_add_color(p, "accent", obs_module_text("Source.Accent"));
	obs_properties_add_color(p, "bg_color", obs_module_text("Source.BgColor"));
	obs_properties_add_color(p, "text_color", obs_module_text("Source.TextColor"));
	obs_property_t *bg = obs_properties_add_path(p, "bg_image", obs_module_text("Source.BgImage"), OBS_PATH_FILE,
						     "Images (*.png *.jpg *.jpeg *.gif *.webp *.bmp)", nullptr);
	obs_property_set_modified_callback(bg, bg_image_changed);
	obs_properties_add_button2(p, "bg_clear", obs_module_text("Source.BgClear"), bg_clear_clicked, data);
	obs_property_t *fit = obs_properties_add_list(p, "bg_fit", obs_module_text("Source.BgFit"), OBS_COMBO_TYPE_LIST,
						      OBS_COMBO_FORMAT_STRING);
	for (const char *id : kBgFits)
		obs_property_list_add_string(fit, obs_module_text((std::string("Source.BgFit.") + id).c_str()), id);
	obs_properties_add_int_slider(p, "bg_x", obs_module_text("Source.BgX"), 0, 100, 1);
	obs_properties_add_int_slider(p, "bg_y", obs_module_text("Source.BgY"), 0, 100, 1);
	obs_properties_add_int_slider(p, "bg_zoom", obs_module_text("Source.BgZoom"), 100, 400, 5);

	obs_properties_add_bool(p, "hide_on_pause", obs_module_text("Source.HideOnPause"));
	obs_properties_add_bool(p, "show_progress", obs_module_text("Source.ShowProgress"));
	obs_properties_add_bool(p, "demo", obs_module_text("Source.Demo"));
	obs_properties_add_text(p, "info", obs_module_text("Source.Info"), OBS_TEXT_INFO);
	return p;
}

void register_overlay_source()
{
	obs_source_info info = {};
	info.id = "now_playing_widget";
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW | OBS_SOURCE_DO_NOT_DUPLICATE;
	info.icon_type = OBS_ICON_TYPE_AUDIO_OUTPUT;
	info.get_name = src_get_name;
	info.create = src_create;
	info.destroy = src_destroy;
	info.update = src_update;
	info.get_width = src_width;
	info.get_height = src_height;
	info.video_render = src_render;
	info.video_tick = src_tick;
	info.enum_active_sources = src_enum_sources;
	info.enum_all_sources = src_enum_sources;
	info.get_defaults = src_defaults;
	info.get_properties = src_properties;
	obs_register_source(&info);
}

} // namespace nowplaying

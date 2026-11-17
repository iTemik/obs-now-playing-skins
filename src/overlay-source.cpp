// "VK Music: now playing" source. Wraps a private browser source that shows
// http://127.0.0.1:8765/overlay with options taken from the source properties.
#include "core/overlay-url.hpp"
#include "plugin.hpp"

#include "core/media-util.hpp"

#include <obs-module.h>
#include <plugin-support.h>
#include <util/platform.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>

namespace vkmusic {

struct OverlaySource {
	obs_source_t *self = nullptr;
	obs_source_t *browser = nullptr;
	int bg_id = 0;      // key of this source's background image in State
	int bg_version = 0; // bumped on every reload, so the page fetches the new image
	bool has_bg = false;
	int scale = 1; // the browser renders scale× larger; we draw it back at 1/scale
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

// "theme" since 0.11; before that skin and shape were separate settings.
static Theme source_theme(obs_data_t *s)
{
	if (obs_data_has_user_value(s, "theme") ||
	    !(obs_data_has_user_value(s, "skin") || obs_data_has_user_value(s, "shape")))
		return parse_theme(obs_data_get_string(s, "theme"));
	return parse_theme(theme_id(obs_data_get_string(s, "skin"), obs_data_get_string(s, "shape")));
}

static int source_scale(obs_data_t *s)
{
	int q = (int)obs_data_get_int(s, "quality");
	return q >= 1 && q <= 3 ? q : 2;
}

static std::string build_url(OverlaySource *ctx, obs_data_t *s)
{
	OverlayOptions o;
	o.hide_on_pause = obs_data_get_bool(s, "hide_on_pause");
	o.show_progress = obs_data_get_bool(s, "show_progress");
	o.align_right = strcmp(obs_data_get_string(s, "align"), "right") == 0;
	o.demo = obs_data_get_bool(s, "demo");
	Theme th = source_theme(s);
	o.skin = th.skin;
	o.shape = th.shape;
	o.scale = ctx->scale;
	o.detailed = strcmp(obs_data_get_string(s, "detail"), "rich") == 0;
	// Up to 0.7 only the accent color existed: keep a changed accent working after the update.
	o.custom_colors = obs_data_get_bool(s, "custom_colors") ||
			  (!obs_data_has_user_value(s, "custom_colors") && obs_data_has_user_value(s, "accent"));
	o.accent_abgr = (uint32_t)obs_data_get_int(s, "accent");
	o.background_abgr = (uint32_t)obs_data_get_int(s, "bg_color");
	o.text_abgr = (uint32_t)obs_data_get_int(s, "text_color");
	o.opacity = (int)obs_data_get_int(s, "opacity");
	if (ctx->has_bg) {
		o.background_id = ctx->bg_id;
		o.background_version = ctx->bg_version;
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
	obs_data_set_string(bs, "css",
			    "body { background-color: rgba(0, 0, 0, 0); margin: 0px auto; overflow: hidden; }");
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
	update_background(ctx, settings);
	obs_data_t *bs = obs_data_create();
	fill_browser_settings(ctx, bs, settings);
	ctx->browser = obs_source_create_private("browser_source", "vk-music-overlay-browser", bs);
	obs_data_release(bs);
	if (!ctx->browser)
		obs_log(LOG_ERROR, "browser_source is not available (obs-browser plugin missing?)");
	return ctx;
}

static void src_destroy(void *data)
{
	auto *ctx = static_cast<OverlaySource *>(data);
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
	obs_data_set_default_int(s, "height", 130);
	obs_data_set_default_bool(s, "hide_on_pause", true);
	obs_data_set_default_bool(s, "show_progress", true);
	obs_data_set_default_string(s, "align", "left");
	obs_data_set_default_string(s, "skin", "classic");
	obs_data_set_default_string(s, "detail", "simple");
	obs_data_set_default_string(s, "shape", "rect");
	obs_data_set_default_string(s, "theme", "classic");
	obs_data_set_default_int(s, "quality", 2);
	obs_data_set_default_bool(s, "custom_colors", false);
	obs_data_set_default_int(s, "accent", 0xFFF58727);   // #2787f5 as ABGR
	obs_data_set_default_int(s, "bg_color", 0xFF16100E); // #0e1016
	obs_data_set_default_int(s, "text_color", 0xFFFFFFFF);
	obs_data_set_default_int(s, "opacity", 80);
	obs_data_set_default_string(s, "bg_image", "");
	obs_data_set_default_bool(s, "demo", false);
}

static bool custom_colors_changed(obs_properties_t *p, obs_property_t *, obs_data_t *s)
{
	bool on = obs_data_get_bool(s, "custom_colors");
	for (const char *name : {"accent", "bg_color", "text_color"})
		obs_property_set_visible(obs_properties_get(p, name), on);
	return true;
}

// Picking another shape also picks a fitting source size (only when the shape really changed,
// so a size the user set by hand is kept when the properties are reopened).
static bool shape_changed(obs_properties_t *, obs_property_t *, obs_data_t *s)
{
	std::string shape = source_theme(s).shape;
	const char *last = obs_data_get_string(s, "last_shape");
	if (!*last) {
		obs_data_set_string(s, "last_shape", shape.c_str());
		return false;
	}
	if (shape == last)
		return false;
	Size sz = shape_size(shape);
	obs_data_set_int(s, "width", sz.width);
	obs_data_set_int(s, "height", sz.height);
	obs_data_set_string(s, "last_shape", shape.c_str());
	return true;
}

static obs_properties_t *src_properties(void *)
{
	obs_properties_t *p = obs_properties_create();
	obs_properties_add_int(p, "width", obs_module_text("Source.Width"), 100, 4096, 1);
	obs_properties_add_int(p, "height", obs_module_text("Source.Height"), 50, 2160, 1);

	// One list: every skin in every shape, "Викинги", "Викинги + квадрат", "Викинги + круг", ...
	obs_property_t *theme = obs_properties_add_list(p, "theme", obs_module_text("Source.Theme"),
							OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	for (const char *sk : kSkins) {
		for (const char *sh : kShapes) {
			std::string name = obs_module_text((std::string("Source.Skin.") + sk).c_str());
			if (strcmp(sh, "rect") != 0)
				name += std::string(" + ") +
					obs_module_text((std::string("Source.ShapeShort.") + sh).c_str());
			obs_property_list_add_string(theme, name.c_str(), theme_id(sk, sh).c_str());
		}
	}
	obs_property_set_modified_callback(theme, shape_changed);
	obs_property_t *quality = obs_properties_add_list(p, "quality", obs_module_text("Source.Quality"),
							  OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(quality, obs_module_text("Source.Quality.1"), 1);
	obs_property_list_add_int(quality, obs_module_text("Source.Quality.2"), 2);
	obs_property_list_add_int(quality, obs_module_text("Source.Quality.3"), 3);
	obs_property_t *detail = obs_properties_add_list(p, "detail", obs_module_text("Source.Detail"),
							 OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	obs_property_list_add_string(detail, obs_module_text("Source.Detail.Simple"), "simple");
	obs_property_list_add_string(detail, obs_module_text("Source.Detail.Rich"), "rich");
	obs_properties_add_int_slider(p, "opacity", obs_module_text("Source.Opacity"), 0, 100, 1);
	obs_property_t *custom = obs_properties_add_bool(p, "custom_colors", obs_module_text("Source.CustomColors"));
	obs_property_set_modified_callback(custom, custom_colors_changed);
	obs_properties_add_color(p, "accent", obs_module_text("Source.Accent"));
	obs_properties_add_color(p, "bg_color", obs_module_text("Source.BgColor"));
	obs_properties_add_color(p, "text_color", obs_module_text("Source.TextColor"));
	obs_properties_add_path(p, "bg_image", obs_module_text("Source.BgImage"), OBS_PATH_FILE,
				"Images (*.png *.jpg *.jpeg *.gif *.webp *.bmp)", nullptr);

	obs_properties_add_bool(p, "hide_on_pause", obs_module_text("Source.HideOnPause"));
	obs_properties_add_bool(p, "show_progress", obs_module_text("Source.ShowProgress"));
	obs_property_t *align = obs_properties_add_list(p, "align", obs_module_text("Source.Align"),
							OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	obs_property_list_add_string(align, obs_module_text("Source.Align.Left"), "left");
	obs_property_list_add_string(align, obs_module_text("Source.Align.Right"), "right");
	obs_properties_add_bool(p, "demo", obs_module_text("Source.Demo"));
	obs_properties_add_text(p, "info", obs_module_text("Source.Info"), OBS_TEXT_INFO);
	return p;
}

void register_overlay_source()
{
	obs_source_info info = {};
	info.id = "vk_music_now_playing";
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
	info.enum_active_sources = src_enum_sources;
	info.enum_all_sources = src_enum_sources;
	info.get_defaults = src_defaults;
	info.get_properties = src_properties;
	obs_register_source(&info);
}

} // namespace vkmusic

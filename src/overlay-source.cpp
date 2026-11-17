// "VK Music: now playing" source. Wraps a private browser source that shows
// http://127.0.0.1:8765/overlay with options taken from the source properties.
#include "state.hpp"

#include <obs-module.h>
#include <plugin-support.h>
#include <util/dstr.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace vkmusic {

struct OverlaySource {
	obs_source_t *self = nullptr;
	obs_source_t *browser = nullptr;
};

static std::string build_url(obs_data_t *s)
{
	std::string url = "http://127.0.0.1:" + std::to_string(kPort) + "/overlay?x=1";
	if (!obs_data_get_bool(s, "hide_on_pause"))
		url += "&hideOnPause=0";
	if (!obs_data_get_bool(s, "show_progress"))
		url += "&progress=0";
	if (strcmp(obs_data_get_string(s, "align"), "right") == 0)
		url += "&align=right";
	if (obs_data_get_bool(s, "demo"))
		url += "&demo=1";
	// OBS color property is 0xAABBGGRR
	uint32_t c = (uint32_t)obs_data_get_int(s, "accent");
	char hex[8];
	snprintf(hex, sizeof(hex), "%02x%02x%02x", c & 0xff, (c >> 8) & 0xff, (c >> 16) & 0xff);
	url += "&accent=";
	url += hex;
	return url;
}

static void fill_browser_settings(obs_data_t *bs, obs_data_t *s)
{
	obs_data_set_bool(bs, "is_local_file", false);
	obs_data_set_string(bs, "url", build_url(s).c_str());
	obs_data_set_int(bs, "width", obs_data_get_int(s, "width"));
	obs_data_set_int(bs, "height", obs_data_get_int(s, "height"));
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
	if (!ctx->browser)
		return;
	obs_data_t *bs = obs_data_create();
	fill_browser_settings(bs, settings);
	obs_source_update(ctx->browser, bs);
	obs_data_release(bs);
}

static void *src_create(obs_data_t *settings, obs_source_t *source)
{
	auto *ctx = new OverlaySource;
	ctx->self = source;
	obs_data_t *bs = obs_data_create();
	fill_browser_settings(bs, settings);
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
	delete ctx;
}

static uint32_t src_width(void *data)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	return ctx->browser ? obs_source_get_width(ctx->browser) : 0;
}

static uint32_t src_height(void *data)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	return ctx->browser ? obs_source_get_height(ctx->browser) : 0;
}

static void src_render(void *data, gs_effect_t *)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	if (ctx->browser)
		obs_source_video_render(ctx->browser);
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
	obs_data_set_default_int(s, "accent", 0xFFF58727); // #2787f5 as ABGR
	obs_data_set_default_bool(s, "demo", false);
}

static bool open_userscript(obs_properties_t *, obs_property_t *, void *);

static obs_properties_t *src_properties(void *)
{
	obs_properties_t *p = obs_properties_create();
	obs_properties_add_int(p, "width", obs_module_text("Source.Width"), 100, 4096, 1);
	obs_properties_add_int(p, "height", obs_module_text("Source.Height"), 50, 2160, 1);
	obs_properties_add_bool(p, "hide_on_pause", obs_module_text("Source.HideOnPause"));
	obs_properties_add_bool(p, "show_progress", obs_module_text("Source.ShowProgress"));
	obs_property_t *align = obs_properties_add_list(p, "align", obs_module_text("Source.Align"),
							OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	obs_property_list_add_string(align, obs_module_text("Source.Align.Left"), "left");
	obs_property_list_add_string(align, obs_module_text("Source.Align.Right"), "right");
	obs_properties_add_color(p, "accent", obs_module_text("Source.Accent"));
	obs_properties_add_bool(p, "demo", obs_module_text("Source.Demo"));
	obs_properties_add_button(p, "userscript", obs_module_text("InstallUserscript"), open_userscript);
	obs_properties_add_text(p, "info", obs_module_text("Source.Info"), OBS_TEXT_INFO);
	return p;
}

void open_userscript_page(); // dock.cpp

static bool open_userscript(obs_properties_t *, obs_property_t *, void *)
{
	open_userscript_page();
	return false;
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

// SPDX-License-Identifier: GPL-2.0-or-later
// "Now Playing Widget" source (type id "now_playing_widget"). Wraps a private browser source that shows
// http://127.0.0.1:8765/overlay with options taken from the source properties.
#include "core/audio-viz.hpp"
#include "core/overlay-url.hpp"
#include "core/skins.hpp"
#include "plugin.hpp"

#include "core/media-util.hpp"
#include "core/scene-light.hpp"
#include "scene-sampler.hpp"

#include <obs-module.h>
#include <plugin-support.h>
#include <util/platform.h>

#include <QDesktopServices>
#include <QUrl>

#include <sys/stat.h>

#include <atomic>
#include <map>
#include <set>
#include <memory>
#include <mutex>
#include <vector>
#include <cstdio>
#include <algorithm>
#include <string>

namespace nowplaying {

// The page is always rendered at 3x and drawn back at 1/3, so it stays sharp when the source
// is enlarged in the scene.
constexpr int kRenderScale = 3;

// What the background image was last read from: the file is read again only when one changes.
struct FileStamp {
	std::string path;
	int64_t size = -1; // -1: the file was not found
	int64_t mtime = 0;
	bool operator==(const FileStamp &o) const { return path == o.path && size == o.size && mtime == o.mtime; }
};

struct OverlaySource {
	obs_source_t *self = nullptr;
	obs_source_t *browser = nullptr;
	int source_id = 0;  // key of this source in State (background image) and AudioRegistry
	int bg_version = 0; // bumped on every reload, so the page fetches the new image
	bool has_bg = false;
	FileStamp bg_stamp;
	// Set by "Rescan skins folder": the next update reads the background image again too.
	// Atomic: OBS runs the update of a video source later, on its graphics thread.
	std::atomic<bool> bg_force{true};
	std::string skin_css; // own skin from the skins folder, added to the browser source CSS
	// Built-in skin the page draws and its detailed flag: the theme's own, or the base an own
	// skin is drawn on top of.
	std::string skin = "classic";
	bool detailed = false;
	bool palette = true; // the palette applies (see ResolvedSkin)

	SceneSampler scene_sampler; // graphics thread only

	// Audio visualizer. The analyzer lives as long as the source (the audio callback uses it);
	// it is in AudioRegistry only while the visualizer is on.
	std::shared_ptr<AudioAnalyzer> analyzer = std::make_shared<AudioAnalyzer>();
	std::mutex audio_mutex; // guards the fields below: update (UI thread) and tick (graphics thread)
	bool viz_on = false;
	std::string audio_want; // UUID of the audio source to listen to; "" = Desktop Audio
	// The source the callback is attached to, with a strong reference: a weak one could already be
	// dead (OBS destroys sources later, on another thread) while that source still calls us, and
	// then the callback could not be removed before this context is deleted.
	obs_source_t *audio_src = nullptr;
	float audio_check = 0; // seconds since the attachment was last checked
};

static std::atomic<int> next_source_id{1};

enum class FileRead { Missing, TooLarge, Ok };

// Reads a whole file of at most `max` bytes (UTF-8 path).
static FileRead read_file_limited(const char *path, size_t max, std::string &out)
{
	FILE *f = os_fopen(path, "rb");
	if (!f)
		return FileRead::Missing;
	out.clear();
	char buf[64 * 1024];
	size_t n;
	FileRead result = FileRead::Ok;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
		if (out.size() + n > max) {
			result = FileRead::TooLarge;
			break;
		}
		out.append(buf, n);
	}
	fclose(f);
	return result;
}

// Reads the background image the user picked in the properties. Only this path (chosen in the
// OBS file dialog) is ever read; the HTTP server serves the bytes from memory, by id.
static bool read_image_file(const char *path, std::string &out)
{
	return read_file_limited(path, kMaxCoverBytes, out) == FileRead::Ok && !out.empty();
}

static FileStamp file_stamp(const char *path)
{
	FileStamp st;
	st.path = path ? path : "";
	struct stat info = {};
	if (!st.path.empty() && os_stat(st.path.c_str(), &info) == 0) {
		st.size = (int64_t)info.st_size;
		st.mtime = (int64_t)info.st_mtime;
	}
	return st;
}

// Reads the image only when the path, size or modification time changed (not on every slider
// move in the properties): a new bg_version reloads the browser source.
static void update_background(OverlaySource *ctx, obs_data_t *s)
{
	const char *path = obs_data_get_string(s, "bg_image");
	FileStamp stamp = file_stamp(path);
	if (!ctx->bg_force.exchange(false) && stamp == ctx->bg_stamp)
		return;
	ctx->bg_stamp = std::move(stamp);
	ctx->has_bg = false;
	if (!path || !*path) {
		State::get().remove_background(std::to_string(ctx->source_id));
		return;
	}
	std::string bytes;
	if (!read_image_file(path, bytes)) {
		obs_log(LOG_WARNING, "background image cannot be read or is larger than 10 MB");
		State::get().remove_background(std::to_string(ctx->source_id));
		return;
	}
	if (!State::get().set_background(std::to_string(ctx->source_id), std::move(bytes))) {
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
	if (!ctx->audio_src)
		return;
	// Synchronous: OBS holds its callback lock while calling us, so no call is in flight after this.
	obs_source_remove_audio_capture_callback(ctx->audio_src, audio_captured, ctx);
	obs_source_release(ctx->audio_src);
	ctx->audio_src = nullptr;
}

// Attaches to the wanted source if it is not attached already (it may appear later: the scene
// collection loads sources one by one, the user may add it afterwards, or change the device).
// A source the user removed is let go, so the reference does not keep it alive.
static void sync_audio_locked(OverlaySource *ctx)
{
	obs_source_t *want = ctx->viz_on ? find_audio_source(ctx->audio_want) : nullptr;
	if (want && (!(obs_source_get_output_flags(want) & OBS_SOURCE_AUDIO) || obs_source_removed(want))) {
		obs_source_release(want);
		want = nullptr;
	}
	if (want != ctx->audio_src) {
		detach_audio_locked(ctx);
		if (want) {
			obs_source_add_audio_capture_callback(want, audio_captured, ctx);
			ctx->audio_src = obs_source_get_ref(want);
			obs_log(LOG_INFO, "visualizer listens to \"%s\"", obs_source_get_name(want));
		}
	}
	obs_source_release(want);
}

// After update_skin_css (ctx->skin is the skin the page draws, also for an own skin).
static void update_viz(OverlaySource *ctx, obs_data_t *s)
{
	std::lock_guard<std::mutex> lock(ctx->audio_mutex);
	// a skin without the visualizer (minimal) keeps the setting for when another skin is picked
	ctx->viz_on = obs_data_get_bool(s, "viz") && skin_caps(ctx->skin).viz;
	ctx->audio_want = obs_data_get_string(s, "viz_audio");
	if (ctx->viz_on)
		AudioRegistry::get().set(ctx->source_id, ctx->analyzer);
	else
		AudioRegistry::get().remove(ctx->source_id);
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

// Own skins: .css files in the user's skins folder (OBS config, plugin_config/
// obs-now-playing-skins/skins), the only place they are read from (the plugin's data/skins holds
// the built-in skin folders and the template). Only files directly in it, with names checked by
// is_valid_skin_name, are read. The CSS goes into the browser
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
	return dirs;
}

// Built-in skins: every folder data/skins/<id>/ of the plugin with a skin.css (and art.html for a
// detailed variant). Read once, before the server starts and the sources are created; a folder
// that cannot be used is logged and left out.
void load_builtin_skins()
{
	std::vector<BuiltinSkin> skins;
	char *dir = obs_module_file("skins");
	os_dir_t *d = dir ? os_opendir(dir) : nullptr;
	while (os_dirent *ent = d ? os_readdir(d) : nullptr) {
		std::string id = ent->d_name;
		if (!ent->directory || id == "." || id == "..")
			continue;
		if (!is_builtin_skin_id(id)) {
			if (id[0] != '_' && id[0] != '.')
				obs_log(LOG_WARNING, "skins/%s: not a skin folder name (a-z, 0-9, - and _)",
					id.c_str());
			continue;
		}
		std::string base = std::string(dir) + "/" + id + "/";
		std::string css, art;
		BuiltinSkin s;
		if (read_file_limited((base + "skin.css").c_str(), kMaxSkinBytes + 3, css) != FileRead::Ok ||
		    read_file_limited((base + "art.html").c_str(), kMaxSkinBytes + 3, art) == FileRead::TooLarge ||
		    !make_builtin_skin(id, std::move(css), std::move(art), s)) {
			obs_log(LOG_WARNING, "skins/%s: skin.css is missing or the skin cannot be used", id.c_str());
			continue;
		}
		skins.push_back(std::move(s));
	}
	if (d)
		os_closedir(d);
	bfree(dir);
	obs_log(LOG_INFO, "%zu built-in skins", skins.size());
	set_builtin_skins(std::move(skins));
}

static std::string skin_path(const std::string &dir, const std::string &name)
{
	return dir + "/" + name + ".css";
}

// One skin file. TooLarge also stands for a file clean_skin_css rejects (logged).
static FileRead read_skin_file(const std::string &path, const std::string &name, std::string &css)
{
	// + 3: a UTF-8 BOM is stripped before the size is checked
	FileRead r = read_file_limited(path.c_str(), kMaxSkinBytes + 3, css);
	if (r == FileRead::Missing)
		return r;
	if (r == FileRead::Ok && clean_skin_css(css))
		return FileRead::Ok;
	obs_log(LOG_WARNING, "skin \"%s\" is larger than 256 KB or is not a text file", name.c_str());
	return FileRead::TooLarge;
}

// The first folder that has the file decides: a broken file in the user's folder is not
// replaced by the one shipped with the plugin.
static bool read_skin(const std::string &name, std::string &css)
{
	if (!is_valid_skin_name(name))
		return false;
	for (const std::string &dir : skin_dirs()) {
		FileRead r = read_skin_file(skin_path(dir, name), name, css);
		if (r != FileRead::Missing)
			return r == FileRead::Ok;
	}
	return false;
}

// name -> header of every own skin, user folder first (same choice as read_skin)
static std::map<std::string, SkinMeta> list_skins()
{
	std::map<std::string, SkinMeta> skins;
	std::set<std::string> rejected; // found in an earlier folder but not usable
	for (const std::string &dir : skin_dirs()) {
		os_dir_t *d = os_opendir(dir.c_str());
		if (!d)
			continue;
		while (os_dirent *ent = os_readdir(d)) {
			if (ent->directory)
				continue;
			std::string name = skin_name_from_file(ent->d_name);
			if (name.empty() || skins.count(name) || rejected.count(name))
				continue;
			std::string css;
			FileRead r = read_skin_file(skin_path(dir, name), name, css);
			if (r == FileRead::Ok)
				skins[name] = parse_skin_meta(css, name);
			else if (r == FileRead::TooLarge)
				rejected.insert(name);
		}
		os_closedir(d);
	}
	return skins;
}

// The built-in skin the page draws for a theme: the theme's own, or for an own skin the base
// from its header (classic when the file is missing), with the own skin's CSS.
struct ResolvedSkin {
	std::string skin = "classic";
	bool detailed = false;
	// The palette applies: the skin has it (classic, minimal), and an own skin asks for it with
	// "palette: yes" (other own skins set their own colors).
	bool palette = true;
	std::string css; // own skin only
};

static ResolvedSkin resolve_skin(const Theme &th, bool log_missing)
{
	ResolvedSkin r;
	if (th.own_skin.empty()) {
		r.skin = th.skin;
		r.detailed = th.detailed;
		r.palette = skin_caps(r.skin).palette;
		return r;
	}
	r.palette = false;
	std::string css;
	if (!read_skin(th.own_skin, css)) {
		if (log_missing)
			obs_log(LOG_WARNING, "skin \"%s\" not found in the skins folders", th.own_skin.c_str());
		return r;
	}
	SkinMeta meta = parse_skin_meta(css, th.own_skin);
	r.skin = meta.base;
	r.detailed = meta.detailed;
	r.palette = meta.palette && skin_caps(r.skin).palette;
	r.css = std::move(css);
	return r;
}

static void update_skin_css(OverlaySource *ctx, const Theme &th)
{
	ResolvedSkin r = resolve_skin(th, true);
	ctx->skin = std::move(r.skin);
	ctx->detailed = r.detailed;
	ctx->palette = r.palette;
	ctx->skin_css = std::move(r.css);
}

static Theme source_theme(obs_data_t *s)
{
	return parse_theme(obs_data_get_string(s, "theme"));
}

// What the skin the page draws for these settings can do (for an own skin: its base), so the
// properties show only the settings that have an effect.
static SkinCaps source_caps(obs_data_t *s)
{
	return skin_caps(resolve_skin(source_theme(s), false).skin);
}

static std::string source_shape(obs_data_t *s)
{
	return normalize_shape(obs_data_get_string(s, "shape"));
}

static std::string build_url(OverlaySource *ctx, obs_data_t *s)
{
	OverlayOptions o;
	o.hide_on_pause = obs_data_get_bool(s, "hide_on_pause");
	o.show_progress = obs_data_get_bool(s, "show_progress");
	o.demo = obs_data_get_bool(s, "demo");
	o.skin = ctx->skin; // set by update_skin_css
	o.detailed = ctx->detailed;
	o.shape = source_shape(s);
	o.scale = kRenderScale;
	o.custom_colors = obs_data_get_bool(s, "custom_colors");
	o.accent_abgr = (uint32_t)obs_data_get_int(s, "accent");
	o.background_abgr = (uint32_t)obs_data_get_int(s, "bg_color");
	o.text_abgr = (uint32_t)obs_data_get_int(s, "text_color");
	o.opacity = (int)obs_data_get_int(s, "opacity");
	o.palette = ctx->palette ? obs_data_get_string(s, "palette") : ""; // set by update_skin_css
	o.lang = obs_get_locale() ? obs_get_locale() : "";
	if (obs_data_get_bool(s, "viz")) {
		o.viz = obs_data_get_string(s, "viz_style");
		o.viz_id = ctx->source_id;
	}
	o.scene_id = ctx->source_id;
	if (ctx->has_bg) {
		o.background_id = ctx->source_id;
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
	obs_data_set_string(bs, "url", server_running() ? build_url(ctx, s).c_str() : "about:blank");
	obs_data_set_int(bs, "width", obs_data_get_int(s, "width") * kRenderScale);
	obs_data_set_int(bs, "height", obs_data_get_int(s, "height") * kRenderScale);
	obs_data_set_bool(bs, "reroute_audio", false);
	obs_data_set_bool(bs, "shutdown", false);
	std::string css = "body { background-color: rgba(0, 0, 0, 0); margin: 0px auto; overflow: hidden; }";
	if (!ctx->skin_css.empty())
		css += "\n/* own skin */\n" + ctx->skin_css;
	obs_data_set_string(bs, "css", css.c_str());
}

static const char *src_get_name(void *)
{
	return obs_module_text("Source.Name");
}

// The steps shared by create and update, in this order (update_viz needs the skin).
static void apply_settings(OverlaySource *ctx, obs_data_t *settings)
{
	update_background(ctx, settings);
	update_skin_css(ctx, source_theme(settings));
	update_viz(ctx, settings);
}

static void src_update(void *data, obs_data_t *settings)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	apply_settings(ctx, settings);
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
	ctx->source_id = next_source_id++;
	SceneLightRegistry::get().set(ctx->source_id, SceneLight{});
	apply_settings(ctx, settings);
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
		AudioRegistry::get().remove(ctx->source_id);
	}
	obs_source_release(ctx->browser);
	SceneLightRegistry::get().remove(ctx->source_id);
	State::get().remove_background(std::to_string(ctx->source_id));
	delete ctx;
}

static uint32_t src_width(void *data)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	return ctx->browser ? obs_source_get_width(ctx->browser) / (uint32_t)kRenderScale : 0;
}

static uint32_t src_height(void *data)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	return ctx->browser ? obs_source_get_height(ctx->browser) / (uint32_t)kRenderScale : 0;
}

static void src_render(void *data, gs_effect_t *)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	if (!ctx->browser)
		return;
	ctx->scene_sampler.sample(ctx->source_id, src_width(ctx), src_height(ctx));
	// The page is rendered kRenderScale× larger; drawing it scaled down keeps the detail when the
	// scene item is enlarged (the GPU samples the bigger texture).
	gs_matrix_push();
	gs_matrix_scale3f(1.0f / (float)kRenderScale, 1.0f / (float)kRenderScale, 1.0f);
	obs_source_video_render(ctx->browser);
	gs_matrix_pop();
}

static void src_enum_sources(void *data, obs_source_enum_proc_t cb, void *param)
{
	auto *ctx = static_cast<OverlaySource *>(data);
	if (ctx->browser)
		cb(ctx->self, ctx->browser, param);
}

// The defaults of the overlay options (overlay-url.hpp), so the two cannot drift apart.
static void src_defaults(obs_data_t *s)
{
	const OverlayOptions o;
	const Size size = shape_size(o.shape);
	obs_data_set_default_int(s, "width", size.width);
	obs_data_set_default_int(s, "height", size.height);
	obs_data_set_default_bool(s, "hide_on_pause", o.hide_on_pause);
	obs_data_set_default_bool(s, "show_progress", o.show_progress);
	obs_data_set_default_string(s, "shape", o.shape.c_str());
	obs_data_set_default_string(s, "theme", theme_id(o.skin, o.detailed).c_str());
	obs_data_set_default_bool(s, "custom_colors", o.custom_colors);
	obs_data_set_default_int(s, "accent", o.accent_abgr);
	obs_data_set_default_int(s, "bg_color", o.background_abgr);
	obs_data_set_default_int(s, "text_color", o.text_abgr);
	obs_data_set_default_int(s, "opacity", o.opacity);
	obs_data_set_default_string(s, "bg_image", "");
	obs_data_set_default_string(s, "bg_fit", o.bg_fit.c_str());
	obs_data_set_default_int(s, "bg_x", o.bg_x);
	obs_data_set_default_int(s, "bg_y", o.bg_y);
	obs_data_set_default_int(s, "bg_zoom", o.bg_zoom);
	obs_data_set_default_string(s, "palette", o.palette.c_str());
	obs_data_set_default_bool(s, "demo", o.demo);
	obs_data_set_default_bool(s, "viz", false);
	obs_data_set_default_string(s, "viz_style", kVizStyles[0]);
	obs_data_set_default_string(s, "viz_audio", "");
}

static bool viz_changed(obs_properties_t *p, obs_property_t *, obs_data_t *s)
{
	bool on = obs_data_get_bool(s, "viz");
	for (const char *name : {"viz_style", "viz_audio"})
		obs_property_set_visible(obs_properties_get(p, name), on && source_caps(s).viz);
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

// The Palette list only where the palette applies (ResolvedSkin::palette), and not with own colors
// (they replace the accent, card and text the palette sets).
static void update_palette_visible(obs_properties_t *p, obs_data_t *s)
{
	bool visible = resolve_skin(source_theme(s), false).palette && !obs_data_get_bool(s, "custom_colors");
	obs_property_set_visible(obs_properties_get(p, "palette"), visible);
}

static bool custom_colors_changed(obs_properties_t *p, obs_property_t *, obs_data_t *s)
{
	bool on = obs_data_get_bool(s, "custom_colors");
	for (const char *name : {"accent", "bg_color", "text_color"})
		obs_property_set_visible(obs_properties_get(p, name), on);
	update_palette_visible(p, s);
	return true;
}

// The image layout settings only matter when an image is set.
static bool bg_image_changed(obs_properties_t *p, obs_property_t *, obs_data_t *s)
{
	bool on = *obs_data_get_string(s, "bg_image") != '\0';
	for (const char *name : {"bg_x", "bg_y", "bg_zoom", "bg_clear"})
		obs_property_set_visible(obs_properties_get(p, name), on);
	// one-line skins (minimal) always fill the card and pan with zoom and the offsets
	obs_property_set_visible(obs_properties_get(p, "bg_fit"), on && source_caps(s).shape);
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

// Browser source size of a skin without shapes (minimal), from its header.
static Size strip_size(obs_data_t *s)
{
	auto skins = builtin_skins();
	const BuiltinSkin *b = find_builtin_skin(*skins, resolve_skin(source_theme(s), false).skin);
	return b && b->size.width > 0 ? b->size : shape_size("rect");
}

// Picking another shape also picks a fitting source size (only when the shape really changed,
// so a size the user set by hand is kept when the properties are reopened).
static bool theme_changed(obs_properties_t *p, obs_property_t *, obs_data_t *s)
{
	// Only the settings the skin (for an own skin: its base) uses: the palette belongs to classic
	// and minimal (own skins only with "palette: yes"; hidden with own colors); minimal is one line, no shape or visualizer.
	const SkinCaps caps = source_caps(s);
	update_palette_visible(p, s);
	bg_image_changed(p, nullptr, s);
	obs_property_set_visible(obs_properties_get(p, "shape"), caps.shape);
	obs_property_set_visible(obs_properties_get(p, "viz"), caps.viz);
	bool viz = obs_data_get_bool(s, "viz");
	for (const char *name : {"viz_style", "viz_audio"})
		obs_property_set_visible(obs_properties_get(p, name), viz && caps.viz);
	// Switching to or from a skin without shapes (minimal, also as an own skin's base) picks a
	// fitting size, once (not every time the dialog opens). The setting keeps its old name.
	bool minimal = !caps.shape;
	if (!obs_data_has_user_value(s, "last_minimal")) {
		obs_data_set_bool(s, "last_minimal", minimal);
		return true;
	}
	if (minimal != obs_data_get_bool(s, "last_minimal")) {
		Size sz = minimal ? strip_size(s) : shape_size(source_shape(s), viz);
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
	if (shape == last || !source_caps(s).shape)
		return true;
	Size sz = shape_size(shape, obs_data_get_bool(s, "viz"));
	obs_data_set_int(s, "width", sz.width);
	obs_data_set_int(s, "height", sz.height);
	obs_data_set_string(s, "last_shape", shape.c_str());
	return true;
}

// "Classic", "Classic+", "Vikings", "Vikings+", ... (the built-in skin folders, by `order`), then
// the own skins found in the skins folders, "Own: Neon", ... ("+" = detailed: ornaments, art,
// animation). A built-in skin's name is Source.Skin.<id> from the locale files when there is one,
// otherwise the `name` in its header.
static void fill_theme_list(obs_property_t *list)
{
	obs_property_list_clear(list);
	for (const BuiltinSkin &sk : *builtin_skins())
		for (bool detailed : {false, true}) {
			if (detailed && !sk.caps.detailed)
				continue;
			const char *text = nullptr;
			std::string name = obs_module_get_string(("Source.Skin." + sk.id).c_str(), &text) ? text
													  : sk.title;
			if (detailed)
				name += "+";
			obs_property_list_add_string(list, name.c_str(), theme_id(sk.id, detailed).c_str());
		}
	for (const auto &[name, meta] : list_skins())
		obs_property_list_add_string(list,
					     (std::string(obs_module_text("Source.OwnSkin")) + meta.title).c_str(),
					     own_theme_id(name).c_str());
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
	fill_theme_list(obs_properties_get(p, "theme"));
	ctx->bg_force = true; // OBS calls src_update with the current settings
	obs_source_update(ctx->self, nullptr);
	return true;
}

// A list of ids (kShapes, ...) shown with their texts "<label_key>.<id>" from the locale files.
template<class List>
static obs_property_t *add_id_list(obs_properties_t *p, const char *name, const char *label_key, const List &ids)
{
	obs_property_t *list = obs_properties_add_list(p, name, obs_module_text(label_key), OBS_COMBO_TYPE_LIST,
						       OBS_COMBO_FORMAT_STRING);
	for (const char *id : ids)
		obs_property_list_add_string(list, obs_module_text((std::string(label_key) + "." + id).c_str()), id);
	return list;
}

static obs_properties_t *src_properties(void *data)
{
	obs_properties_t *p = obs_properties_create();
	obs_properties_add_int(p, "width", obs_module_text("Source.Width"), 100, 4096, 1);
	obs_properties_add_int(p, "height", obs_module_text("Source.Height"), 50, 2160, 1);

	obs_property_t *theme = obs_properties_add_list(p, "theme", obs_module_text("Source.Theme"),
							OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	fill_theme_list(theme);
	obs_property_set_modified_callback(theme, theme_changed);
	obs_property_set_long_description(theme, obs_module_text("Source.Theme.Tip"));
	obs_property_t *shape = add_id_list(p, "shape", "Source.Shape", kShapes);
	obs_property_set_modified_callback(shape, shape_changed);
	obs_property_t *viz = obs_properties_add_bool(p, "viz", obs_module_text("Source.Viz"));
	obs_property_set_long_description(viz, obs_module_text("Source.Viz.Tip"));
	obs_property_set_modified_callback(viz, viz_changed);
	add_id_list(p, "viz_style", "Source.VizStyle", kVizStyles);
	obs_property_t *viz_audio = obs_properties_add_list(p, "viz_audio", obs_module_text("Source.VizAudio"),
							    OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	fill_audio_list(viz_audio);
	obs_property_set_long_description(viz_audio, obs_module_text("Source.VizAudio.Tip"));
	obs_properties_add_button2(p, "skins_open", obs_module_text("Source.SkinsOpen"), skins_open_clicked, data);
	obs_properties_add_button2(p, "skins_refresh", obs_module_text("Source.SkinsRefresh"), skins_refresh_clicked,
				   data);
	add_id_list(p, "palette", "Source.Palette", kPalette);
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
	add_id_list(p, "bg_fit", "Source.BgFit", kBgFits);
	obs_properties_add_int_slider(p, "bg_x", obs_module_text("Source.BgX"), 0, 100, 1);
	obs_properties_add_int_slider(p, "bg_y", obs_module_text("Source.BgY"), 0, 100, 1);
	obs_properties_add_int_slider(p, "bg_zoom", obs_module_text("Source.BgZoom"), 100, 1000, 5);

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

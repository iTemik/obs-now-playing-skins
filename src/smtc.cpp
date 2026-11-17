// Windows media sessions (System Media Transport Controls).
//
// Browsers (Chrome, Edge, Firefox) publish the tab's Media Session there, and so do
// desktop players (Spotify, Yandex Music). This is what the Windows media flyout shows.
// Reading it lets the plugin work without the userscript: title, artist, album, cover,
// play state, position, and play/pause/next/prev. Search needs the userscript.
//
// Each session becomes a "tab" in State with id "sys:<AppUserModelId>" and "native": true.
#include "state.hpp"

#include <obs-module.h>
#include <plugin-support.h>

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <thread>

namespace vkmusic {

using namespace winrt::Windows::Media::Control;
using winrt::Windows::Storage::Streams::DataReader;

static std::thread worker;
static std::atomic<bool> running{false};

struct AppInfo {
	std::string service;      // vk | yandex | spotify | browser | other
	std::string service_name; // shown to viewers; empty for browsers (the site is unknown)
	std::string app;          // shown in the dock
};

static std::string lower(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
	return s;
}

static AppInfo app_info(const std::string &aumid)
{
	std::string a = lower(aumid);
	if (a.find("spotify") != std::string::npos)
		return {"spotify", "Spotify", "Spotify"};
	if (a.find("yandex") != std::string::npos && a.find("music") != std::string::npos)
		return {"yandex", "Яндекс Музыка", "Яндекс Музыка"};
	if (a.find("chrome") != std::string::npos)
		return {"browser", "", "Google Chrome"};
	if (a.find("msedge") != std::string::npos || a.find("microsoftedge") != std::string::npos)
		return {"browser", "", "Microsoft Edge"};
	if (a.find("firefox") != std::string::npos || a.find("308046b0af4a39cb") != std::string::npos)
		return {"browser", "", "Firefox"};
	if (a.find("yandex") != std::string::npos || a.find("browser") != std::string::npos)
		return {"browser", "", "Яндекс Браузер"};
	if (a.find("opera") != std::string::npos)
		return {"browser", "", "Opera"};
	return {"other", "", aumid};
}

static std::string url_encode(const std::string &s)
{
	static const char *hex = "0123456789ABCDEF";
	std::string out;
	for (unsigned char c : s) {
		if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
			out += (char)c;
		} else {
			out += '%';
			out += hex[c >> 4];
			out += hex[c & 15];
		}
	}
	return out;
}

static double seconds(winrt::Windows::Foundation::TimeSpan t)
{
	return std::chrono::duration<double>(t).count();
}

static void exec_commands(const GlobalSystemMediaTransportControlsSession &s, const std::string &json)
{
	obs_data_t *d = obs_data_create_from_json(json.c_str());
	if (!d)
		return;
	obs_data_array_t *arr = obs_data_get_array(d, "commands");
	size_t n = arr ? obs_data_array_count(arr) : 0;
	for (size_t i = 0; i < n; i++) {
		obs_data_t *c = obs_data_array_item(arr, i);
		std::string a = obs_data_get_string(c, "action");
		obs_data_release(c);
		try {
			if (a == "play")
				s.TryPlayAsync().get();
			else if (a == "pause")
				s.TryPauseAsync().get();
			else if (a == "toggle")
				s.TryTogglePlayPauseAsync().get();
			else if (a == "next")
				s.TrySkipNextAsync().get();
			else if (a == "prev")
				s.TrySkipPreviousAsync().get();
			else if (a == "search")
				obs_log(LOG_INFO, "search needs the userscript (Windows media sessions cannot search)");
		} catch (...) {
			obs_log(LOG_WARNING, "media command '%s' failed", a.c_str());
		}
	}
	obs_data_array_release(arr);
	obs_data_release(d);
}

struct SessionCache {
	std::string key; // title|artist|album: re-read the cover only when it changes
	int cover_version = 0;
	bool has_cover = false;
	std::string sent; // last published title/state: paused sessions are re-sent only on change
};

static void read_cover(const GlobalSystemMediaTransportControlsSessionMediaProperties &props,
		       const std::string &id, SessionCache &cache)
{
	cache.has_cover = false;
	try {
		auto thumb = props.Thumbnail();
		if (!thumb)
			return;
		auto stream = thumb.OpenReadAsync().get();
		uint64_t size = stream.Size();
		if (size == 0 || size > 10 * 1024 * 1024)
			return;
		DataReader reader(stream);
		reader.LoadAsync((uint32_t)size).get();
		std::string bytes((size_t)size, '\0');
		reader.ReadBytes(winrt::array_view<uint8_t>((uint8_t *)bytes.data(), (uint8_t *)bytes.data() + size));
		State::get().set_cover(id, std::move(bytes), winrt::to_string(stream.ContentType()));
		cache.cover_version++;
		cache.has_cover = true;
	} catch (...) {
		// no cover for this track
	}
}

static void publish(const GlobalSystemMediaTransportControlsSession &s, const std::string &id,
		    const std::string &aumid, SessionCache &cache)
{
	auto props = s.TryGetMediaPropertiesAsync().get();
	std::string title = winrt::to_string(props.Title());
	if (title.empty()) {
		State::get().remove_tab(id);
		cache = SessionCache{};
		return;
	}
	std::string artist = winrt::to_string(props.Artist());
	std::string album = winrt::to_string(props.AlbumTitle());

	std::string key = title + "|" + artist + "|" + album;
	if (key != cache.key) {
		cache.key = key;
		read_cover(props, id, cache);
	}

	auto pb = s.GetPlaybackInfo().PlaybackStatus();
	const char *status = pb == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing  ? "playing"
			     : pb == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Paused ? "paused"
												       : "stopped";

	double pos = 0, dur = 0;
	try {
		auto tl = s.GetTimelineProperties();
		dur = seconds(tl.EndTime() - tl.StartTime());
		pos = seconds(tl.Position() - tl.StartTime());
		if (dur > 0 && strcmp(status, "playing") == 0) {
			auto age = winrt::clock::now() - tl.LastUpdatedTime();
			if (age.count() > 0)
				pos += seconds(age);
		}
		if (dur <= 0)
			pos = 0;
		else
			pos = std::clamp(pos, 0.0, dur);
	} catch (...) {
	}

	AppInfo app = app_info(aumid);
	std::string cover;
	if (cache.has_cover)
		cover = "http://127.0.0.1:" + std::to_string(kPort) + "/cover?tab=" + url_encode(id) +
			"&v=" + std::to_string(cache.cover_version);

	// Playing: send every second (position, liveness). Paused/stopped: only on change, so an
	// idle player does not look "most recent" compared with a paused browser tab.
	std::string sent = key + "|" + status + "|" + cover;
	if (sent == cache.sent && strcmp(status, "playing") != 0)
		return;
	cache.sent = sent;

	obs_data_t *d = obs_data_create();
	obs_data_set_string(d, "title", title.c_str());
	obs_data_set_string(d, "artist", artist.c_str());
	obs_data_set_string(d, "album", album.c_str());
	obs_data_set_string(d, "cover", cover.c_str());
	obs_data_set_string(d, "status", status);
	obs_data_set_double(d, "position", pos);
	obs_data_set_double(d, "duration", dur);
	obs_data_set_string(d, "service", app.service.c_str());
	obs_data_set_string(d, "serviceName", app.service_name.c_str());
	obs_data_set_string(d, "app", app.app.c_str());
	obs_data_set_string(d, "tabId", id.c_str());
	obs_data_set_bool(d, "native", true);
	State::get().set_track_json(obs_data_get_json(d));
	obs_data_release(d);
}

static void run()
{
	winrt::init_apartment(winrt::apartment_type::multi_threaded);
	std::map<std::string, SessionCache> cache;
	std::set<std::string> published;
	try {
		auto mgr = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
		obs_log(LOG_INFO, "Windows media sessions: connected");
		int64_t next_meta = 0;
		while (running) {
			int64_t now = State::now_ms();
			bool enabled = State::get().system_media();
			std::set<std::string> seen;
			if (enabled) {
				for (auto const &s : mgr.GetSessions()) {
					std::string aumid = winrt::to_string(s.SourceAppUserModelId());
					std::string id = "sys:" + aumid;
					seen.insert(id);
					exec_commands(s, State::get().pop_commands_json(id, false));
					if (now >= next_meta) {
						try {
							publish(s, id, aumid, cache[id]);
							published.insert(id);
						} catch (...) {
						}
					}
				}
			}
			if (now >= next_meta) {
				next_meta = now + 1000;
				for (auto it = published.begin(); it != published.end();) {
					if (!seen.count(*it)) {
						State::get().remove_tab(*it);
						cache.erase(*it);
						it = published.erase(it);
					} else {
						++it;
					}
				}
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(250));
		}
	} catch (winrt::hresult_error const &e) {
		obs_log(LOG_WARNING, "Windows media sessions unavailable: %s", winrt::to_string(e.message()).c_str());
	} catch (...) {
		obs_log(LOG_WARNING, "Windows media sessions unavailable");
	}
	for (auto &id : published)
		State::get().remove_tab(id);
	winrt::uninit_apartment();
}

void start_system_media()
{
	if (running)
		return;
	running = true;
	worker = std::thread(run);
}

void stop_system_media()
{
	running = false;
	if (worker.joinable())
		worker.join();
}

} // namespace vkmusic

#else // not Windows: no system media sessions (the userscript still works)

namespace vkmusic {
void start_system_media() {}
void stop_system_media() {}
} // namespace vkmusic

#endif

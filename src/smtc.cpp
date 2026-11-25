// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Windows media sessions (System Media Transport Controls).
//
// Browsers (Chrome, Edge, Firefox) publish the tab's Media Session there, and so do
// desktop players (Spotify, Yandex Music). This is what the Windows media flyout shows.
// From it the plugin gets title, artist, album, cover, play state, position, and sends
// play/pause/next/prev. Nothing has to be installed in the browser.
//
// Each session becomes a player in State with id "sys:<AppUserModelId>".
#include "core/media-util.hpp"
#include "plugin.hpp"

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

#include <atomic>
#include <chrono>
#include <map>
#include <set>
#include <string>
#include <thread>

namespace nowplaying {

using namespace winrt::Windows::Media::Control;
using winrt::Windows::Storage::Streams::DataReader;

static std::thread worker;
static std::atomic<bool> running{false};

// Every WinRT call below goes to another process (the player app). A hung app must not freeze
// this thread forever, or OBS would hang on exit in stop_system_media(): wait at most kCallTimeout.
constexpr auto kCallTimeout = std::chrono::seconds(2);

template<typename Op> static auto wait_result(Op const &op)
{
	if (op.wait_for(kCallTimeout) != winrt::Windows::Foundation::AsyncStatus::Completed) {
		try {
			op.Cancel();
		} catch (...) {
		}
		throw winrt::hresult_error(E_ABORT, L"timed out");
	}
	return op.GetResults();
}

// Cover URL version, unique across all players and reconnects: a new cover never gets the URL
// of an image the browser source has already shown.
static std::atomic<uint64_t> cover_version{0};

static double seconds(winrt::Windows::Foundation::TimeSpan t)
{
	return std::chrono::duration<double>(t).count();
}

static void exec_commands(const GlobalSystemMediaTransportControlsSession &s, const std::vector<Command> &cmds)
{
	for (Command c : cmds) {
		try {
			switch (c) {
			case Command::Play:
				wait_result(s.TryPlayAsync());
				break;
			case Command::Pause:
				wait_result(s.TryPauseAsync());
				break;
			case Command::Toggle:
				wait_result(s.TryTogglePlayPauseAsync());
				break;
			case Command::Next:
				wait_result(s.TrySkipNextAsync());
				break;
			case Command::Prev:
				wait_result(s.TrySkipPreviousAsync());
				break;
			}
		} catch (...) {
			obs_log(LOG_WARNING, "media command '%s' failed", command_name(c));
		}
	}
}

struct SessionCache {
	std::string key; // title|artist|album: re-read the cover only when it changes
	// Players often publish the new title first and the thumbnail a moment later, so the cover
	// is read again on the next few polls after a track change.
	int cover_reads_left = 0;
	size_t cover_hash = 0;
	uint64_t cover_version = 0;
	bool has_cover = false;
	std::string sent; // last published title/state: paused sessions are re-sent only on change
};

static void read_cover(const GlobalSystemMediaTransportControlsSessionMediaProperties &props, const std::string &id,
		       SessionCache &cache)
{
	try {
		auto thumb = props.Thumbnail();
		if (!thumb) {
			cache.has_cover = false;
			return;
		}
		auto stream = wait_result(thumb.OpenReadAsync());
		uint64_t size = stream.Size();
		if (size == 0 || size > kMaxCoverBytes)
			return;
		DataReader reader(stream);
		uint32_t loaded = wait_result(reader.LoadAsync((uint32_t)size));
		std::string bytes((size_t)loaded, '\0');
		reader.ReadBytes(winrt::array_view<uint8_t>((uint8_t *)bytes.data(), (uint8_t *)bytes.data() + loaded));
		size_t hash = std::hash<std::string>{}(bytes);
		if (cache.has_cover && hash == cache.cover_hash)
			return; // same image as before
		// The bytes decide the content type (State sniffs them); the reported type is ignored.
		cache.has_cover = State::get().set_cover(id, std::move(bytes));
		if (cache.has_cover) {
			cache.cover_hash = hash;
			cache.cover_version = ++cover_version;
		}
	} catch (...) {
		// no cover for this track
	}
}

static void publish(const GlobalSystemMediaTransportControlsSession &s, const std::string &id, const std::string &aumid,
		    SessionCache &cache)
{
	auto props = wait_result(s.TryGetMediaPropertiesAsync());
	TrackInfo t;
	t.title = winrt::to_string(props.Title());
	if (t.title.empty()) {
		State::get().remove_player(id);
		cache = SessionCache{};
		return;
	}
	t.artist = winrt::to_string(props.Artist());
	t.album = winrt::to_string(props.AlbumTitle());

	std::string key = t.title + "|" + t.artist + "|" + t.album;
	if (key != cache.key) {
		cache.key = key;
		cache.has_cover = false; // the old cover is not shown for the new track
		cache.cover_reads_left = 3;
	}
	if (cache.cover_reads_left > 0) {
		cache.cover_reads_left--;
		read_cover(props, id, cache);
	}

	auto pb = s.GetPlaybackInfo().PlaybackStatus();
	t.status = pb == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing  ? "playing"
		   : pb == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Paused ? "paused"
											   : "stopped";
	bool playing = t.status == "playing";

	try {
		auto tl = s.GetTimelineProperties();
		double start = seconds(tl.StartTime());
		double end = seconds(tl.EndTime());
		double age = seconds(winrt::clock::now() - tl.LastUpdatedTime());
		t.duration = end > start ? end - start : 0;
		t.position = timeline_position(start, end, seconds(tl.Position()), age, playing);
	} catch (...) {
	}

	AppInfo app = app_info(aumid);
	t.service_name = app.service_name;
	t.app = app.app;
	if (cache.has_cover)
		t.cover = "/cover?player=" + url_encode(id) + "&v=" + std::to_string(cache.cover_version);

	// Playing: send every second (position, liveness). Paused/stopped: only on change, so an
	// idle player does not look "most recent" compared with a paused browser tab.
	std::string sent = key + "|" + t.status + "|" + t.cover;
	if (sent == cache.sent && !playing)
		return;
	cache.sent = sent;
	State::get().set_track(id, t);
}

// One connection to the session manager; returns when `running` goes false or the manager fails.
static void poll_sessions(std::map<std::string, SessionCache> &cache, std::set<std::string> &published)
{
	auto mgr = wait_result(GlobalSystemMediaTransportControlsSessionManager::RequestAsync());
	obs_log(LOG_INFO, "Windows media sessions: connected");
	int64_t next_meta = 0;
	while (running) {
		int64_t now = State::now_ms();
		std::set<std::string> seen;
		for (auto const &s : mgr.GetSessions()) {
			std::string aumid = winrt::to_string(s.SourceAppUserModelId());
			std::string id = kPlayerIdPrefix + aumid;
			seen.insert(id);
			exec_commands(s, State::get().pop_commands(id));
			if (now >= next_meta) {
				try {
					publish(s, id, aumid, cache[id]);
					published.insert(id);
				} catch (...) {
					// this session is closing or busy; try again next second
				}
			}
		}
		if (now >= next_meta) {
			next_meta = now + 1000;
			for (auto it = published.begin(); it != published.end();) {
				if (!seen.count(*it)) {
					State::get().remove_player(*it);
					cache.erase(*it);
					it = published.erase(it);
				} else {
					++it;
				}
			}
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(250));
	}
}

static void run()
{
	winrt::init_apartment(winrt::apartment_type::multi_threaded);
	std::map<std::string, SessionCache> cache;
	std::set<std::string> published;
	int failures = 0;
	while (running) {
		try {
			poll_sessions(cache, published);
		} catch (winrt::hresult_error const &e) {
			if (failures++ < 3)
				obs_log(LOG_WARNING, "Windows media sessions unavailable: %s",
					winrt::to_string(e.message()).c_str());
		} catch (...) {
			if (failures++ < 3)
				obs_log(LOG_WARNING, "Windows media sessions unavailable");
		}
		// Reconnect after an error (e.g. Explorer restarted), without spinning.
		for (int i = 0; running && i < 20; i++)
			std::this_thread::sleep_for(std::chrono::milliseconds(250));
	}
	for (auto &id : published)
		State::get().remove_player(id);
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

} // namespace nowplaying

#else // not Windows: no media sessions; the plugin only serves the overlay (used for tests)

namespace nowplaying {
void start_system_media() {}
void stop_system_media() {}
} // namespace nowplaying

#endif

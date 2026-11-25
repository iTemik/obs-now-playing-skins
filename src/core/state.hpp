// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Shared state between the Windows media poller, the HTTP server (overlay), and the dock.
// No libobs / Qt / WinRT here, so it is unit tested on any OS (tests/).
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace nowplaying {

constexpr int kPort = 8765;

// Player ids are "sys:<AppUserModelId>" (Windows media sessions, src/smtc.cpp).
constexpr const char *kPlayerIdPrefix = "sys:";
// The app part of a player id ("sys:Spotify.exe" -> "Spotify.exe"); `id` itself without the prefix.
std::string player_id_app(const std::string &id);

struct TrackInfo {
	std::string title;
	std::string artist;
	std::string album;
	std::string cover;        // same-origin URL "/cover?player=...&v=N", or empty
	std::string status;       // playing | paused | stopped
	std::string service_name; // shown to viewers: "Spotify", "Yandex Music"; empty for browsers
	std::string app;          // player app: "Google Chrome", "Spotify", ...
	double position = 0;
	double duration = 0;
};

enum class Command { Play, Pause, Toggle, Next, Prev };

// Players seen in Windows media sessions (id "sys:<AppUserModelId>").
// Which one is shown and receives the dock buttons:
//   choice "auto" - a playing player wins over paused ones; among playing ones the one
//                 started most recently; if nothing plays, the last one that changed.
//   choice "<player id>" - only that player (pinned in the dock).
// Players marked "hidden" are skipped in "auto" (e.g. a browser that plays YouTube).
// Pinning an hidden player still shows it: an explicit choice wins.
class State {
public:
	using Clock = std::function<int64_t()>;

	explicit State(Clock clock = &State::now_ms);
	static State &get();

	// From the media poller. An empty id or title is ignored.
	void set_track(const std::string &id, const TrackInfo &t);
	void remove_player(const std::string &id);

	// For HTTP GET /api/state (overlay): {"now":..,"receivedAt":..,"track":{..}|null}
	std::string state_json();
	// Snapshot of the selected player (dock). Empty title when nothing is selected.
	TrackInfo track();
	// Players currently known: (id, app name), for the dock's source list.
	std::vector<std::pair<std::string, std::string>> players();

	// Dock buttons -> queue -> the media poller executes them on the selected player.
	// Commands expire after kCommandTtlMs, so a click is not replayed minutes later when a
	// pinned player starts.
	void push_command(Command c);
	std::vector<Command> pop_commands(const std::string &id);

	// Stores the cover if the bytes are a known image format; returns false otherwise.
	bool set_cover(const std::string &id, std::string bytes);
	bool get_cover(const std::string &id, std::string &bytes, std::string &type);

	// Background images chosen in the overlay source properties, one per source (`id`).
	// Stored only if the bytes are a known image format; the HTTP server never reads files.
	bool set_background(const std::string &id, std::string bytes);
	bool get_background(const std::string &id, std::string &bytes, std::string &type);
	void remove_background(const std::string &id);

	std::string player_choice();
	// "auto" or a player id; anything else becomes "auto". Returns true if it changed.
	bool set_player_choice(const std::string &choice);
	static std::string normalize_player_choice(const std::string &choice);

	// Players hidden from "auto". Only valid player ids ("sys:...") are kept, at most kMaxHidden.
	std::vector<std::string> hidden();
	bool is_hidden(const std::string &id);
	// Returns true if the set changed.
	bool set_hidden(const std::string &id, bool hidden);
	void set_hidden_list(const std::vector<std::string> &ids);

	static int64_t now_ms();

	static constexpr int64_t kPlayingStaleMs = 10000;
	static constexpr int64_t kCommandTtlMs = 3000;
	static constexpr size_t kMaxQueue = 20;
	static constexpr size_t kMaxPlayers = 64;
	static constexpr size_t kMaxHidden = 64;

private:
	struct Player {
		TrackInfo track;
		int64_t received_at = 0;
		int64_t play_started_at = 0;
	};
	// Shared, so a reader copies only the pointer under the lock and the bytes after it.
	struct Image {
		std::shared_ptr<const std::string> bytes;
		std::string type;
	};
	using Images = std::map<std::string, Image>;
	struct Queued {
		Command cmd;
		int64_t at;
	};

	// Caller holds mtx. Returns nullptr if no player matches.
	const Player *selected_locked(int64_t now, std::string *id = nullptr) const;
	// Playing and reported recently.
	static bool is_live(const Player &p, int64_t now);
	// Shared by covers and backgrounds. At most kMaxPlayers images; a new one still fits if its id
	// is a known player (`player_ids`, covers) or already has an image (backgrounds).
	bool set_image(Images &images, const std::string &id, std::string bytes, bool player_ids);
	bool get_image(const Images &images, const std::string &id, std::string &bytes, std::string &type);

	Clock clock_;
	std::mutex mtx;
	std::map<std::string, Player> players_;
	Images covers_;
	Images backgrounds_;
	std::string player_choice_ = "auto";
	std::set<std::string> hidden_;
	std::vector<Queued> queue_;
};

const char *command_name(Command c);

} // namespace nowplaying

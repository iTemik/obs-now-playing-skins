// Shared state between the Windows media poller, the HTTP server (overlay), and the dock.
#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace vkmusic {

constexpr int kPort = 8765;

struct TrackInfo {
	std::string title;
	std::string artist;
	std::string album;
	std::string cover;
	std::string status;       // playing | paused | stopped
	std::string service_name; // shown to viewers: "Spotify", "Яндекс Музыка"; empty for browsers
	std::string app;          // player app: "Google Chrome", "Spotify", ...
	double position = 0;
	double duration = 0;
};

// One media player seen in Windows media sessions ("sys:<AppUserModelId>").
// Which one is shown and receives the dock buttons:
//   mode "auto" - a playing player wins over paused ones; among playing ones the one
//                 started most recently; if nothing plays, the last one that changed.
//   mode "<player id>" - only that player (pinned in the dock).
class State {
public:
	static State &get();

	// From the Windows media poller: track JSON for player `id` (field "tabId").
	bool set_track_json(const std::string &json);
	void remove_tab(const std::string &id);

	// For HTTP GET /api/state (overlay): the selected player's track.
	std::string state_json();
	// Parsed snapshot of the selected player (dock).
	TrackInfo track();
	// Players currently known: (id, app name), for the dock's source list.
	std::vector<std::pair<std::string, std::string>> players();

	// Dock buttons -> queue -> the media poller executes them on the selected player.
	void push_command(const std::string &action);
	std::string pop_commands_json(const std::string &id);

	void set_cover(const std::string &id, std::string bytes, const std::string &type);
	bool get_cover(const std::string &id, std::string &bytes, std::string &type);

	std::string mode();
	void set_mode(const std::string &mode); // "auto" or a player id
	void load_settings();
	void save_settings();

	static int64_t now_ms();

private:
	struct Tab {
		std::string json;
		std::string app;
		std::string status;
		int64_t received_at = 0;
		int64_t play_started_at = 0;
	};
	struct Cover {
		std::string bytes;
		std::string type;
	};

	// Caller holds mtx. Returns nullptr if no player matches.
	const Tab *selected_locked(std::string *id = nullptr);

	std::mutex mtx;
	std::map<std::string, Tab> tabs;
	std::map<std::string, Cover> covers;
	std::string mode_ = "auto";
	std::vector<std::string> queue;
};

bool start_server();
void stop_server();
void register_overlay_source();
void register_dock();
void start_system_media(); // Windows: polls GlobalSystemMediaTransportControlsSessionManager
void stop_system_media();

} // namespace vkmusic

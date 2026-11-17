// Shared state between the HTTP server, the overlay source and the dock.
#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace vkmusic {

constexpr int kPort = 8765;

struct TrackInfo {
	std::string title;
	std::string artist;
	std::string album;
	std::string cover;
	std::string status;       // playing | paused | unknown
	std::string service;      // vk | yandex | spotify
	std::string service_name; // VK Музыка | Яндекс Музыка | Spotify (empty for a browser seen via Windows)
	std::string app;          // Windows media session app name, e.g. "Google Chrome" (system sessions only)
	bool native = false;      // true: from Windows media sessions, false: from the userscript
	double position = 0;
	double duration = 0;
};

// Which tab is shown and receives commands when several music tabs are open.
//   "auto"   - a playing tab wins over paused ones; among playing tabs the one
//              started most recently; if nothing plays, the last tab that reported.
//   "vk" | "yandex" | "spotify" - only tabs of that service are considered.
class State {
public:
	static State &get();

	// From the userscript (raw JSON as received). Stored per tabId.
	bool set_track_json(const std::string &json);
	// For HTTP GET /api/state: the selected tab's track.
	std::string state_json();
	// Parsed snapshot of the selected tab for the dock.
	TrackInfo track(bool *tab_connected = nullptr);

	// Commands go only to the selected tab; polls from other tabs get an empty list.
	void push_command(const std::string &action, const std::string &query = "");
	bool push_command_json(const std::string &json);
	// mark_seen=false for the plugin's own Windows media poller (it is not a browser tab).
	std::string pop_commands_json(const std::string &tab = "", bool mark_seen = true);
	void remove_tab(const std::string &tab);

	// Album covers read from Windows media sessions, served at /cover?tab=<id>.
	void set_cover(const std::string &tab, std::string bytes, const std::string &type);
	bool get_cover(const std::string &tab, std::string &bytes, std::string &type);

	// Windows media sessions (SMTC) on/off; persisted.
	bool system_media();
	void set_system_media(bool on);

	std::string mode();
	bool set_mode(const std::string &mode); // false if unknown
	void load_settings();
	void save_settings();

	static int64_t now_ms();

private:
	struct Tab {
		std::string json;
		std::string service;
		std::string status;
		int64_t received_at = 0;
		int64_t play_started_at = 0;
		bool native = false;
	};
	struct Cover {
		std::string bytes;
		std::string type;
	};

	// Caller holds mtx. Returns nullptr if no tab matches.
	const Tab *selected_locked(std::string *tab_id = nullptr);

	std::mutex mtx;
	std::map<std::string, Tab> tabs;
	std::string mode_ = "auto";
	bool system_media_ = true;
	std::map<std::string, Cover> covers;
	int64_t agent_seen = 0;
	std::vector<std::string> queue;
};

bool start_server();
void stop_server();
void register_overlay_source();
void register_dock();
void start_system_media(); // Windows: polls GlobalSystemMediaTransportControlsSessionManager
void stop_system_media();

} // namespace vkmusic

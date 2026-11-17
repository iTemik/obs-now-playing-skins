// Shared state between the HTTP server, the overlay source and the dock.
#pragma once

#include <cstdint>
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
	std::string status; // playing | paused | unknown
	std::string service_name; // VK Музыка | Яндекс Музыка | Spotify
	double position = 0;
	double duration = 0;
};

class State {
public:
	static State &get();

	// From the userscript (raw JSON as received).
	bool set_track_json(const std::string &json);
	// For HTTP GET /api/state.
	std::string state_json();
	// Parsed snapshot for the dock.
	TrackInfo track(int64_t *age_ms = nullptr, bool *tab_connected = nullptr);

	// Commands for the VK tab.
	void push_command(const std::string &action, const std::string &query = "");
	bool push_command_json(const std::string &json);
	// Commands go only to the tab that sent the current track (tabId);
	// polls from other tabs get an empty list. Any poll marks a tab as seen.
	std::string pop_commands_json(const std::string &tab = "");

	static int64_t now_ms();

private:
	std::mutex mtx;
	std::string track_json = "null";
	int64_t received_at = 0;
	int64_t agent_seen = 0;
	std::string active_tab;
	std::vector<std::string> queue;
};

bool start_server();
void stop_server();
void register_overlay_source();
void register_dock();

} // namespace vkmusic

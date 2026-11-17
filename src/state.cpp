#include "state.hpp"

#include <obs-module.h>
#include <chrono>

namespace vkmusic {

State &State::get()
{
	static State s;
	return s;
}

int64_t State::now_ms()
{
	using namespace std::chrono;
	return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

static bool valid_json(const std::string &json)
{
	if (json.empty() || json[0] != '{')
		return false;
	obs_data_t *d = obs_data_create_from_json(json.c_str());
	if (!d)
		return false;
	obs_data_release(d);
	return true;
}

bool State::set_track_json(const std::string &json)
{
	if (json.empty() || json[0] != '{')
		return false;
	obs_data_t *d = obs_data_create_from_json(json.c_str());
	if (!d)
		return false;
	std::string tab = obs_data_get_string(d, "tabId");
	obs_data_release(d);
	std::lock_guard<std::mutex> lock(mtx);
	track_json = json;
	active_tab = tab;
	received_at = now_ms();
	return true;
}

std::string State::state_json()
{
	std::lock_guard<std::mutex> lock(mtx);
	return "{\"now\":" + std::to_string(now_ms()) + ",\"receivedAt\":" + std::to_string(received_at) +
	       ",\"agentSeen\":" + std::to_string(agent_seen) + ",\"track\":" + track_json + "}";
}

TrackInfo State::track(int64_t *age_ms, bool *tab_connected)
{
	std::string json;
	int64_t now = now_ms();
	{
		std::lock_guard<std::mutex> lock(mtx);
		json = track_json;
		if (age_ms)
			*age_ms = received_at ? now - received_at : -1;
		if (tab_connected)
			*tab_connected = agent_seen && now - agent_seen < 5000;
	}
	TrackInfo t;
	if (json.empty() || json[0] != '{')
		return t;
	obs_data_t *d = obs_data_create_from_json(json.c_str());
	if (!d)
		return t;
	t.title = obs_data_get_string(d, "title");
	t.artist = obs_data_get_string(d, "artist");
	t.album = obs_data_get_string(d, "album");
	t.cover = obs_data_get_string(d, "cover");
	t.status = obs_data_get_string(d, "status");
	t.service_name = obs_data_get_string(d, "serviceName");
	t.position = obs_data_get_double(d, "position");
	t.duration = obs_data_get_double(d, "duration");
	obs_data_release(d);
	return t;
}

void State::push_command(const std::string &action, const std::string &query)
{
	obs_data_t *d = obs_data_create();
	obs_data_set_string(d, "action", action.c_str());
	if (!query.empty())
		obs_data_set_string(d, "query", query.c_str());
	std::string json = obs_data_get_json(d);
	obs_data_release(d);
	push_command_json(json);
}

bool State::push_command_json(const std::string &json)
{
	if (!valid_json(json))
		return false;
	std::lock_guard<std::mutex> lock(mtx);
	queue.push_back(json);
	if (queue.size() > 20)
		queue.erase(queue.begin(), queue.end() - 20);
	return true;
}

std::string State::pop_commands_json(const std::string &tab)
{
	std::lock_guard<std::mutex> lock(mtx);
	agent_seen = now_ms();
	if (!tab.empty() && !active_tab.empty() && tab != active_tab)
		return "{\"commands\":[]}";
	std::string out = "{\"commands\":[";
	for (size_t i = 0; i < queue.size(); i++) {
		if (i)
			out += ",";
		out += queue[i];
	}
	out += "]}";
	queue.clear();
	return out;
}

} // namespace vkmusic

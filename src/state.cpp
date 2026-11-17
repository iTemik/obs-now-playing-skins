#include "state.hpp"

#include <obs-module.h>
#include <util/platform.h>
#include <chrono>

namespace vkmusic {

// A "playing" tab that has not reported for this long is treated as gone
// (closed tab, crashed page). Playing tabs report every second.
static constexpr int64_t kPlayingStaleMs = 10000;
// Paused tabs report only on change; forget them after this long.
static constexpr int64_t kForgetMs = 6 * 3600 * 1000LL;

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

static bool known_mode(const std::string &m)
{
	return m == "auto" || m == "vk" || m == "yandex" || m == "spotify";
}

bool State::set_track_json(const std::string &json)
{
	if (json.empty() || json[0] != '{')
		return false;
	obs_data_t *d = obs_data_create_from_json(json.c_str());
	if (!d)
		return false;
	std::string id = obs_data_get_string(d, "tabId");
	std::string service = obs_data_get_string(d, "service");
	std::string status = obs_data_get_string(d, "status");
	bool native = obs_data_get_bool(d, "native");
	obs_data_release(d);
	if (service.empty())
		service = "vk"; // userscript 0.1 (VK only) sends no service/tabId

	int64_t now = now_ms();
	std::lock_guard<std::mutex> lock(mtx);
	Tab &t = tabs[id];
	if (status == "playing" && (t.status != "playing" || now - t.received_at > kPlayingStaleMs))
		t.play_started_at = now;
	t.json = json;
	t.service = service;
	t.status = status;
	t.received_at = now;
	t.native = native;

	for (auto it = tabs.begin(); it != tabs.end();) {
		if (now - it->second.received_at > kForgetMs)
			it = tabs.erase(it);
		else
			++it;
	}
	return true;
}

const State::Tab *State::selected_locked(std::string *tab_id)
{
	int64_t now = now_ms();
	const Tab *best = nullptr;
	const std::string *best_id = nullptr;
	bool best_live = false;
	for (auto &kv : tabs) {
		const Tab &t = kv.second;
		if (mode_ != "auto" && t.service != mode_)
			continue;
		bool live = t.status == "playing" && now - t.received_at <= kPlayingStaleMs;
		bool better;
		if (!best)
			better = true;
		else if (live != best_live)
			better = live;
		else if (live && t.native != best->native)
			better = !t.native; // same music seen by the userscript and by Windows: the userscript knows more
		else if (live)
			better = t.play_started_at > best->play_started_at;
		else
			better = t.received_at > best->received_at;
		if (better) {
			best = &t;
			best_id = &kv.first;
			best_live = live;
		}
	}
	if (tab_id)
		*tab_id = best_id ? *best_id : std::string();
	return best;
}

std::string State::state_json()
{
	std::lock_guard<std::mutex> lock(mtx);
	const Tab *t = selected_locked();
	return "{\"now\":" + std::to_string(now_ms()) + ",\"receivedAt\":" + std::to_string(t ? t->received_at : 0) +
	       ",\"agentSeen\":" + std::to_string(agent_seen) + ",\"mode\":\"" + mode_ + "\",\"track\":" +
	       (t ? t->json : std::string("null")) + "}";
}

TrackInfo State::track(bool *tab_connected)
{
	std::string json;
	{
		std::lock_guard<std::mutex> lock(mtx);
		const Tab *t = selected_locked();
		if (t)
			json = t->json;
		if (tab_connected)
			*tab_connected = agent_seen && now_ms() - agent_seen < 5000;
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
	t.service = obs_data_get_string(d, "service");
	t.service_name = obs_data_get_string(d, "serviceName");
	t.app = obs_data_get_string(d, "app");
	t.native = obs_data_get_bool(d, "native");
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

std::string State::pop_commands_json(const std::string &tab, bool mark_seen)
{
	std::lock_guard<std::mutex> lock(mtx);
	if (mark_seen)
		agent_seen = now_ms();
	std::string selected;
	selected_locked(&selected);
	// Old userscripts send no tab id: they get commands only when nothing else is selected.
	if (tab != selected)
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

void State::remove_tab(const std::string &tab)
{
	std::lock_guard<std::mutex> lock(mtx);
	tabs.erase(tab);
	covers.erase(tab);
}

void State::set_cover(const std::string &tab, std::string bytes, const std::string &type)
{
	std::lock_guard<std::mutex> lock(mtx);
	covers[tab] = Cover{std::move(bytes), type.empty() ? std::string("image/png") : type};
}

bool State::get_cover(const std::string &tab, std::string &bytes, std::string &type)
{
	std::lock_guard<std::mutex> lock(mtx);
	auto it = covers.find(tab);
	if (it == covers.end())
		return false;
	bytes = it->second.bytes;
	type = it->second.type;
	return true;
}

bool State::system_media()
{
	std::lock_guard<std::mutex> lock(mtx);
	return system_media_;
}

void State::set_system_media(bool on)
{
	{
		std::lock_guard<std::mutex> lock(mtx);
		if (system_media_ == on)
			return;
		system_media_ = on;
	}
	save_settings();
}

std::string State::mode()
{
	std::lock_guard<std::mutex> lock(mtx);
	return mode_;
}

bool State::set_mode(const std::string &mode)
{
	if (!known_mode(mode))
		return false;
	{
		std::lock_guard<std::mutex> lock(mtx);
		if (mode_ == mode)
			return true;
		mode_ = mode;
		queue.clear(); // commands were meant for the previously selected tab
	}
	save_settings();
	return true;
}

void State::load_settings()
{
	char *path = obs_module_config_path("settings.json");
	if (!path)
		return;
	obs_data_t *d = obs_data_create_from_json_file(path);
	bfree(path);
	if (!d)
		return;
	obs_data_set_default_bool(d, "system_media", true);
	std::string m = obs_data_get_string(d, "source_mode");
	bool sys = obs_data_get_bool(d, "system_media");
	obs_data_release(d);
	{
		std::lock_guard<std::mutex> lock(mtx);
		system_media_ = sys;
	}
	if (known_mode(m)) {
		std::lock_guard<std::mutex> lock(mtx);
		mode_ = m;
	}
}

void State::save_settings()
{
	char *dir = obs_module_config_path("");
	if (dir) {
		os_mkdirs(dir);
		bfree(dir);
	}
	char *path = obs_module_config_path("settings.json");
	if (!path)
		return;
	obs_data_t *d = obs_data_create();
	obs_data_set_string(d, "source_mode", mode().c_str());
	obs_data_set_bool(d, "system_media", system_media());
	obs_data_save_json_safe(d, path, "tmp", "bak");
	obs_data_release(d);
	bfree(path);
}

} // namespace vkmusic

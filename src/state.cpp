#include "state.hpp"

#include <obs-module.h>
#include <util/platform.h>

#include <chrono>

namespace vkmusic {

// A "playing" player that has not reported for this long is treated as gone.
// Playing players are reported every second.
static constexpr int64_t kPlayingStaleMs = 10000;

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

bool State::set_track_json(const std::string &json)
{
	obs_data_t *d = obs_data_create_from_json(json.c_str());
	if (!d)
		return false;
	std::string id = obs_data_get_string(d, "tabId");
	std::string app = obs_data_get_string(d, "app");
	std::string status = obs_data_get_string(d, "status");
	obs_data_release(d);

	int64_t now = now_ms();
	std::lock_guard<std::mutex> lock(mtx);
	Tab &t = tabs[id];
	if (status == "playing" && (t.status != "playing" || now - t.received_at > kPlayingStaleMs))
		t.play_started_at = now;
	t.json = json;
	t.app = app;
	t.status = status;
	t.received_at = now;
	return true;
}

void State::remove_tab(const std::string &id)
{
	std::lock_guard<std::mutex> lock(mtx);
	tabs.erase(id);
	covers.erase(id);
}

const State::Tab *State::selected_locked(std::string *id)
{
	int64_t now = now_ms();
	const Tab *best = nullptr;
	const std::string *best_id = nullptr;
	bool best_live = false;
	for (auto &kv : tabs) {
		const Tab &t = kv.second;
		if (mode_ != "auto" && kv.first != mode_)
			continue;
		bool live = t.status == "playing" && now - t.received_at <= kPlayingStaleMs;
		bool better;
		if (!best)
			better = true;
		else if (live != best_live)
			better = live;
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
	if (id)
		*id = best_id ? *best_id : std::string();
	return best;
}

std::string State::state_json()
{
	std::lock_guard<std::mutex> lock(mtx);
	const Tab *t = selected_locked();
	return "{\"now\":" + std::to_string(now_ms()) + ",\"receivedAt\":" + std::to_string(t ? t->received_at : 0) +
	       ",\"track\":" + (t ? t->json : std::string("null")) + "}";
}

TrackInfo State::track()
{
	std::string json;
	{
		std::lock_guard<std::mutex> lock(mtx);
		if (const Tab *t = selected_locked())
			json = t->json;
	}
	TrackInfo t;
	obs_data_t *d = json.empty() ? nullptr : obs_data_create_from_json(json.c_str());
	if (!d)
		return t;
	t.title = obs_data_get_string(d, "title");
	t.artist = obs_data_get_string(d, "artist");
	t.album = obs_data_get_string(d, "album");
	t.cover = obs_data_get_string(d, "cover");
	t.status = obs_data_get_string(d, "status");
	t.service_name = obs_data_get_string(d, "serviceName");
	t.app = obs_data_get_string(d, "app");
	t.position = obs_data_get_double(d, "position");
	t.duration = obs_data_get_double(d, "duration");
	obs_data_release(d);
	return t;
}

std::vector<std::pair<std::string, std::string>> State::players()
{
	std::lock_guard<std::mutex> lock(mtx);
	std::vector<std::pair<std::string, std::string>> out;
	for (auto &kv : tabs)
		out.emplace_back(kv.first, kv.second.app);
	return out;
}

void State::push_command(const std::string &action)
{
	std::lock_guard<std::mutex> lock(mtx);
	queue.push_back("{\"action\":\"" + action + "\"}");
	if (queue.size() > 20)
		queue.erase(queue.begin(), queue.end() - 20);
}

std::string State::pop_commands_json(const std::string &id)
{
	std::lock_guard<std::mutex> lock(mtx);
	std::string selected;
	selected_locked(&selected);
	if (id != selected)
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

void State::set_cover(const std::string &id, std::string bytes, const std::string &type)
{
	std::lock_guard<std::mutex> lock(mtx);
	covers[id] = Cover{std::move(bytes), type.empty() ? std::string("image/png") : type};
}

bool State::get_cover(const std::string &id, std::string &bytes, std::string &type)
{
	std::lock_guard<std::mutex> lock(mtx);
	auto it = covers.find(id);
	if (it == covers.end())
		return false;
	bytes = it->second.bytes;
	type = it->second.type;
	return true;
}

std::string State::mode()
{
	std::lock_guard<std::mutex> lock(mtx);
	return mode_;
}

void State::set_mode(const std::string &mode)
{
	{
		std::lock_guard<std::mutex> lock(mtx);
		std::string m = mode.empty() ? "auto" : mode;
		if (mode_ == m)
			return;
		mode_ = m;
		queue.clear(); // commands were meant for the previously selected player
	}
	save_settings();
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
	std::string m = obs_data_get_string(d, "source_mode");
	obs_data_release(d);
	// Older versions stored service names (vk/yandex/spotify); players are now pinned by id.
	std::lock_guard<std::mutex> lock(mtx);
	mode_ = m.rfind("sys:", 0) == 0 ? m : "auto";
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
	obs_data_save_json_safe(d, path, "tmp", "bak");
	obs_data_release(d);
	bfree(path);
}

} // namespace vkmusic

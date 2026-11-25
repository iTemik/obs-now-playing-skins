// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
#include "state.hpp"

#include "json.hpp"
#include "media-util.hpp"

#include <algorithm>
#include <chrono>

namespace nowplaying {

State::State(Clock clock) : clock_(clock ? std::move(clock) : Clock(&State::now_ms)) {}

State &State::get()
{
	static State s;
	return s;
}

int64_t State::now_ms()
{
	using namespace std::chrono;
	return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

const char *command_name(Command c)
{
	switch (c) {
	case Command::Play:
		return "play";
	case Command::Pause:
		return "pause";
	case Command::Toggle:
		return "toggle";
	case Command::Next:
		return "next";
	case Command::Prev:
		return "prev";
	}
	return "";
}

void State::set_track(const std::string &id, const TrackInfo &t)
{
	if (id.empty())
		return;
	if (t.title.empty()) {
		remove_player(id);
		return;
	}
	int64_t now = clock_();
	std::lock_guard<std::mutex> lock(mtx);
	auto it = players_.find(id);
	if (it == players_.end()) {
		if (players_.size() >= kMaxPlayers)
			return;
		it = players_.emplace(id, Player{}).first;
	}
	Player &p = it->second;
	if (t.status == "playing" && !is_live(p, now))
		p.play_started_at = now;
	p.track = t;
	p.received_at = now;
}

void State::remove_player(const std::string &id)
{
	std::lock_guard<std::mutex> lock(mtx);
	players_.erase(id);
	covers_.erase(id);
}

bool State::is_live(const Player &p, int64_t now)
{
	return p.track.status == "playing" && now - p.received_at <= kPlayingStaleMs;
}

const State::Player *State::selected_locked(int64_t now, std::string *id) const
{
	const Player *best = nullptr;
	const std::string *best_id = nullptr;
	bool best_live = false;
	for (auto &kv : players_) {
		const Player &p = kv.second;
		if (player_choice_ != "auto" && kv.first != player_choice_)
			continue;
		if (player_choice_ == "auto" && hidden_.count(kv.first))
			continue;
		bool live = is_live(p, now);
		bool better;
		if (!best)
			better = true;
		else if (live != best_live)
			better = live;
		else if (live)
			better = p.play_started_at > best->play_started_at;
		else
			better = p.received_at > best->received_at;
		if (better) {
			best = &p;
			best_id = &kv.first;
			best_live = live;
		}
	}
	if (id)
		*id = best_id ? *best_id : std::string();
	return best;
}

static std::string track_json(const TrackInfo &t, const std::string &id)
{
	std::string o = "{";
	o += "\"playerId\":" + json_quote(id);
	o += ",\"title\":" + json_quote(t.title);
	o += ",\"artist\":" + json_quote(t.artist);
	o += ",\"album\":" + json_quote(t.album);
	o += ",\"cover\":" + json_quote(t.cover);
	o += ",\"status\":" + json_quote(t.status);
	o += ",\"serviceName\":" + json_quote(t.service_name);
	o += ",\"app\":" + json_quote(t.app);
	o += ",\"position\":" + json_number(t.position);
	o += ",\"duration\":" + json_number(t.duration);
	o += "}";
	return o;
}

std::string State::state_json()
{
	int64_t now = clock_();
	std::lock_guard<std::mutex> lock(mtx);
	std::string id;
	const Player *p = selected_locked(now, &id);
	// "now" and "receivedAt" share one clock, so the overlay only uses their difference.
	return "{\"now\":" + std::to_string(now) + ",\"receivedAt\":" + std::to_string(p ? p->received_at : 0) +
	       ",\"track\":" + (p ? track_json(p->track, id) : std::string("null")) + "}";
}

TrackInfo State::track()
{
	int64_t now = clock_();
	std::lock_guard<std::mutex> lock(mtx);
	const Player *p = selected_locked(now);
	return p ? p->track : TrackInfo{};
}

std::vector<std::pair<std::string, std::string>> State::players()
{
	std::lock_guard<std::mutex> lock(mtx);
	std::vector<std::pair<std::string, std::string>> out;
	for (auto &kv : players_)
		out.emplace_back(kv.first, kv.second.track.app);
	return out;
}

void State::push_command(Command c)
{
	int64_t now = clock_();
	std::lock_guard<std::mutex> lock(mtx);
	queue_.push_back({c, now});
	if (queue_.size() > kMaxQueue)
		queue_.erase(queue_.begin(), queue_.end() - kMaxQueue);
}

std::vector<Command> State::pop_commands(const std::string &id)
{
	int64_t now = clock_();
	std::lock_guard<std::mutex> lock(mtx);
	std::vector<Command> out;
	std::string selected;
	selected_locked(now, &selected);
	if (id.empty() || id != selected) {
		// keep them for the selected player, but drop the expired ones
		queue_.erase(std::remove_if(queue_.begin(), queue_.end(),
					    [&](const Queued &q) { return now - q.at > kCommandTtlMs; }),
			     queue_.end());
		return out;
	}
	for (auto &q : queue_)
		if (now - q.at <= kCommandTtlMs)
			out.push_back(q.cmd);
	queue_.clear();
	return out;
}

bool State::set_image(Images &images, const std::string &id, std::string bytes, bool player_ids)
{
	const char *type = sniff_image_type(bytes);
	std::shared_ptr<const std::string> data;
	if (*type)
		data = std::make_shared<const std::string>(std::move(bytes));
	std::lock_guard<std::mutex> lock(mtx);
	if (!data) {
		images.erase(id);
		return false;
	}
	bool known = player_ids ? players_.count(id) > 0 : images.count(id) > 0;
	if (!known && images.size() >= kMaxPlayers)
		return false;
	images[id] = Image{std::move(data), type};
	return true;
}

bool State::get_image(const Images &images, const std::string &id, std::string &bytes, std::string &type)
{
	std::shared_ptr<const std::string> data;
	{
		std::lock_guard<std::mutex> lock(mtx);
		auto it = images.find(id);
		if (it == images.end())
			return false;
		data = it->second.bytes;
		type = it->second.type;
	}
	bytes = *data; // the copy is made without holding the lock
	return true;
}

bool State::set_cover(const std::string &id, std::string bytes)
{
	return set_image(covers_, id, std::move(bytes), true);
}

bool State::get_cover(const std::string &id, std::string &bytes, std::string &type)
{
	return get_image(covers_, id, bytes, type);
}

bool State::set_background(const std::string &id, std::string bytes)
{
	return set_image(backgrounds_, id, std::move(bytes), false);
}

bool State::get_background(const std::string &id, std::string &bytes, std::string &type)
{
	return get_image(backgrounds_, id, bytes, type);
}

void State::remove_background(const std::string &id)
{
	std::lock_guard<std::mutex> lock(mtx);
	backgrounds_.erase(id);
}

std::string State::player_choice()
{
	std::lock_guard<std::mutex> lock(mtx);
	return player_choice_;
}

constexpr size_t kPlayerIdPrefixLen = std::char_traits<char>::length(kPlayerIdPrefix);

std::string player_id_app(const std::string &id)
{
	return id.rfind(kPlayerIdPrefix, 0) == 0 ? id.substr(kPlayerIdPrefixLen) : id;
}

std::string State::normalize_player_choice(const std::string &choice)
{
	// "auto" or a pinned player id ("sys:<AppUserModelId>"); anything else is "auto".
	if (choice.size() > kPlayerIdPrefixLen && choice.size() <= 512 && choice.rfind(kPlayerIdPrefix, 0) == 0)
		return choice;
	return "auto";
}

bool State::set_player_choice(const std::string &choice)
{
	std::string m = normalize_player_choice(choice);
	std::lock_guard<std::mutex> lock(mtx);
	if (player_choice_ == m)
		return false;
	player_choice_ = m;
	queue_.clear(); // commands were meant for the previously selected player
	return true;
}

std::vector<std::string> State::hidden()
{
	std::lock_guard<std::mutex> lock(mtx);
	return {hidden_.begin(), hidden_.end()};
}

bool State::is_hidden(const std::string &id)
{
	std::lock_guard<std::mutex> lock(mtx);
	return hidden_.count(id) > 0;
}

bool State::set_hidden(const std::string &id, bool hidden)
{
	if (normalize_player_choice(id) != id || id == "auto")
		return false;
	std::lock_guard<std::mutex> lock(mtx);
	if (!hidden)
		return hidden_.erase(id) > 0;
	if (hidden_.size() >= kMaxHidden)
		return false;
	bool added = hidden_.insert(id).second;
	if (added && player_choice_ == "auto")
		queue_.clear(); // the selected player may have changed
	return added;
}

void State::set_hidden_list(const std::vector<std::string> &ids)
{
	{
		std::lock_guard<std::mutex> lock(mtx);
		hidden_.clear();
	}
	for (auto &id : ids)
		set_hidden(id, true);
}

} // namespace nowplaying

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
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
	bool was_live = p.track.status == "playing" && now - p.received_at <= kPlayingStaleMs;
	if (t.status == "playing" && !was_live)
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

const State::Player *State::selected_locked(int64_t now, std::string *id) const
{
	const Player *best = nullptr;
	const std::string *best_id = nullptr;
	bool best_live = false;
	for (auto &kv : players_) {
		const Player &p = kv.second;
		if (mode_ != "auto" && kv.first != mode_)
			continue;
		if (mode_ == "auto" && excluded_.count(kv.first))
			continue;
		bool live = p.track.status == "playing" && now - p.received_at <= kPlayingStaleMs;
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
	o += "\"tabId\":" + json_quote(id);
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

bool State::set_cover(const std::string &id, std::string bytes)
{
	const char *type = sniff_image_type(bytes);
	std::lock_guard<std::mutex> lock(mtx);
	if (!*type) {
		covers_.erase(id);
		return false;
	}
	if (!players_.count(id) && covers_.size() >= kMaxPlayers)
		return false;
	covers_[id] = Cover{std::move(bytes), type};
	return true;
}

bool State::get_cover(const std::string &id, std::string &bytes, std::string &type)
{
	std::lock_guard<std::mutex> lock(mtx);
	auto it = covers_.find(id);
	if (it == covers_.end())
		return false;
	bytes = it->second.bytes;
	type = it->second.type;
	return true;
}

bool State::set_background(const std::string &id, std::string bytes)
{
	const char *type = sniff_image_type(bytes);
	std::lock_guard<std::mutex> lock(mtx);
	if (!*type) {
		backgrounds_.erase(id);
		return false;
	}
	if (!backgrounds_.count(id) && backgrounds_.size() >= kMaxPlayers)
		return false;
	backgrounds_[id] = Cover{std::move(bytes), type};
	return true;
}

bool State::get_background(const std::string &id, std::string &bytes, std::string &type)
{
	std::lock_guard<std::mutex> lock(mtx);
	auto it = backgrounds_.find(id);
	if (it == backgrounds_.end())
		return false;
	bytes = it->second.bytes;
	type = it->second.type;
	return true;
}

void State::remove_background(const std::string &id)
{
	std::lock_guard<std::mutex> lock(mtx);
	backgrounds_.erase(id);
}

std::string State::mode()
{
	std::lock_guard<std::mutex> lock(mtx);
	return mode_;
}

std::string State::normalize_mode(const std::string &mode)
{
	// Older versions stored service names (vk/yandex/spotify); players are now pinned by id.
	if (mode.size() > 4 && mode.size() <= 512 && mode.rfind("sys:", 0) == 0)
		return mode;
	return "auto";
}

bool State::set_mode(const std::string &mode)
{
	std::string m = normalize_mode(mode);
	std::lock_guard<std::mutex> lock(mtx);
	if (mode_ == m)
		return false;
	mode_ = m;
	queue_.clear(); // commands were meant for the previously selected player
	return true;
}

std::vector<std::string> State::excluded()
{
	std::lock_guard<std::mutex> lock(mtx);
	return {excluded_.begin(), excluded_.end()};
}

bool State::is_excluded(const std::string &id)
{
	std::lock_guard<std::mutex> lock(mtx);
	return excluded_.count(id) > 0;
}

bool State::set_excluded(const std::string &id, bool excluded)
{
	if (normalize_mode(id) != id || id == "auto")
		return false;
	std::lock_guard<std::mutex> lock(mtx);
	if (!excluded)
		return excluded_.erase(id) > 0;
	if (excluded_.size() >= kMaxExcluded)
		return false;
	bool added = excluded_.insert(id).second;
	if (added && mode_ == "auto")
		queue_.clear(); // the selected player may have changed
	return added;
}

void State::set_excluded_list(const std::vector<std::string> &ids)
{
	{
		std::lock_guard<std::mutex> lock(mtx);
		excluded_.clear();
	}
	for (auto &id : ids)
		set_excluded(id, true);
}

} // namespace nowplaying

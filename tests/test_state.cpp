// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
#include "core/state.hpp"
#include "test.hpp"

#include <thread>

using namespace nowplaying;

namespace {
struct FakeClock {
	int64_t now = 1000000;
	State::Clock fn()
	{
		return [this] {
			return now;
		};
	}
};
TrackInfo track(const char *title, const char *status, const char *app = "App")
{
	TrackInfo t;
	t.title = title;
	t.artist = "Artist";
	t.status = status;
	t.app = app;
	t.duration = 200;
	t.position = 10;
	return t;
}
const std::string kPng("\x89PNG\r\n\x1a\n0000", 12);
} // namespace

TEST(empty_state)
{
	FakeClock c;
	State s(c.fn());
	CHECK_EQ(s.state_json(), std::string("{\"now\":1000000,\"receivedAt\":0,\"track\":null}"));
	CHECK(s.track().title.empty());
	CHECK(s.players().empty());
	CHECK_EQ(s.player_choice(), std::string("auto"));
}

TEST(state_json_is_escaped)
{
	FakeClock c;
	State s(c.fn());
	TrackInfo t = track("Song \"1\" </script>", "playing");
	t.artist = "A\\B\n";
	s.set_track("sys:X", t);
	std::string j = s.state_json();
	CHECK(j.find("\"title\":\"Song \\\"1\\\" \\u003c/script\\u003e\"") != std::string::npos);
	CHECK(j.find("\"artist\":\"A\\\\B\\n\"") != std::string::npos);
	CHECK(j.find("\"playerId\":\"sys:X\"") != std::string::npos);
	CHECK(j.find("\"position\":10,\"duration\":200") != std::string::npos);
	CHECK(j.find("</script>") == std::string::npos);
}

TEST(ignores_empty_id_and_removes_on_empty_title)
{
	FakeClock c;
	State s(c.fn());
	s.set_track("", track("x", "playing"));
	CHECK(s.players().empty());
	s.set_track("sys:A", track("x", "playing"));
	CHECK_EQ(s.players().size(), (size_t)1);
	s.set_track("sys:A", track("", "playing"));
	CHECK(s.players().empty());
}

TEST(auto_prefers_playing_then_newest_started)
{
	FakeClock c;
	State s(c.fn());
	s.set_track("sys:A", track("A", "playing"));
	c.now += 100;
	s.set_track("sys:B", track("B", "paused"));
	CHECK_EQ(s.track().title, std::string("A")); // playing beats a newer paused one
	c.now += 100;
	s.set_track("sys:C", track("C", "playing"));
	CHECK_EQ(s.track().title, std::string("C")); // started most recently
	c.now += 100;
	s.set_track("sys:A", track("A", "playing")); // A keeps reporting: start time unchanged
	CHECK_EQ(s.track().title, std::string("C"));
}

TEST(auto_falls_back_to_last_changed_when_nothing_plays)
{
	FakeClock c;
	State s(c.fn());
	s.set_track("sys:A", track("A", "paused"));
	c.now += 10;
	s.set_track("sys:B", track("B", "stopped"));
	CHECK_EQ(s.track().title, std::string("B"));
}

TEST(stale_playing_player_loses)
{
	FakeClock c;
	State s(c.fn());
	s.set_track("sys:A", track("A", "playing"));
	c.now += 10;
	s.set_track("sys:B", track("B", "paused"));
	c.now += State::kPlayingStaleMs + 1; // A stopped reporting
	CHECK_EQ(s.track().title, std::string("B"));
	// When A reports again it counts as newly started.
	s.set_track("sys:A", track("A", "playing"));
	c.now += 10;
	s.set_track("sys:C", track("C", "playing"));
	CHECK_EQ(s.track().title, std::string("C"));
}

TEST(pinned_player_is_the_only_one_shown)
{
	FakeClock c;
	State s(c.fn());
	CHECK(s.set_player_choice("sys:B"));
	CHECK(!s.set_player_choice("sys:B"));
	s.set_track("sys:A", track("A", "playing"));
	CHECK(s.track().title.empty());
	s.set_track("sys:B", track("B", "paused"));
	CHECK_EQ(s.track().title, std::string("B"));
}

TEST(hidden_players_are_skipped_in_auto)
{
	FakeClock c;
	State s(c.fn());
	s.set_track("sys:Chrome", track("Music", "playing"));
	c.now += 10;
	s.set_track("sys:Edge", track("YouTube", "playing"));
	CHECK_EQ(s.track().title, std::string("YouTube"));
	CHECK(s.set_hidden("sys:Edge", true));
	CHECK(!s.set_hidden("sys:Edge", true));
	CHECK(s.is_hidden("sys:Edge"));
	CHECK_EQ(s.track().title, std::string("Music"));
	// Only the hidden one plays: nothing else to show but the paused/other player.
	s.remove_player("sys:Chrome");
	CHECK(s.track().title.empty());
	// Pinning an hidden player still shows it.
	CHECK(s.set_player_choice("sys:Edge"));
	CHECK_EQ(s.track().title, std::string("YouTube"));
	CHECK(s.set_player_choice("auto"));
	CHECK(s.set_hidden("sys:Edge", false));
	CHECK_EQ(s.track().title, std::string("YouTube"));
}

TEST(hidden_list_is_validated)
{
	State s;
	s.set_hidden_list({"sys:A", "auto", "vk", "", "sys:", "sys:" + std::string(600, 'x'), "sys:B", "sys:A"});
	auto e = s.hidden();
	CHECK_EQ(e.size(), size_t(2));
	CHECK_EQ(e[0], std::string("sys:A"));
	CHECK_EQ(e[1], std::string("sys:B"));
	for (int i = 0; i < 100; i++)
		s.set_hidden("sys:x" + std::to_string(i), true);
	CHECK_EQ(s.hidden().size(), State::kMaxHidden);
	s.set_hidden_list({});
	CHECK(s.hidden().empty());
}

TEST(player_choice_is_normalized)
{
	CHECK_EQ(State::normalize_player_choice(""), std::string("auto"));
	CHECK_EQ(State::normalize_player_choice("vk"), std::string("auto")); // old versions
	CHECK_EQ(State::normalize_player_choice("sys:"), std::string("auto"));
	CHECK_EQ(State::normalize_player_choice("sys:Chrome"), std::string("sys:Chrome"));
	CHECK_EQ(State::normalize_player_choice("sys:" + std::string(600, 'x')), std::string("auto"));
}

TEST(commands_go_only_to_selected_player)
{
	FakeClock c;
	State s(c.fn());
	s.set_track("sys:A", track("A", "playing"));
	s.set_track("sys:B", track("B", "paused"));
	s.push_command(Command::Toggle);
	s.push_command(Command::Next);
	CHECK(s.pop_commands("sys:B").empty());
	auto cmds = s.pop_commands("sys:A");
	CHECK_EQ(cmds.size(), (size_t)2);
	CHECK(cmds[0] == Command::Toggle && cmds[1] == Command::Next);
	CHECK(s.pop_commands("sys:A").empty());
}

TEST(commands_expire)
{
	FakeClock c;
	State s(c.fn());
	s.set_player_choice("sys:Pinned"); // not running yet
	s.push_command(Command::Toggle);
	c.now += State::kCommandTtlMs + 1;
	s.set_track("sys:Pinned", track("P", "paused"));
	CHECK(s.pop_commands("sys:Pinned").empty());
}

TEST(command_queue_is_bounded_and_cleared_on_player_change)
{
	FakeClock c;
	State s(c.fn());
	s.set_track("sys:A", track("A", "playing"));
	for (int i = 0; i < 100; i++)
		s.push_command(Command::Next);
	CHECK_EQ(s.pop_commands("sys:A").size(), State::kMaxQueue);
	s.push_command(Command::Next);
	s.set_player_choice("sys:A");
	CHECK(s.pop_commands("sys:A").empty());
}

TEST(command_names)
{
	CHECK_EQ(std::string(command_name(Command::Play)), std::string("play"));
	CHECK_EQ(std::string(command_name(Command::Prev)), std::string("prev"));
}

TEST(covers_must_be_images)
{
	FakeClock c;
	State s(c.fn());
	std::string bytes, type;
	CHECK(!s.set_cover("sys:A", "<html>"));
	CHECK(!s.get_cover("sys:A", bytes, type));
	CHECK(s.set_cover("sys:A", kPng));
	CHECK(s.get_cover("sys:A", bytes, type));
	CHECK_EQ(type, std::string("image/png"));
	CHECK_EQ(bytes, kPng);
	CHECK(!s.set_cover("sys:A", "not an image")); // replaces (drops) the old cover
	CHECK(!s.get_cover("sys:A", bytes, type));
}

TEST(backgrounds_must_be_images)
{
	FakeClock c;
	State s(c.fn());
	std::string bytes, type;
	CHECK(!s.set_background("1", "<svg onload=alert(1)>"));
	CHECK(!s.get_background("1", bytes, type));
	CHECK(s.set_background("1", kPng));
	CHECK(s.get_background("1", bytes, type));
	CHECK_EQ(type, std::string("image/png"));
	s.remove_background("1");
	CHECK(!s.get_background("1", bytes, type));
}

TEST(image_storage_is_bounded)
{
	FakeClock c;
	State s(c.fn());
	std::string bytes, type;
	for (size_t i = 0; i < State::kMaxPlayers; i++) {
		CHECK(s.set_cover("sys:" + std::to_string(i), kPng));
		CHECK(s.set_background(std::to_string(i), kPng));
	}
	// full: a new id does not fit, an id that already has a background is replaced
	CHECK(!s.set_cover("sys:new", kPng));
	CHECK(!s.set_background("new", kPng));
	CHECK(s.set_background("0", kPng));
	// a cover of a known player still fits (its id is in the player list)
	s.set_track("sys:new", track("t", "paused"));
	CHECK(s.set_cover("sys:new", kPng));
	CHECK(s.get_cover("sys:new", bytes, type));
	CHECK_EQ(bytes, kPng);
}

TEST(player_id_app_part)
{
	CHECK_EQ(std::string(kPlayerIdPrefix), std::string("sys:"));
	CHECK_EQ(player_id_app("sys:Spotify.exe"), std::string("Spotify.exe"));
	CHECK_EQ(player_id_app("sys:"), std::string(""));
	CHECK_EQ(player_id_app("Chrome"), std::string("Chrome")); // no prefix: unchanged
	CHECK_EQ(player_id_app("auto"), std::string("auto"));
	CHECK_EQ(player_id_app("xsys:A"), std::string("xsys:A"));
}

TEST(remove_player_drops_cover)
{
	FakeClock c;
	State s(c.fn());
	s.set_track("sys:A", track("A", "playing"));
	s.set_cover("sys:A", kPng);
	s.remove_player("sys:A");
	std::string bytes, type;
	CHECK(!s.get_cover("sys:A", bytes, type));
	CHECK(s.players().empty());
}

TEST(player_count_is_bounded)
{
	FakeClock c;
	State s(c.fn());
	for (size_t i = 0; i < State::kMaxPlayers + 10; i++)
		s.set_track("sys:" + std::to_string(i), track("t", "paused"));
	CHECK_EQ(s.players().size(), State::kMaxPlayers);
}

TEST(concurrent_access_is_safe)
{
	State s;
	std::thread w([&] {
		for (int i = 0; i < 2000; i++) {
			s.set_track("sys:" + std::to_string(i % 5), track("t", i % 2 ? "playing" : "paused"));
			s.set_cover("sys:1", kPng);
			if (i % 7 == 0)
				s.remove_player("sys:3");
			s.pop_commands("sys:" + std::to_string(i % 5));
		}
	});
	for (int i = 0; i < 2000; i++) {
		s.state_json();
		s.track();
		s.players();
		s.push_command(Command::Toggle);
		if (i % 100 == 0)
			s.set_player_choice(i % 200 ? "auto" : "sys:1");
	}
	w.join();
	CHECK(true);
}

int main()
{
	return run_tests();
}

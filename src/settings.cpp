// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Persists the dock's player choice and the players hidden from "Auto" in the plugin's config folder.
#include "plugin.hpp"


#include <obs-module.h>
#include <util/platform.h>

#include <string>
#include <vector>

namespace nowplaying {

void load_settings()
{
	char *path = obs_module_config_path("settings.json");
	if (!path)
		return;
	obs_data_t *d = os_file_exists(path) ? obs_data_create_from_json_file_safe(path, "bak") : nullptr;
	bfree(path);
	if (!d)
		return;
	State::get().set_player_choice(obs_data_get_string(d, "player"));
	std::vector<std::string> hidden;
	obs_data_array_t *a = obs_data_get_array(d, "hidden_players");
	for (size_t i = 0, n = a ? obs_data_array_count(a) : 0; i < n && i < State::kMaxHidden; i++) {
		obs_data_t *item = obs_data_array_item(a, i);
		hidden.emplace_back(obs_data_get_string(item, "id"));
		obs_data_release(item);
	}
	obs_data_array_release(a);
	State::get().set_hidden_list(hidden);
	obs_data_release(d);
}

void save_settings()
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
	obs_data_set_string(d, "player", State::get().player_choice().c_str());
	obs_data_array_t *a = obs_data_array_create();
	for (auto &id : State::get().hidden()) {
		obs_data_t *item = obs_data_create();
		obs_data_set_string(item, "id", id.c_str());
		obs_data_array_push_back(a, item);
		obs_data_release(item);
	}
	obs_data_set_array(d, "hidden_players", a);
	obs_data_array_release(a);
	obs_data_save_json_safe(d, path, "tmp", "bak");
	obs_data_release(d);
	bfree(path);
}

} // namespace nowplaying

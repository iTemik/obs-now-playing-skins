// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
// Persists the dock's "Source" choice and the players hidden from "Auto" in the plugin's config folder.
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
	State::get().set_mode(obs_data_get_string(d, "source_mode"));
	std::vector<std::string> excluded;
	obs_data_array_t *a = obs_data_get_array(d, "excluded_players");
	for (size_t i = 0, n = a ? obs_data_array_count(a) : 0; i < n && i < State::kMaxExcluded; i++) {
		obs_data_t *item = obs_data_array_item(a, i);
		excluded.emplace_back(obs_data_get_string(item, "id"));
		obs_data_release(item);
	}
	obs_data_array_release(a);
	State::get().set_excluded_list(excluded);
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
	obs_data_set_string(d, "source_mode", State::get().mode().c_str());
	obs_data_array_t *a = obs_data_array_create();
	for (auto &id : State::get().excluded()) {
		obs_data_t *item = obs_data_create();
		obs_data_set_string(item, "id", id.c_str());
		obs_data_array_push_back(a, item);
		obs_data_release(item);
	}
	obs_data_set_array(d, "excluded_players", a);
	obs_data_array_release(a);
	obs_data_save_json_safe(d, path, "tmp", "bak");
	obs_data_release(d);
	bfree(path);
}

} // namespace nowplaying

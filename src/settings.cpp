// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
// Persists the dock's "Source" choice and the players hidden from "Auto" in the plugin's config folder.
#include "plugin.hpp"

#include "core/skins.hpp"
#include <plugin-support.h>

#include <obs-module.h>
#include <util/platform.h>

#include <string>
#include <vector>

namespace vkmusic {

// The plugin was renamed from obs-vk-music (0.22.0). Its settings and own skins are copied once
// from plugin_config/obs-vk-music, when the new folder does not exist yet. The old folder is left
// as it is, so going back to the old version still works.
void migrate_legacy_config()
{
	char *dir = obs_module_config_path("");
	std::string now = dir ? dir : "";
	bfree(dir);
	std::string old = legacy_config_dir(now);
	if (now.empty() || old.empty() || os_file_exists(now.c_str()) || !os_file_exists(old.c_str()))
		return;
	while (!now.empty() && (now.back() == '/' || now.back() == '\\'))
		now.pop_back();
	os_mkdirs((now + "/skins").c_str());
	int copied = 0;
	if (os_file_exists((old + "/settings.json").c_str()) &&
	    os_copyfile((old + "/settings.json").c_str(), (now + "/settings.json").c_str()) == 0)
		copied++;
	if (os_dir_t *d = os_opendir((old + "/skins").c_str())) {
		while (os_dirent *ent = os_readdir(d)) {
			if (ent->directory)
				continue;
			std::string name = ent->d_name;
			if (name.size() < 5 || name.compare(name.size() - 4, 4, ".css") != 0)
				continue;
			if (os_copyfile((old + "/skins/" + name).c_str(), (now + "/skins/" + name).c_str()) == 0)
				copied++;
		}
		os_closedir(d);
	}
	obs_log(LOG_INFO, "copied %d file(s) from the old settings folder %s", copied, old.c_str());
}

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

} // namespace vkmusic

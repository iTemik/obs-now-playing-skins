// Persists the dock's "Source" choice in the plugin's config folder.
#include "plugin.hpp"

#include <obs-module.h>
#include <util/platform.h>

namespace vkmusic {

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
	obs_data_save_json_safe(d, path, "tmp", "bak");
	obs_data_release(d);
	bfree(path);
}

} // namespace vkmusic

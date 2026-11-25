// SPDX-License-Identifier: GPL-2.0-or-later
/*
Now Playing - Widget for OBS
Copyright (C) 2026 obs-now-playing-skins contributors

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#include <obs-module.h>
#include <plugin-support.h>

#include "plugin.hpp"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE(PLUGIN_NAME, "en-US")

// The name OBS shows for the plugin (Tools > Plugin Manager); the files keep obs-now-playing-skins.
MODULE_EXPORT const char *obs_module_name(void)
{
	return "Now Playing - Widget";
}

MODULE_EXPORT const char *obs_module_description(void)
{
	return "Shows the track playing in Windows media controls (browsers, Spotify, Yandex Music) as an OBS source and adds a control dock.";
}

bool obs_module_load(void)
{
	nowplaying::load_settings();
	nowplaying::load_builtin_skins();
	nowplaying::start_server();
	nowplaying::start_system_media();
	nowplaying::register_overlay_source();
	nowplaying::register_dock();
	nowplaying::register_palette_icons();
	obs_log(LOG_INFO, "plugin loaded successfully (version %s)", PLUGIN_VERSION);
	return true;
}

void obs_module_unload(void)
{
	nowplaying::stop_system_media();
	nowplaying::stop_server();
	obs_log(LOG_INFO, "plugin unloaded");
}

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
// Entry points of the plugin parts that need libobs / Qt / WinRT.
// The OBS-independent logic lives in src/core (unit tested in tests/).
#pragma once

#include "core/state.hpp"

namespace nowplaying {

bool start_server();
void stop_server();
void register_overlay_source();
void register_dock();
void register_palette_icons();
void start_system_media(); // Windows: polls GlobalSystemMediaTransportControlsSessionManager
void stop_system_media();
void load_settings(); // the dock's "Source" choice, from <OBS config>/plugin_config/.../settings.json
void save_settings();

} // namespace nowplaying

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Starts the local read-only HTTP server (src/core/http-server.cpp) on 127.0.0.1:8765.
#include "core/http-server.hpp"
#include "core/skins.hpp"
#include "plugin.hpp"

#include <obs-module.h>
#include <plugin-support.h>
#include <util/platform.h>

#include <memory>

namespace nowplaying {

static std::unique_ptr<HttpServer> server;

static bool read_module_file(const char *rel, std::string &out)
{
	char *path = obs_module_file(rel);
	if (!path)
		return false;
	// os_quick_read_utf8_file handles UTF-8 paths on Windows (and strips a BOM).
	char *text = os_quick_read_utf8_file(path);
	bfree(path);
	if (!text)
		return false;
	out = text;
	bfree(text);
	return true;
}

bool start_server()
{
	// Read once, with the built-in skins (load_builtin_skins) put in: the page is the same for
	// every request until the plugin is loaded again.
	auto page = std::make_shared<std::string>();
	// overlay.html is the markup; its CSS and scripts are files next to it (include_page_parts).
	auto read_part = [](const std::string &name, std::string &out) {
		return read_module_file(("web/" + name).c_str(), out);
	};
	if (read_module_file("web/overlay.html", *page) && include_page_parts(*page, read_part)) {
		*page = compose_overlay(*page, *builtin_skins());
	} else {
		obs_log(LOG_ERROR, "the overlay page (data/web) is missing or broken");
		page.reset(); // /overlay answers 500
	}
	server = std::make_unique<HttpServer>(State::get(), [page](std::string &out) {
		if (!page)
			return false;
		out = *page;
		return true;
	});
	if (!server->start(kPort)) {
		obs_log(LOG_ERROR, "cannot listen on 127.0.0.1:%d: the port is used by another program", kPort);
		server.reset();
		return false;
	}
	obs_log(LOG_INFO, "listening on http://127.0.0.1:%d", kPort);
	return true;
}

bool server_running()
{
	return server != nullptr;
}

void stop_server()
{
	server.reset();
}

} // namespace nowplaying

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Loads the built-in skins of this repository (data/skins/<id>/) the way the plugin does
// (src/skin-files.cpp), so the tests check the real skin headers.
#pragma once

#include "core/skins.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

inline std::string read_repo_file(const std::filesystem::path &p)
{
	std::ifstream f(p, std::ios::binary);
	std::stringstream ss;
	ss << f.rdbuf();
	return ss.str();
}

// data/web/overlay.html with its parts put in (include_page_parts), before the skins.
inline std::string read_repo_page()
{
	namespace fs = std::filesystem;
	const fs::path web = fs::path(NOWPLAYING_SOURCE_DIR) / "data" / "web";
	std::string page = read_repo_file(web / "overlay.html");
	bool ok = nowplaying::include_page_parts(page, [&](const std::string &name, std::string &out) {
		if (!fs::exists(web / name))
			return false;
		out = read_repo_file(web / name);
		return true;
	});
	return ok ? page : "";
}

// The ids of the built-in skins found (all of them must load), in folder order.
inline std::vector<std::string> load_repo_skins()
{
	namespace fs = std::filesystem;
	std::vector<nowplaying::BuiltinSkin> skins;
	std::vector<std::string> ids;
	for (const auto &e : fs::directory_iterator(fs::path(NOWPLAYING_SOURCE_DIR) / "data" / "skins")) {
		if (!e.is_directory())
			continue;
		std::string id = e.path().filename().string();
		nowplaying::BuiltinSkin s;
		fs::path art = e.path() / "art.html";
		if (nowplaying::make_builtin_skin(id, read_repo_file(e.path() / "skin.css"),
						  fs::exists(art) ? read_repo_file(art) : "", s))
			skins.push_back(std::move(s));
		ids.push_back(id);
	}
	nowplaying::set_builtin_skins(std::move(skins));
	return ids;
}

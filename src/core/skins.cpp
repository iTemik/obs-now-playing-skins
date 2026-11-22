// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
#include "skins.hpp"

#include "overlay-url.hpp"

#include <cctype>

namespace vkmusic {

bool is_valid_skin_name(const std::string &name)
{
	if (name.empty() || name.size() > 64 || name[0] == '.' || name[0] == '_')
		return false;
	if (name.find("..") != std::string::npos)
		return false;
	for (unsigned char c : name) {
		if (c < 0x20 || c == 0x7f)
			return false;
		switch (c) {
		case '/':
		case '\\':
		case ':':
		case '+':
		case '*':
		case '?':
		case '"':
		case '<':
		case '>':
		case '|':
			return false;
		default:
			break;
		}
	}
	return true;
}

std::string skin_name_from_file(const std::string &file_name)
{
	if (file_name.size() <= 4)
		return "";
	std::string ext = file_name.substr(file_name.size() - 4);
	for (char &c : ext)
		c = (char)std::tolower((unsigned char)c);
	if (ext != ".css")
		return "";
	std::string name = file_name.substr(0, file_name.size() - 4);
	return is_valid_skin_name(name) ? name : "";
}

static std::string trim(const std::string &s)
{
	size_t a = 0, b = s.size();
	while (a < b && std::isspace((unsigned char)s[a]))
		a++;
	while (b > a && std::isspace((unsigned char)s[b - 1]))
		b--;
	return s.substr(a, b - a);
}

SkinMeta parse_skin_meta(const std::string &css, const std::string &file_name)
{
	SkinMeta m;
	m.title = file_name;
	size_t start = css.find("/*");
	// only a comment at the very top of the file counts as the header
	if (start == std::string::npos || !trim(css.substr(0, start)).empty())
		return m;
	size_t end = css.find("*/", start + 2);
	if (end == std::string::npos)
		return m;
	std::string head = css.substr(start + 2, end - start - 2);
	size_t pos = 0;
	while (pos <= head.size()) {
		size_t nl = head.find('\n', pos);
		std::string line = trim(head.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos));
		pos = nl == std::string::npos ? head.size() + 1 : nl + 1;
		size_t colon = line.find(':');
		if (colon == std::string::npos)
			continue;
		std::string key = trim(line.substr(0, colon));
		for (char &c : key)
			c = (char)std::tolower((unsigned char)c);
		std::string value = trim(line.substr(colon + 1));
		if (key == "name" && !value.empty() && value.size() <= 64) {
			bool ok = true;
			for (unsigned char c : value)
				if (c < 0x20 || c == 0x7f)
					ok = false;
			if (ok)
				m.title = value;
		} else if (key == "base") {
			m.detailed = !value.empty() && value.back() == '+';
			if (m.detailed)
				value.pop_back();
			m.base = normalize_skin(value);
			if (m.base != value)
				m.detailed = false;
		}
	}
	return m;
}

bool clean_skin_css(std::string &css)
{
	if (css.size() >= 3 && css.compare(0, 3, "\xEF\xBB\xBF") == 0)
		css.erase(0, 3);
	if (css.empty() || css.size() > kMaxSkinBytes)
		return false;
	return css.find('\0') == std::string::npos;
}

std::string legacy_config_dir(const std::string &config_dir)
{
	std::string d = config_dir;
	while (!d.empty() && (d.back() == '/' || d.back() == '\\'))
		d.pop_back();
	size_t cut = d.find_last_of("/\\");
	if (cut == std::string::npos || cut == 0)
		return "";
	return d.substr(0, cut + 1) + kLegacyModuleName;
}

} // namespace vkmusic

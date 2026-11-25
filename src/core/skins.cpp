// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
#include "skins.hpp"

#include "overlay-url.hpp"
#include "text.hpp"

#include <algorithm>
#include <cctype>
#include <mutex>

namespace nowplaying {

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
	if (ascii_lower(file_name.substr(file_name.size() - 4)) != ".css")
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

static bool is_yes(const std::string &value)
{
	std::string v = ascii_lower(value);
	return v == "yes" || v == "true" || v == "on";
}

// A decimal number in [lo, hi], digits only.
static bool parse_int(const std::string &s, int lo, int hi, int &out)
{
	if (s.empty() || s.size() > 6)
		return false;
	int n = 0;
	for (char c : s) {
		if (c < '0' || c > '9')
			return false;
		n = n * 10 + (c - '0');
	}
	if (n < lo || n > hi)
		return false;
	out = n;
	return true;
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
		std::string key = ascii_lower(trim(line.substr(0, colon)));
		std::string value = trim(line.substr(colon + 1));
		if (key == "name" && !value.empty() && value.size() <= 64) {
			bool ok = true;
			for (unsigned char c : value)
				if (c < 0x20 || c == 0x7f)
					ok = false;
			if (ok)
				m.title = value;
		} else if (key == "base") {
			// same rules as a theme id; "own:..." is no base: parse_theme leaves plain classic then
			Theme t = parse_theme(value);
			m.base = t.skin;
			m.detailed = t.detailed;
		} else if (key == "palette") {
			m.palette = is_yes(value);
		} else if (key == "shapes") {
			m.shapes = is_yes(value);
		} else if (key == "visualizer") {
			m.viz = is_yes(value);
		} else if (key == "one-line") {
			m.one_line = is_yes(value);
		} else if (key == "order") {
			int n = 0;
			if (parse_int(value, 0, 100000, n))
				m.order = n;
		} else if (key == "size") {
			size_t x = ascii_lower(value).find('x');
			int w = 0, h = 0;
			if (x != std::string::npos && parse_int(trim(value.substr(0, x)), 50, 4096, w) &&
			    parse_int(trim(value.substr(x + 1)), 20, 2160, h))
				m.size = {w, h};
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

bool is_builtin_skin_id(const std::string &id)
{
	if (id.empty() || id.size() > 32)
		return false;
	for (size_t i = 0; i < id.size(); i++) {
		char c = id[i];
		bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (i > 0 && (c == '-' || c == '_'));
		if (!ok)
			return false;
	}
	return true;
}

static bool contains_nocase(const std::string &text, const char *needle)
{
	return ascii_lower(text).find(needle) != std::string::npos;
}

bool make_builtin_skin(const std::string &id, std::string css, std::string art, BuiltinSkin &out)
{
	if (!is_builtin_skin_id(id) || !clean_skin_css(css))
		return false;
	// The files go into the page as they are: they must not end the <style> or bring a script.
	// Nor a mark of compose_overlay.
	if (contains_nocase(css, "</style") || contains_nocase(art, "<script") || contains_nocase(art, "<style") ||
	    contains_nocase(css + art, "<!-- skin:"))
		return false;
	if (!art.empty() && !clean_skin_css(art))
		return false;
	// the header is parsed without a base: a built-in skin is drawn on its own
	SkinMeta meta = parse_skin_meta(css, id);
	out = BuiltinSkin{};
	out.id = id;
	out.title = meta.title;
	out.order = meta.order;
	out.caps = {!art.empty(), meta.palette, meta.shapes, meta.viz};
	out.one_line = meta.one_line;
	out.size = meta.size;
	if (!meta.shapes && out.size.width == 0)
		out.size = shape_size("rect"); // a strip without a size gets the card's
	const std::string mark = "<!-- ring -->";
	size_t ring = art.find(mark);
	out.art = art.substr(0, ring);
	if (ring != std::string::npos)
		out.ring = art.substr(ring + mark.size());
	out.css = std::move(css);
	return true;
}

static std::mutex skins_mutex;
static std::shared_ptr<const std::vector<BuiltinSkin>> skins_now;

static std::shared_ptr<const std::vector<BuiltinSkin>> with_classic(std::vector<BuiltinSkin> skins)
{
	if (!find_builtin_skin(skins, "classic")) {
		BuiltinSkin classic;
		classic.id = classic.title = "classic";
		classic.order = 0;
		classic.caps = {false, true, true, true};
		skins.push_back(std::move(classic));
	}
	std::sort(skins.begin(), skins.end(), [](const BuiltinSkin &a, const BuiltinSkin &b) {
		return a.order != b.order ? a.order < b.order : a.id < b.id;
	});
	// one skin per id: the first after sorting
	skins.erase(std::unique(skins.begin(), skins.end(),
				[](const BuiltinSkin &a, const BuiltinSkin &b) { return a.id == b.id; }),
		    skins.end());
	return std::make_shared<const std::vector<BuiltinSkin>>(std::move(skins));
}

void set_builtin_skins(std::vector<BuiltinSkin> skins)
{
	auto now = with_classic(std::move(skins));
	std::lock_guard<std::mutex> lock(skins_mutex);
	skins_now = std::move(now);
}

std::shared_ptr<const std::vector<BuiltinSkin>> builtin_skins()
{
	std::lock_guard<std::mutex> lock(skins_mutex);
	if (!skins_now)
		skins_now = with_classic({});
	return skins_now;
}

const BuiltinSkin *find_builtin_skin(const std::vector<BuiltinSkin> &skins, const std::string &id)
{
	for (const BuiltinSkin &s : skins)
		if (s.id == id)
			return &s;
	return nullptr;
}

static void replace_mark(std::string &page, const std::string &mark, const std::string &with)
{
	size_t at = page.find(mark);
	if (at != std::string::npos)
		page.replace(at, mark.size(), with);
}

static bool is_part_name(const std::string &name)
{
	if (name.empty() || name.size() > 32 || name[0] == '.')
		return false;
	for (char c : name)
		if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-'))
			return false;
	auto ends = [&](const char *ext) {
		size_t n = std::char_traits<char>::length(ext);
		return name.size() > n && name.compare(name.size() - n, n, ext) == 0;
	};
	return ends(".css") || ends(".js");
}

bool include_page_parts(std::string &page, const std::function<bool(const std::string &name, std::string &out)> &read)
{
	const std::string open = "<!-- page:", close = " -->";
	size_t at = 0;
	while ((at = page.find(open, at)) != std::string::npos) {
		size_t end = page.find(close, at + open.size());
		if (end == std::string::npos)
			return false;
		std::string name = page.substr(at + open.size(), end - at - open.size());
		std::string text;
		if (!is_part_name(name) || !read(name, text))
			return false;
		bool css = name.compare(name.size() - 4, 4, ".css") == 0; // is_part_name: longer than 4
		if (contains_nocase(text, css ? "</style" : "</script") ||
		    text.find("<!-- page:") != std::string::npos || text.find("<!-- skin:") != std::string::npos)
			return false;
		page.replace(at, end + close.size() - at, text);
		at += text.size();
	}
	return true;
}

std::string compose_overlay(const std::string &page, const std::vector<BuiltinSkin> &skins)
{
	std::string css = "<style>\n", art, ring;
	for (const BuiltinSkin &s : skins) {
		if (!trim(s.css).empty())
			css += trim(s.css) + "\n";
		if (!trim(s.art).empty())
			art += (art.empty() ? "" : "\n    ") + trim(s.art);
		ring += trim(s.ring);
	}
	css += "</style>";
	std::string out = page;
	replace_mark(out, "<!-- skin:css -->", css);
	replace_mark(out, "<!-- skin:art -->", art);
	replace_mark(out, "<!-- skin:ring -->", ring);
	return out;
}

} // namespace nowplaying

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Minimal JSON writer helpers. The plugin only ever writes JSON (the overlay reads it),
// so there is no parser here.
#pragma once

#include <string>
#include <string_view>

namespace nowplaying {

// Returns `s` as a quoted JSON string literal.
// - ", \ and control characters are escaped;
// - <, >, & and U+2028/U+2029 are escaped too, so the output is safe even if it is
//   ever embedded in HTML or a <script> block;
// - invalid UTF-8 is replaced with U+FFFD, so the result is always valid JSON.
std::string json_quote(std::string_view s);

// Formats a finite double for JSON (NaN / infinity become 0).
std::string json_number(double v);

} // namespace nowplaying

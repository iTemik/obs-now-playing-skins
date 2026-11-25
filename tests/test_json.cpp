// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
#include "core/json.hpp"
#include "test.hpp"

#include <cmath>

using nowplaying::json_number;
using nowplaying::json_quote;

TEST(quotes_plain_text)
{
	CHECK_EQ(json_quote(""), std::string("\"\""));
	CHECK_EQ(json_quote("abc"), std::string("\"abc\""));
}

TEST(escapes_quotes_backslashes_and_controls)
{
	CHECK_EQ(json_quote("a\"b\\c"), std::string("\"a\\\"b\\\\c\""));
	CHECK_EQ(json_quote("l1\nl2\r\t"), std::string("\"l1\\nl2\\r\\t\""));
	CHECK_EQ(json_quote(std::string("\x01\x1f\x7f", 3)), std::string("\"\\u0001\\u001f\\u007f\""));
	CHECK_EQ(json_quote(std::string("a\0b", 3)), std::string("\"a\\u0000b\""));
}

TEST(escapes_html_sensitive_characters)
{
	CHECK_EQ(json_quote("</script><b>&"), std::string("\"\\u003c/script\\u003e\\u003cb\\u003e\\u0026\""));
	CHECK_EQ(json_quote("\xE2\x80\xA8\xE2\x80\xA9"), std::string("\"\\u2028\\u2029\""));
}

TEST(keeps_valid_utf8)
{
	CHECK_EQ(json_quote("Яндекс Музыка"), std::string("\"Яндекс Музыка\""));
	CHECK_EQ(json_quote("😀"), std::string("\"😀\""));
}

TEST(replaces_invalid_utf8)
{
	CHECK_EQ(json_quote("\xFF"), std::string("\"\\ufffd\""));
	CHECK_EQ(json_quote("a\xC3"), std::string("\"a\\ufffd\""));                                // truncated sequence
	CHECK_EQ(json_quote("\xC0\xAF"), std::string("\"\\ufffd\\ufffd\""));                       // overlong '/'
	CHECK_EQ(json_quote("\xED\xA0\x80"), std::string("\"\\ufffd\\ufffd\\ufffd\""));            // surrogate
	CHECK_EQ(json_quote("\xF4\x90\x80\x80"), std::string("\"\\ufffd\\ufffd\\ufffd\\ufffd\"")); // > U+10FFFF
}

TEST(numbers)
{
	CHECK_EQ(json_number(0), std::string("0"));
	CHECK_EQ(json_number(3), std::string("3"));
	CHECK_EQ(json_number(12.5), std::string("12.5"));
	CHECK_EQ(json_number(1.0 / 3), std::string("0.333"));
	CHECK_EQ(json_number(-2.25), std::string("-2.25"));
	CHECK_EQ(json_number(0.0004), std::string("0"));
	CHECK_EQ(json_number(-0.0), std::string("0"));
	CHECK_EQ(json_number(std::nan("")), std::string("0"));
	CHECK_EQ(json_number(1e300), std::string("0"));
	CHECK_EQ(json_number(1234567.891), std::string("1234567.891"));
}

int main()
{
	return run_tests();
}

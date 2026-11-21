// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
// Tiny test harness: no third-party test framework, so tests add no dependencies.
//   TEST(name) { CHECK(cond); CHECK_EQ(a, b); }
//   int main() { return run_tests(); }
#pragma once

#include <cstdio>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace t {

struct Case {
	const char *name;
	std::function<void()> fn;
};
inline std::vector<Case> &cases()
{
	static std::vector<Case> c;
	return c;
}
inline int &failures()
{
	static int f = 0;
	return f;
}
struct Reg {
	Reg(const char *n, std::function<void()> f) { cases().push_back({n, std::move(f)}); }
};
template<class T> std::string show(const T &v)
{
	std::ostringstream o;
	o << v;
	return o.str();
}
inline std::string show(const std::string &v)
{
	return "\"" + v + "\"";
}
inline std::string show(const char *v)
{
	return v ? "\"" + std::string(v) + "\"" : "(null)";
}
inline void fail(const char *file, int line, const std::string &msg)
{
	failures()++;
	fprintf(stderr, "  %s:%d: %s\n", file, line, msg.c_str());
}

} // namespace t

#define T_CAT2(a, b) a##b
#define T_CAT(a, b) T_CAT2(a, b)
#define TEST(name)                                         \
	static void name();                                \
	static t::Reg T_CAT(reg_, name)(#name, &name); \
	static void name()
#define CHECK(cond)                                                    \
	do {                                                           \
		if (!(cond))                                           \
			t::fail(__FILE__, __LINE__, "CHECK(" #cond ")"); \
	} while (0)
#define CHECK_EQ(a, b)                                                                                    \
	do {                                                                                              \
		auto &&va_ = (a);                                                                         \
		auto &&vb_ = (b);                                                                         \
		if (!(va_ == vb_))                                                                        \
			t::fail(__FILE__, __LINE__,                                                       \
				std::string(#a " == " #b ": ") + t::show(va_) + " vs " + t::show(vb_)); \
	} while (0)

inline int run_tests()
{
	int failed_cases = 0;
	for (auto &c : t::cases()) {
		int before = t::failures();
		c.fn();
		bool ok = t::failures() == before;
		printf("%s %s\n", ok ? "ok  " : "FAIL", c.name);
		if (!ok)
			failed_cases++;
	}
	printf("%zu tests, %d failed\n", t::cases().size(), failed_cases);
	return failed_cases ? 1 : 0;
}

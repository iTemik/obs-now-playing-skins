// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Starts the real server on a free port and talks to it with cpp-httplib's client.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#endif
#include <httplib.h>

#include "core/http-server.hpp"
#include "core/state.hpp"
#include "test.hpp"

using namespace nowplaying;

namespace {
const std::string kPng("\x89PNG\r\n\x1a\n0000", 12);

struct Fixture {
	State state;
	HttpServer server{state, [](std::string &out) {
				  out = "<!doctype html><title>overlay</title>";
				  return true;
			  }};
	std::unique_ptr<httplib::Client> cli;
	std::string host;
	Fixture()
	{
		if (!server.start(0))
			t::fail(__FILE__, __LINE__, "server did not start");
		host = "127.0.0.1:" + std::to_string(server.port());
		cli = std::make_unique<httplib::Client>("127.0.0.1", server.port());
		cli->set_connection_timeout(2);
		cli->set_read_timeout(2);
	}
	httplib::Result get(const std::string &path, httplib::Headers h = {})
	{
		if (!h.count("Host"))
			h.emplace("Host", host);
		return cli->Get(path, h);
	}
};
} // namespace

TEST(is_allowed_host_rules)
{
	CHECK(is_allowed_host("127.0.0.1:8765", 8765));
	CHECK(is_allowed_host("LOCALHOST:8765", 8765));
	CHECK(!is_allowed_host("127.0.0.1", 8765));
	CHECK(!is_allowed_host("127.0.0.1:8766", 8765));
	CHECK(!is_allowed_host("evil.example:8765", 8765));
	CHECK(!is_allowed_host("127.0.0.1.evil.example:8765", 8765));
	CHECK(!is_allowed_host("", 8765));
}

TEST(is_allowed_origin_rules)
{
	CHECK(is_allowed_origin("", "", 8765));
	CHECK(is_allowed_origin("", "none", 8765));
	CHECK(is_allowed_origin("", "same-origin", 8765));
	CHECK(is_allowed_origin("http://127.0.0.1:8765", "same-origin", 8765));
	CHECK(is_allowed_origin("http://localhost:8765", "", 8765));
	CHECK(!is_allowed_origin("", "cross-site", 8765));
	CHECK(!is_allowed_origin("", "same-site", 8765));
	CHECK(!is_allowed_origin("https://evil.example", "", 8765));
	CHECK(!is_allowed_origin("null", "", 8765));
	CHECK(!is_allowed_origin("http://127.0.0.1:9999", "", 8765));
}

TEST(serves_state_without_cors)
{
	Fixture f;
	TrackInfo t;
	t.title = "Song";
	t.status = "playing";
	f.state.set_track("sys:A", t);
	auto r = f.get("/api/state");
	CHECK(r);
	if (!r)
		return;
	CHECK_EQ(r->status, 200);
	CHECK(r->body.find("\"title\":\"Song\"") != std::string::npos);
	CHECK_EQ(r->get_header_value("Content-Type"), std::string("application/json; charset=utf-8"));
	CHECK(!r->has_header("Access-Control-Allow-Origin"));
	CHECK(!r->has_header("Access-Control-Allow-Private-Network"));
	CHECK_EQ(r->get_header_value("X-Content-Type-Options"), std::string("nosniff"));
	CHECK_EQ(r->get_header_value("Cross-Origin-Resource-Policy"), std::string("same-origin"));
	CHECK_EQ(r->get_header_value("Cache-Control"), std::string("no-store"));
}

TEST(serves_overlay_with_csp)
{
	Fixture f;
	auto r = f.get("/overlay?x=1&accent=ffffff");
	CHECK(r && r->status == 200);
	if (!r)
		return;
	CHECK(r->body.find("overlay") != std::string::npos);
	std::string csp = r->get_header_value("Content-Security-Policy");
	CHECK(csp.find("default-src 'none'") != std::string::npos);
	CHECK(csp.find("connect-src 'self'") != std::string::npos);
	CHECK(csp.find("frame-ancestors 'none'") != std::string::npos);
}

TEST(rejects_dns_rebinding_host)
{
	Fixture f;
	auto r = f.get("/api/state", {{"Host", "attacker.example:" + std::to_string(f.server.port())}});
	CHECK(r && r->status == 421);
	if (r)
		CHECK(r->body.find("track") == std::string::npos);
}

TEST(rejects_cross_site_requests)
{
	Fixture f;
	auto r1 = f.get("/api/state", {{"Origin", "https://evil.example"}});
	CHECK(r1 && r1->status == 403);
	auto r2 = f.get("/cover?player=sys:A", {{"Sec-Fetch-Site", "cross-site"}});
	CHECK(r2 && r2->status == 403);
	auto r3 = f.get("/api/state", {{"Sec-Fetch-Site", "same-origin"}});
	CHECK(r3 && r3->status == 200);
}

TEST(rejects_other_methods)
{
	Fixture f;
	httplib::Headers h{{"Host", f.host}};
	auto p = f.cli->Post("/api/state", h, "{}", "application/json");
	CHECK(p && p->status == 405);
	auto o = f.cli->Options("/api/state", h);
	CHECK(o && o->status == 405);
	if (o)
		CHECK(!o->has_header("Access-Control-Allow-Origin"));
	auto d = f.cli->Delete("/api/state", h);
	CHECK(d && d->status == 405);
}

TEST(unknown_route_is_404)
{
	Fixture f;
	auto r = f.get("/../../etc/passwd");
	CHECK(r && r->status == 404);
	auto r2 = f.get("/dock");
	CHECK(r2 && r2->status == 404);
}

TEST(cover_is_served_as_sniffed_image)
{
	Fixture f;
	f.state.set_cover("sys:A", kPng);
	auto r = f.get("/cover?player=sys%3AA&v=1");
	CHECK(r && r->status == 200);
	if (!r)
		return;
	CHECK_EQ(r->get_header_value("Content-Type"), std::string("image/png"));
	CHECK_EQ(r->body, kPng);
	CHECK(r->get_header_value("Content-Security-Policy").find("sandbox") != std::string::npos);
	auto missing = f.get("/cover?player=sys%3AB");
	CHECK(missing && missing->status == 404);
	auto huge = f.get("/cover?player=" + std::string(600, 'a'));
	CHECK(huge && huge->status == 404);
}

TEST(background_is_served_only_from_state)
{
	Fixture f;
	f.state.set_background("2", kPng);
	auto r = f.get("/background?id=2&v=1");
	CHECK(r && r->status == 200);
	if (r) {
		CHECK_EQ(r->get_header_value("Content-Type"), std::string("image/png"));
		CHECK(r->get_header_value("Content-Security-Policy").find("sandbox") != std::string::npos);
	}
	// ids are not paths: nothing is read from disk
	for (const char *bad : {"/background?id=C:%5CWindows%5Cwin.ini", "/background?id=..%2F..%2Fetc%2Fpasswd",
				"/background?path=/etc/passwd", "/background"}) {
		auto b = f.get(bad);
		CHECK(b && b->status == 404);
	}
	auto x = f.get("/background?id=2", {{"Sec-Fetch-Site", "cross-site"}});
	CHECK(x && x->status == 403);
}

TEST(overlay_missing_is_500_without_details)
{
	State s;
	HttpServer srv(s, [](std::string &) { return false; });
	CHECK(srv.start(0));
	httplib::Client cli("127.0.0.1", srv.port());
	auto r = cli.Get("/overlay", httplib::Headers{{"Host", "127.0.0.1:" + std::to_string(srv.port())}});
	CHECK(r && r->status == 500);
	if (r)
		CHECK(r->body.find("/") == std::string::npos); // no file paths
}

TEST(busy_port_fails_cleanly)
{
	State s;
	HttpServer a(s, nullptr), b(s, nullptr);
	CHECK(a.start(0));
	CHECK(!b.start(a.port()));
	CHECK_EQ(b.port(), 0);
}

TEST(stop_is_idempotent_and_restartable)
{
	State s;
	HttpServer srv(s, nullptr);
	srv.stop();
	CHECK(srv.start(0));
	srv.stop();
	srv.stop();
	CHECK(srv.start(0));
	CHECK(srv.port() > 0);
}

TEST(oversized_request_is_rejected)
{
	Fixture f;
	httplib::Headers h{{"Host", f.host}, {"X-Big", std::string(64 * 1024, 'a')}};
	auto r = f.cli->Get("/api/state", h);
	CHECK(!r || r->status >= 400);
}

int main()
{
	return run_tests();
}

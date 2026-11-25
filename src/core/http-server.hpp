// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Local read-only HTTP server for the overlay: GET /overlay, /api/state, /api/audio, /cover, /background.
//
// Security model (see SECURITY.md):
// - binds 127.0.0.1 only;
// - no CORS headers, so other web pages cannot read the responses;
// - requests are rejected unless Host is 127.0.0.1:<port> or localhost:<port> (DNS rebinding),
//   and when the browser says they come from another site (Origin / Sec-Fetch-Site);
// - GET/HEAD only, small request limits, short timeouts;
// - covers are served only as sniffed image types, with nosniff and a sandbox CSP.
#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>

namespace httplib {
class Server;
}

namespace nowplaying {

class State;

// Request-checking rules, exposed for tests.
bool is_allowed_host(const std::string &host, int port);
// `origin` / `fetch_site` are the header values, empty when absent.
bool is_allowed_origin(const std::string &origin, const std::string &fetch_site, int port);

class HttpServer {
public:
	// Returns the overlay page or false if it cannot be read.
	using PageLoader = std::function<bool(std::string &out)>;

	HttpServer(State &state, PageLoader overlay);
	~HttpServer();
	HttpServer(const HttpServer &) = delete;
	HttpServer &operator=(const HttpServer &) = delete;

	// port 0 picks a free port (tests). Returns false if the port is busy.
	bool start(int port);
	void stop();
	int port() const { return port_; }

private:
	State &state_;
	PageLoader overlay_;
	std::unique_ptr<httplib::Server> srv_;
	std::thread thread_;
	int port_ = 0;
	std::atomic<bool> running_{false};
};

} // namespace nowplaying

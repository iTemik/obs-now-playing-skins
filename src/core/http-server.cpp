// SPDX-License-Identifier: GPL-2.0-or-later
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif
#include <httplib.h>

#include "http-server.hpp"
#include "audio-viz.hpp"
#include "scene-light.hpp"
#include "state.hpp"
#include "text.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>

namespace nowplaying {

bool is_allowed_host(const std::string &host, int port)
{
	std::string h = ascii_lower(host);
	std::string p = ":" + std::to_string(port);
	return h == "127.0.0.1" + p || h == "localhost" + p;
}

bool is_allowed_origin(const std::string &origin, const std::string &fetch_site, int port)
{
	if (!fetch_site.empty() && fetch_site != "same-origin" && fetch_site != "none")
		return false;
	if (origin.empty())
		return true;
	std::string o = ascii_lower(origin);
	std::string p = ":" + std::to_string(port);
	return o == "http://127.0.0.1" + p || o == "http://localhost" + p;
}

static const char *kOverlayCsp = "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; "
				 "img-src 'self' data:; connect-src 'self'; base-uri 'none'; form-action 'none'; "
				 "frame-ancestors 'none'";

static void common_headers(httplib::Response &res)
{
	res.set_header("Cache-Control", "no-store");
	res.set_header("X-Content-Type-Options", "nosniff");
	res.set_header("Cross-Origin-Resource-Policy", "same-origin");
	res.set_header("Referrer-Policy", "no-referrer");
	res.set_header("X-Frame-Options", "DENY");
}

// A cover or background image: the bytes were sniffed as an image when stored (State), and the
// sandbox CSP keeps even a misdetected file from running anything. 404 when not `found`.
static void send_image(httplib::Response &res, bool found, std::string &bytes, const std::string &type)
{
	if (!found) {
		res.status = 404;
		return;
	}
	res.set_header("Content-Security-Policy", "default-src 'none'; sandbox");
	res.set_content(std::move(bytes), type);
}

// The id of an overlay source in a query: 1..9 digits.
static bool is_source_id(const std::string &id)
{
	return !id.empty() && id.size() <= 9 &&
	       std::all_of(id.begin(), id.end(), [](unsigned char c) { return std::isdigit(c); });
}

HttpServer::HttpServer(State &state, PageLoader overlay) : state_(state), overlay_(std::move(overlay)) {}

HttpServer::~HttpServer()
{
	stop();
}

bool HttpServer::start(int port)
{
	stop();
	srv_ = std::make_unique<httplib::Server>();
	auto &srv = *srv_;

	// cpp-httplib's default is SO_REUSEPORT (POSIX) / SO_REUSEADDR (Windows): both let another
	// program bind the same port and take over the overlay's connections. Use exclusive binding.
	srv.set_socket_options([](socket_t sock) {
#ifdef _WIN32
		httplib::set_socket_opt(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1);
#else
		// POSIX SO_REUSEADDR only allows restarting over TIME_WAIT, not a second listener.
		httplib::set_socket_opt(sock, SOL_SOCKET, SO_REUSEADDR, 1);
#endif
	});
	srv.set_read_timeout(5, 0);
	srv.set_write_timeout(5, 0);
	srv.set_keep_alive_timeout(5);
	srv.set_keep_alive_max_count(100);
	srv.set_payload_max_length(1024);

	srv.set_pre_routing_handler([this](const httplib::Request &req, httplib::Response &res) {
		common_headers(res);
		if (req.method != "GET" && req.method != "HEAD") {
			res.status = 405;
			res.set_header("Allow", "GET, HEAD");
			return httplib::Server::HandlerResponse::Handled;
		}
		if (!is_allowed_host(req.get_header_value("Host"), port_)) {
			res.status = 421; // Misdirected Request: DNS rebinding or a wrong address
			return httplib::Server::HandlerResponse::Handled;
		}
		if (!is_allowed_origin(req.get_header_value("Origin"), req.get_header_value("Sec-Fetch-Site"), port_)) {
			res.status = 403;
			return httplib::Server::HandlerResponse::Handled;
		}
		return httplib::Server::HandlerResponse::Unhandled;
	});
	srv.set_exception_handler([](const httplib::Request &, httplib::Response &res, std::exception_ptr) {
		res.status = 500;
		res.set_content("internal error", "text/plain; charset=utf-8");
	});

	srv.Get("/api/state", [this](const httplib::Request &, httplib::Response &res) {
		res.set_content(state_.state_json(), "application/json; charset=utf-8");
	});
	// Visualizer data of one overlay source as server-sent events, about 50 per second, until the
	// page goes away, the source turns the visualizer off or the server stops. Only spectrum bands
	// and, with wave=1, a short waveform snippet per event: not a continuous audio stream.
	srv.Get("/api/audio", [this](const httplib::Request &req, httplib::Response &res) {
		std::string id = req.get_param_value("id");
		const bool digits = is_source_id(id);
		const int viz_id = digits ? std::stoi(id) : 0;
		std::shared_ptr<AudioAnalyzer> analyzer = digits ? AudioRegistry::get().find(viz_id) : nullptr;
		if (!analyzer) {
			res.status = 404;
			return;
		}
		bool wave = req.get_param_value("wave") == "1";
		std::weak_ptr<AudioAnalyzer> weak = analyzer;
		auto stream = [this, weak, wave, viz_id](size_t, httplib::DataSink &sink) {
			std::this_thread::sleep_for(std::chrono::milliseconds(20));
			std::shared_ptr<AudioAnalyzer> a = weak.lock();
			if (!running_ || !a || !AudioRegistry::get().contains(viz_id, a)) {
				sink.done();
				return true;
			}
			std::string msg = "data: " + AudioAnalyzer::frame_json(a->analyze(viz_now_ms()), wave) + "\n\n";
			return sink.write(msg.data(), msg.size());
		};
		res.set_chunked_content_provider("text/event-stream", stream);
	});
	// How light the game is below one overlay source: two gray levels, never a picture.
	srv.Get("/api/scene", [](const httplib::Request &req, httplib::Response &res) {
		const std::string id = req.get_param_value("id");
		SceneLight light;
		if (!is_source_id(id) || !SceneLightRegistry::get().find(std::stoi(id), light)) {
			res.status = 404;
			return;
		}
		res.set_content(scene_light_json(light), "application/json; charset=utf-8");
	});
	srv.Get("/cover", [this](const httplib::Request &req, httplib::Response &res) {
		std::string bytes, type;
		std::string player = req.get_param_value("player");
		send_image(res, player.size() <= 512 && state_.get_cover(player, bytes, type), bytes, type);
	});
	srv.Get("/background", [this](const httplib::Request &req, httplib::Response &res) {
		std::string bytes, type;
		std::string id = req.get_param_value("id");
		send_image(res, id.size() <= 64 && state_.get_background(id, bytes, type), bytes, type);
	});
	srv.Get("/overlay", [this](const httplib::Request &, httplib::Response &res) {
		std::string body;
		if (!overlay_ || !overlay_(body)) {
			res.status = 500;
			res.set_content("overlay page is missing", "text/plain; charset=utf-8");
			return;
		}
		res.set_header("Content-Security-Policy", kOverlayCsp);
		res.set_content(std::move(body), "text/html; charset=utf-8");
	});

	if (port == 0) {
		port_ = srv.bind_to_any_port("127.0.0.1");
		if (port_ <= 0) {
			srv_.reset();
			port_ = 0;
			return false;
		}
	} else {
		if (!srv.bind_to_port("127.0.0.1", port)) {
			srv_.reset();
			return false;
		}
		port_ = port;
	}
	running_ = true;
	// stop() is safe even before the accept loop runs: it closes the bound socket.
	thread_ = std::thread([this] { srv_->listen_after_bind(); });
	return true;
}

void HttpServer::stop()
{
	running_ = false; // ends the /api/audio streams, so the worker threads can be joined
	if (srv_)
		srv_->stop();
	if (thread_.joinable())
		thread_.join();
	srv_.reset();
	port_ = 0;
}

} // namespace nowplaying

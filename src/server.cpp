// Local HTTP server on 127.0.0.1:8765. The userscript in the VK tab talks to it.
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif
#include <httplib.h>

#include "state.hpp"
#include <obs-module.h>
#include <plugin-support.h>

#include <util/platform.h>

#include <memory>
#include <thread>

namespace vkmusic {

static std::unique_ptr<httplib::Server> server;
static std::thread server_thread;

static void cors(httplib::Response &res)
{
	res.set_header("Access-Control-Allow-Origin", "*");
	res.set_header("Access-Control-Allow-Headers", "*");
	res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
	res.set_header("Access-Control-Allow-Private-Network", "true");
	res.set_header("Cache-Control", "no-store");
}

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

static void serve_file(httplib::Server &srv, const char *route, const char *rel, const char *type)
{
	srv.Get(route, [rel, type](const httplib::Request &, httplib::Response &res) {
		cors(res);
		std::string body;
		if (read_module_file(rel, body)) {
			res.set_content(body, type);
		} else {
			res.status = 500;
			res.set_content(std::string("cannot read ") + rel, "text/plain");
		}
	});
}

bool start_server()
{
	server = std::make_unique<httplib::Server>();
	auto &srv = *server;

	srv.Options(R"(.*)", [](const httplib::Request &, httplib::Response &res) {
		cors(res);
		res.status = 204;
	});
	srv.Post("/api/state", [](const httplib::Request &req, httplib::Response &res) {
		cors(res);
		if (!State::get().set_track_json(req.body)) {
			res.status = 400;
			res.set_content("bad json", "text/plain");
			return;
		}
		res.set_content("{\"ok\":true}", "application/json");
	});
	srv.Get("/api/state", [](const httplib::Request &, httplib::Response &res) {
		cors(res);
		res.set_content(State::get().state_json(), "application/json; charset=utf-8");
	});
	srv.Post("/api/cmd", [](const httplib::Request &req, httplib::Response &res) {
		cors(res);
		if (!State::get().push_command_json(req.body)) {
			res.status = 400;
			res.set_content("bad json", "text/plain");
			return;
		}
		res.set_content("{\"ok\":true}", "application/json");
	});
	srv.Get("/api/cmd", [](const httplib::Request &req, httplib::Response &res) {
		cors(res);
		res.set_content(State::get().pop_commands_json(req.get_param_value("tab")),
				"application/json; charset=utf-8");
	});
	srv.Get("/api/mode", [](const httplib::Request &, httplib::Response &res) {
		cors(res);
		res.set_content("{\"mode\":\"" + State::get().mode() + "\"}", "application/json");
	});
	srv.Post("/api/mode", [](const httplib::Request &req, httplib::Response &res) {
		cors(res);
		std::string mode;
		if (obs_data_t *d = obs_data_create_from_json(req.body.c_str())) {
			mode = obs_data_get_string(d, "mode");
			obs_data_release(d);
		}
		if (!State::get().set_mode(mode)) {
			res.status = 400;
			res.set_content("mode must be auto|vk|yandex|spotify", "text/plain");
			return;
		}
		res.set_content("{\"ok\":true}", "application/json");
	});
	srv.Get("/cover", [](const httplib::Request &req, httplib::Response &res) {
		cors(res);
		std::string bytes, type;
		if (!State::get().get_cover(req.get_param_value("tab"), bytes, type)) {
			res.status = 404;
			return;
		}
		res.set_content(bytes, type);
	});
	serve_file(srv, "/overlay", "web/overlay.html", "text/html; charset=utf-8");
	serve_file(srv, "/dock", "web/dock.html", "text/html; charset=utf-8");
	serve_file(srv, "/vk-music-obs.user.js", "userscript/vk-music-obs.user.js",
		   "application/javascript; charset=utf-8");
	srv.Get("/", [](const httplib::Request &, httplib::Response &res) { res.set_redirect("/dock"); });

	if (!srv.bind_to_port("127.0.0.1", kPort)) {
		obs_log(LOG_ERROR, "cannot listen on 127.0.0.1:%d (port busy? close start.bat relay)", kPort);
		server.reset();
		return false;
	}
	server_thread = std::thread([] { server->listen_after_bind(); });
	obs_log(LOG_INFO, "listening on http://127.0.0.1:%d", kPort);
	return true;
}

void stop_server()
{
	if (server)
		server->stop();
	if (server_thread.joinable())
		server_thread.join();
	server.reset();
}

} // namespace vkmusic

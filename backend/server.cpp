#include "route_api.hpp"
#include <httplib/httplib.h>

#include <fstream>
#include <functional>
#include <iostream>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace {
using namespace metro;
using httplib::Request;
using httplib::Response;

void respond(Response& response, const Json& content, int status = 200) {
    response.status = status;
    response.set_header("Cache-Control", "no-store");
    response.set_content(content.dump(), "application/json; charset=utf-8");
}

httplib::Server::Handler api(const std::function<Json(const Request&)>& handler) {
    return [handler](const Request& request, Response& response) {
        try {
            respond(response, handler(request));
        } catch (const ApiError& e) {
            respond(response, {{"error", e.what()}}, e.status);
        } catch (const InputError& e) {
            respond(response, {{"error", e.what()}}, 400);
        } catch (const Json::exception& e) {
            respond(response, {{"error", "JSON 输入缺少必要字段、类型不正确或格式无效"}, {"detail", e.what()}}, 400);
        } catch (const std::exception& e) {
            std::cerr << e.what() << '\n';
            respond(response, {{"error", "服务未能处理本次请求，请查看终端日志"}}, 500);
        }
    };
}

Id parseId(const std::string& text) {
    Id id = 0;
    for (char ch : text) {
        if (ch < '0' || ch > '9') {
            throw InputError("ID 必须是有效的正整数");
        }
        Id digit = ch - '0';
        if (id > (maxJsonInteger - digit) / 10) {
            throw InputError("ID 必须是有效的正整数");
        }
        id = id * 10 + digit;
    }
    if (id == 0) {
        throw InputError("ID 必须是有效的正整数");
    }
    return id;
}

Json body(const Request& request) {
    if (request.get_header_value("Content-Type").rfind("application/json", 0) != 0) {
        throw ApiError(415, "请求需要 application/json 内容类型");
    }
    const auto value = Json::parse(request.body);
    if (!value.is_object()) throw InputError("请求体必须是 JSON 对象");
    return value;
}

} // namespace

int main(int argc, char** argv) {
#if defined(_WIN32)
    SetConsoleOutputCP(CP_UTF8);
#endif
    using namespace metro;
    try {
        const auto port = argc > 1 ? parseId(argv[1]) : 8080;
        if (port > 65535) throw InputError("端口必须在 1 到 65535 之间");
        const auto root = argc > 2 ? std::filesystem::u8path(argv[2]) : std::filesystem::current_path();
        const auto runtime = argc > 3 ? std::filesystem::u8path(argv[3]) : root / "data/runtime/metro.json";
        Store store(JsonRepository(root / "data/seed/metro.json", runtime));
        const Snapshot fixture(readJson(root / "data/fixtures/tiny.json"));
        httplib::Server server;
        server.set_payload_max_length(512 * 1024);
        const auto dist = root / "frontend/dist";
        if (!server.set_mount_point("/", dist.u8string())) {
            server.Get("/", [](const Request&, Response& res) {
                res.set_content("请先构建前端：npm --prefix frontend run build", "text/plain; charset=utf-8");
            });
        }
        server.Get("/source-map.png", [&](const Request&, Response& res) {
            std::ifstream input(root / "all.png", std::ios::binary);
            if (!input) { res.status = 404; return; }
            std::string content((std::istreambuf_iterator<char>(input)), {});
            res.set_content(std::move(content), "image/png");
        });
        server.Get("/api/network", api([&](const Request&) { return store.current()->json; }));
        server.Get("/api/stations", api([&](const Request& request) {
            const auto snapshot = store.current();
            const auto word = request.get_param_value("keyword");
            Json matches = Json::array();
            for (const auto& row : snapshot->json.at("stations")) {
                bool matched = row.at("name").get<std::string>().find(word) != std::string::npos;
                for (const Json& code : row.at("station_codes")) {
                    if (code.get<std::string>().find(word) != std::string::npos) matched = true;
                }
                if (matched) matches.push_back(row);
            }
            return Json{{"graph_version", snapshot->version}, {"stations", matches}};
        }));
        server.Get(R"(/api/stations/([0-9]+))", api([&](const Request& r) {
            return stationDetails(*store.current(), parseId(r.matches[1].str()));
        }));
        server.Get(R"(/api/stations/code/([0-9]{5}))", api([&](const Request& r) {
            const auto snapshot = store.current();
            return stationDetails(*snapshot, stationIdByCode(*snapshot, r.matches[1].str()));
        }));
        server.Post("/api/route", api([&](const Request& r) { return routeQuery(*store.current(), body(r)); }));
        server.Post("/api/route/compare", api([&](const Request& r) { return routeQuery(*store.current(), body(r), true); }));
        server.Post("/api/route/single-source", api([&](const Request& r) { return singleSource(*store.current(), body(r)); }));
        server.Post("/api/floyd/prepare", api([&](const Request& r) { return prepareQuery(*store.current(), body(r)); }));
        server.Post("/api/algorithm/benchmark", api([&](const Request& r) { return benchmarkQuery(*store.current(), body(r)); }));
        server.Post("/api/algorithm/trace", api([&](const Request& r) { return traceQuery(fixture, body(r)); }));

        for (const auto& [path, key] : std::map<std::string, std::string>{
                 {"stations", "stations"}, {"lines", "lines"}, {"line-stations", "line_stations"},
                 {"ride-edges", "ride_edges"}, {"transfer-edges", "transfer_edges"}}) {
            const auto url = "/api/" + path;
            const auto member = path == "line-stations";
            server.Post(url, api([&, key](const Request& r) { return store.mutate(key, "POST", 0, body(r)); }));
            server.Delete(member ? url : url + R"(/([0-9]+))", api([&, key, member](const Request& r) {
                return store.mutate(key, "DELETE", member ? 0 : parseId(r.matches[1].str()), body(r));
            }));
            if (!member) server.Put(url + R"(/([0-9]+))", api([&, key](const Request& r) {
                return store.mutate(key, "PUT", parseId(r.matches[1].str()), body(r));
            }));
        }
        std::cout << "重庆轨道导航 · http://127.0.0.1:" << port << std::endl;
        if (!server.listen("127.0.0.1", static_cast<int>(port))) {
            throw std::runtime_error("无法绑定本地端口，请检查端口是否被占用");
        }
    } catch (const std::exception& e) {
        std::cerr << "启动失败：" << e.what() << '\n';
        return 1;
    }
}

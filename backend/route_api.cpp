#include "route_api.hpp"

#include <algorithm>
#include <chrono>

namespace metro {
namespace {

Id requestedStation(const Snapshot& state, const Json& request, const char* idKey, const char* codeKey) {
    if (request.contains(codeKey)) {
        if (!request.at(codeKey).is_string()) throw InputError("站点编号需要用字符串传入");
        Id station = stationIdByCode(state, request.at(codeKey).get<std::string>());
        if (request.contains(idKey) && idField(request, idKey) != station) {
            throw InputError("站点 ID 与编号不一致");
        }
        return station;
    }
    return idField(request, idKey);
}

using Clock = std::chrono::steady_clock;

double elapsed(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

Mode getMode(const Json& request) {
    const auto mode = request.value("mode", std::string("distance"));
    if (mode == "distance") return Mode::Distance;
    if (mode == "time") return Mode::Time;
    if (mode == "transfers") return Mode::Transfers;
    throw InputError("未知查询权重");
}

std::string getAlgorithm(const Json& request) {
    const auto algorithm = request.value("algorithm", std::string("dijkstra"));
    if (algorithm != "dijkstra" && algorithm != "floyd") throw InputError("未知算法");
    return algorithm;
}

Json weightJson(Weight value) { return value == infinity ? Json(nullptr) : Json(value); }

Json metricsJson(const Metrics& m) {
    return {{"distance_m", m.distance}, {"time_s", m.time}, {"transfers", m.transfers}};
}

Weight cityFareYuan(Weight meters) {
    const Weight limits[] = {4000, 8000, 12000, 17000, 23000, 30000, 40000, 55000};
    for (int i = 0; i < 8; ++i) {
        if (meters <= limits[i]) {
            return i + 2;
        }
    }
    return 10 + (meters - 55001) / 20000;
}

bool usesSuburbanLine(const Snapshot& state, const Route& route) {
    for (EdgeIndex index : route.edges) {
        const Edge& edge = state.graph.edge(index);
        if (edge.type != EdgeType::Ride) {
            continue;
        }
        Id lineId = state.graph.node(edge.from).lineId;
        for (const Line& line : state.data.lines) {
            if (line.id == lineId && line.suburban) {
                return true;
            }
        }
    }
    return false;
}

Json stateJson(const StationLine& node) { return {{"station_id", node.stationId}, {"line_id", node.lineId}}; }

Json edgeJson(const Graph& graph, const Edge& edge) {
    return {{"id", edge.id}, {"type", edge.type == EdgeType::Ride ? "ride" : "transfer"},
            {"from", stateJson(graph.node(edge.from))}, {"to", stateJson(graph.node(edge.to))},
            {"weights", metricsJson(edge.weights)}};
}

Json floydJson(const PreparedFloyd& prepared, Id version) {
    return {{"cached", prepared.cached}, {"preparation_ms", prepared.preparationMs},
            {"matrix_bytes", prepared.matrix->bytes()}, {"graph_version", version}};
}

Json makeRoute(const Snapshot& state, Id start, Id end, const Json& request, Weight& fareDistance) {
    const auto mode = getMode(request);
    const auto algorithm = getAlgorithm(request);
    const auto fromEnabled = selectableStation(state, start);
    const auto toEnabled = selectableStation(state, end);
    Json info = {{"algorithm", algorithm}, {"mode", request.value("mode", std::string("distance"))},
                 {"graph_version", state.version}, {"reachable", false}, {"objective_weight", nullptr},
                 {"totals", nullptr}, {"fare_yuan", nullptr}, {"fare_distance_m", nullptr},
                 {"station_sequence", Json::array()}, {"edges", Json::array()},
                 {"segments", Json::array()}};
    Json timing = {{"search_ms", 0}, {"recovery_ms", 0}};
    Route route;
    const bool sameStation = fromEnabled && toEnabled && start == end;
    if (fromEnabled && toEnabled && !sameStation) {
        if (algorithm == "dijkstra") {
            auto clock = Clock::now();
            const auto search = dijkstra(state.graph, start, mode, end);
            timing["search_ms"] = elapsed(clock);
            timing["settled"] = search.settled;
            timing["relaxations"] = search.relaxations;
            clock = Clock::now();
            route = recoverDijkstra(state.graph, search, end);
            timing["recovery_ms"] = elapsed(clock);
        } else {
            const auto prepared = state.prepare(mode);
            timing["floyd"] = floydJson(prepared, state.version);
            const auto clock = Clock::now();
            route = prepared.matrix->route(state.graph, start, end);
            timing["search_and_recovery_ms"] = elapsed(clock);
        }
    }
    info["timing"] = std::move(timing);
    if (!route.reachable() && !sameStation) {
        info["message"] = fromEnabled && toEnabled ? "无可达路径" : "起点或终点已停用";
        return info;
    }
    info["reachable"] = true;
    info["objective_weight"] = route.totals.at(mode);
    info["totals"] = metricsJson(route.totals);
    info["message"] = sameStation ? "起点与终点相同，无需移动" : "已找到路线";
    if (sameStation) {
        info["fare_yuan"] = 0;
        info["fare_distance_m"] = 0;
    } else if (usesSuburbanLine(state, route)) {
        info["fare_note"] = "市郊铁路另行计价";
    } else {
        // 同一起终点在市区线网内共用一份最短计费里程。
        if (fareDistance == infinity) {
            Search search = dijkstra(state.fareGraph, start, Mode::Distance, end);
            fareDistance = bestDistance(state.fareGraph, search, end);
        }
        if (fareDistance != infinity) {
            info["fare_distance_m"] = fareDistance;
            info["fare_yuan"] = cityFareYuan(fareDistance);
        } else {
            info["fare_note"] = "无城市轨道计费路径";
        }
    }
    auto& stations = info["station_sequence"];
    auto& segments = info["segments"];
    stations.push_back(start);
    for (const auto edgeIndex : route.edges) {
        const auto& edge = state.graph.edge(edgeIndex);
        info["edges"].push_back(edgeJson(state.graph, edge));
        const StationLine& from = state.graph.node(edge.from);
        const StationLine& to = state.graph.node(edge.to);
        if (edge.type == EdgeType::Transfer) {
            segments.push_back({{"type", "transfer"}, {"station_id", from.stationId}, {"from_line_id", from.lineId},
                                {"to_line_id", to.lineId}, {"edge_ids", {edge.id}}});
        } else {
            stations.push_back(to.stationId);
            if (!segments.empty() && segments.back().at("type") == "ride" &&
                segments.back().at("line_id") == from.lineId) {
                segments.back()["station_ids"].push_back(to.stationId);
                segments.back()["edge_ids"].push_back(edge.id);
            } else {
                segments.push_back({{"type", "ride"}, {"line_id", from.lineId},
                                    {"station_ids", {from.stationId, to.stationId}}, {"edge_ids", {edge.id}}});
            }
        }
    }
    return info;
}

Json sampleReport(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    return {{"median_ms", values.at(values.size() / 2)}, {"samples", values.size()}};
}

} // namespace

Json stationDetails(const Snapshot& state, Id id) {
    selectableStation(state, id);
    const auto& stations = state.json.at("stations");
    auto item = *std::find_if(stations.begin(), stations.end(), [=](const Json& row) { return row.at("id") == id; });
    item["line_ids"] = Json::array();
    for (const StationLine& membership : state.data.memberships) {
        if (membership.stationId == id) {
            item["line_ids"].push_back(membership.lineId);
        }
    }
    item["neighbors"] = Json::array();
    for (const auto vertex : state.graph.statesOf(id)) {
        for (const auto index : state.graph.outgoing(vertex)) item["neighbors"].push_back(edgeJson(state.graph, state.graph.edge(index)));
    }
    for (const auto& station : state.data.stations) if (station.id == id) item["facilities"] = station.facilities;
    item["graph_version"] = state.version;
    return item;
}

Json routeQuery(const Snapshot& state, const Json& request, bool compare) {
    const auto start = requestedStation(state, request, "start_station_id", "start_station_code");
    const auto end = requestedStation(state, request, "end_station_id", "end_station_code");
    Weight fareDistance = infinity;
    if (!compare) return makeRoute(state, start, end, request, fareDistance);
    auto parameters = request;
    Json routes = Json::array();
    for (const auto* mode : {"distance", "time", "transfers"}) {
        parameters["mode"] = mode;
        routes.push_back(makeRoute(state, start, end, parameters, fareDistance));
    }
    return {{"graph_version", state.version}, {"routes", routes}};
}

Json singleSource(const Snapshot& state, const Json& request) {
    const auto id = requestedStation(state, request, "start_station_id", "start_station_code");
    const auto mode = getMode(request);
    if (!selectableStation(state, id)) throw InputError("起点已停用");
    const auto clock = Clock::now();
    const auto search = dijkstra(state.graph, id, mode);
    const auto searchMs = elapsed(clock);
    Json values = Json::array();
    for (const auto& station : state.data.stations) {
        const auto value = station.id == id ? 0 : bestDistance(state.graph, search, station.id);
        values.push_back({{"station_id", station.id}, {"objective_weight", weightJson(value)}});
    }
    return {{"graph_version", state.version}, {"results", values}, {"search_ms", searchMs},
            {"settled", search.settled}, {"relaxations", search.relaxations}};
}

Json prepareQuery(const Snapshot& state, const Json& request) {
    return floydJson(state.prepare(getMode(request)), state.version);
}

Json benchmarkQuery(const Snapshot& state, const Json& request) {
    const auto start = requestedStation(state, request, "start_station_id", "start_station_code");
    const auto end = requestedStation(state, request, "end_station_id", "end_station_code");
    const auto mode = getMode(request);
    if (!selectableStation(state, start) || !selectableStation(state, end)) throw InputError("请选择启用的站点");
    if (start == end) throw InputError("性能对比需要不同的起终点");
    const auto prepared = state.prepare(mode);
    std::vector<double> dTimes, fTimes, prepareTimes;
    const auto floydValue = prepared.matrix->distance(state.graph, start, end);
    Weight dijkstraValue = infinity;
    for (int sample = 0; sample < 11; ++sample) {
        auto clock = Clock::now();
        const auto search = dijkstra(state.graph, start, mode, end);
        const auto dPath = recoverDijkstra(state.graph, search, end);
        dTimes.push_back(elapsed(clock));
        dijkstraValue = dPath.reachable() ? dPath.totals.at(mode) : infinity;
        clock = Clock::now();
        const auto fPath = prepared.matrix->route(state.graph, start, end);
        fTimes.push_back(elapsed(clock));
        if ((fPath.reachable() ? fPath.totals.at(mode) : infinity) != floydValue) {
            throw std::logic_error("Floyd 路径权重与矩阵不一致");
        }
    }
    for (int sample = 0; sample < 3; ++sample) {
        const auto clock = Clock::now();
        const Floyd fresh(state.graph, mode);
        prepareTimes.push_back(elapsed(clock));
        if (fresh.distance(state.graph, start, end) != floydValue) throw std::logic_error("Floyd 缓存不一致");
    }
    return {{"graph_version", state.version}, {"vertices", state.graph.vertexCount()}, {"edges", state.graph.edgeCount()},
            {"dijkstra", sampleReport(std::move(dTimes))}, {"cached_floyd", sampleReport(std::move(fTimes))},
            {"floyd_precompute", sampleReport(std::move(prepareTimes))}, {"matrix_bytes", prepared.matrix->bytes()},
            {"consistent", dijkstraValue == floydValue}, {"objective_weight", weightJson(floydValue)}};
}

Json traceQuery(const Snapshot& fixture, const Json& request) {
    const auto mode = getMode(request);
    const auto algorithm = getAlgorithm(request);
    const auto& graph = fixture.graph;
    Json nodes = Json::array(), steps = Json::array();
    for (Vertex vertex = 0; vertex < graph.vertexCount(); ++vertex) nodes.push_back(stateJson(graph.node(vertex)));
    if (algorithm == "dijkstra") {
        const auto start = fixture.data.stations.front().id;
        std::vector<DijkstraStep> history;
        dijkstra(graph, start, mode, 0, &history);
        for (const DijkstraStep& step : history) {
            Json event = {{"vertex", step.vertex}, {"distance", step.distance},
                          {"kind", step.edge == noEdge ? "settle" : "relax"}};
            if (step.edge != noEdge) {
                event["edge"] = edgeJson(graph, graph.edge(step.edge));
            }
            steps.push_back(std::move(event));
        }
    } else {
        std::vector<FloydStep> history;
        const Floyd demo(graph, mode, &history);
        for (const FloydStep& step : history) {
            Json matrix = Json::array();
            for (const std::vector<Weight>& distances : step.distance) {
                Json row = Json::array();
                for (Weight distance : distances) {
                    row.push_back(weightJson(distance));
                }
                matrix.push_back(std::move(row));
            }
            steps.push_back({{"vertex", step.via}, {"kind", "matrix"}, {"changes", step.changes}, {"matrix", matrix}});
        }
    }
    return {{"algorithm", algorithm}, {"network", fixture.json}, {"nodes", nodes}, {"steps", steps}};
}

} // namespace metro

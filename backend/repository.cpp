#include "repository.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <functional>
#include <system_error>
#if defined(_WIN32)
#include <windows.h>
#endif

namespace metro {
namespace {

const Json& arrayField(const Json& row, const char* key) {
    const auto& value = row.at(key);
    if (!value.is_array()) throw InputError(std::string(key) + " 必须是数组");
    return value;
}

std::string stringField(const Json& row, const char* key, const char* fallback = "") {
    const auto value = row.value(key, std::string(fallback));
    if (value.size() > 4000) throw InputError(std::string(key) + " 内容过长");
    return value;
}

void validatePoint(const Json& row) {
    const bool x = row.contains("map_x") && !row.at("map_x").is_null();
    const bool y = row.contains("map_y") && !row.at("map_y").is_null();
    if (x != y) throw InputError("地图坐标需要同时提供 X 和 Y");
    if (!x) return;
    const auto a = row.at("map_x").get<double>();
    const auto b = row.at("map_y").get<double>();
    if (!std::isfinite(a) || !std::isfinite(b) || a < 0 || a > 2000 || b < 0 || b > 1838) {
        throw InputError("地图坐标超出 2000 × 1838 的范围");
    }
}

Weight weightField(const Json& row, const char* name) {
    return integer(row.at(name), 0, 1000000000, name);
}

const std::map<std::string, std::vector<std::string>> editableFields{
    {"stations", {"name", "description", "map_x", "map_y", "enabled"}},
    {"lines", {"name", "color", "enabled"}},
    {"line_stations", {"station_id", "line_id"}},
    {"ride_edges", {"line_id", "from_station", "to_station", "distance_m", "enabled", "distance_source"}},
    {"transfer_edges", {"station_id", "from_line_id", "to_line_id", "enabled", "note"}},
};

bool refersTo(const Json& item, const std::string& field, Id id) {
    return item.contains(field) && item.at(field) == id;
}

void eraseReferences(Json& rows, const std::function<bool(const Json&)>& matches, bool cascade) {
    for (auto it = rows.begin(); it != rows.end();) {
        if (!matches(*it)) {
            ++it;
        } else if (cascade) {
            it = rows.erase(it);
        } else {
            throw ApiError(409, "该对象仍被其他数据引用，请确认级联删除");
        }
    }
}

void removeReferences(Json& data, const std::string& collection, const Json& row, bool cascade) {
    if (collection == "stations" || collection == "lines") {
        const auto id = idField(row, "id");
        const bool station = collection == "stations";
        eraseReferences(data.at("line_stations"), [&](const Json& item) {
            return refersTo(item, station ? "station_id" : "line_id", id);
        }, cascade);
        eraseReferences(data.at("ride_edges"), [&](const Json& item) {
            return station ? refersTo(item, "from_station", id) || refersTo(item, "to_station", id)
                           : refersTo(item, "line_id", id);
        }, cascade);
        eraseReferences(data.at("transfer_edges"), [&](const Json& item) {
            return station ? refersTo(item, "station_id", id)
                           : refersTo(item, "from_line_id", id) || refersTo(item, "to_line_id", id);
        }, cascade);
        if (station) eraseReferences(data.at("facilities"), [&](const Json& item) {
            return refersTo(item, "station_id", id);
        }, cascade);
    }
    if (collection == "line_stations") {
        const auto station = idField(row, "station_id");
        const auto line = idField(row, "line_id");
        eraseReferences(data.at("ride_edges"), [&](const Json& item) {
            return refersTo(item, "line_id", line) &&
                   (refersTo(item, "from_station", station) || refersTo(item, "to_station", station));
        }, cascade);
        eraseReferences(data.at("transfer_edges"), [&](const Json& item) {
            return refersTo(item, "station_id", station) &&
                   (refersTo(item, "from_line_id", line) || refersTo(item, "to_line_id", line));
        }, cascade);
    }
}

void replaceFile(const std::filesystem::path& from, const std::filesystem::path& to) {
#if defined(_WIN32)
    if (!MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "提交数据文件失败");
    }
#else
    std::filesystem::rename(from, to);
#endif
}

void updateSource(Json& row, const Json& body, const char* weight, const char* source) {
    if (body.contains(weight) && !body.contains(source) &&
        (!row.contains(weight) || row.at(weight) != body.at(weight))) {
        row[source] = "实验数据维护";
    }
}

void applyRecordChanges(Json& row, const std::string& collection, const Json& body) {
    if (collection == "ride_edges") {
        updateSource(row, body, "distance_m", "distance_source");
    }
    for (const std::string& field : editableFields.at(collection)) {
        if (body.contains(field)) {
            row[field] = body[field];
        }
    }
}

void updateTravelTime(Json& edge, bool transfer) {
    if (transfer) {
        edge["time_s"] = 240;
        edge["time_source"] = "固定换乘 4 分钟";
    } else {
        Weight meters = weightField(edge, "distance_m");
        // 40 公里/小时等于每米 0.09 秒，区间时间向上取整。
        edge["time_s"] = (meters * 9 + 99) / 100;
        edge["time_source"] = "按 40 公里/小时估算";
    }
    edge.erase("demo_cost_cent");
}

Json updateNetworkTimes(Json data) {
    for (const char* collection : {"ride_edges", "transfer_edges"}) {
        Json& edges = data.at(collection);
        if (!edges.is_array()) {
            throw InputError(std::string(collection) + " 必须是数组");
        }
        for (Json& edge : edges) {
            updateTravelTime(edge, std::string_view(collection) == "transfer_edges");
        }
    }
    return data;
}

Id allocateId(Json& data) {
    Id id = data.value("next_id", Id{1});
    if (!data.contains("next_id")) {
        for (const auto* key : {"stations", "lines", "ride_edges", "transfer_edges"}) {
            for (const auto& row : data.at(key)) id = std::max(id, idField(row, "id") + 1);
        }
    }
    if (id >= maxJsonInteger) throw ApiError(409, "数据 ID 已用完");
    data["next_id"] = id + 1;
    return id;
}

} // namespace

Id integer(const Json& value, Id min, Id max, const char* field) {
    if (!value.is_number_integer() ||
        (value.is_number_unsigned() && value.get<std::uint64_t>() > static_cast<std::uint64_t>(max))) {
        throw InputError(std::string(field) + " 必须是有效范围内的整数");
    }
    Id result = value.get<Id>();
    if (result < min || result > max) {
        throw InputError(std::string(field) + " 必须是有效范围内的整数");
    }
    return result;
}

Id idField(const Json& row, const char* field) {
    return integer(row.at(field), 1, maxJsonInteger, field);
}

Network parseNetwork(const Json& data) {
    integer(data.at("schema_version"), 1, 1, "schema_version");
    idField(data, "graph_version");
    if (data.contains("next_id")) idField(data, "next_id");
    Network network;
    std::map<Id, std::size_t> stationIndices;
    for (const auto& row : arrayField(data, "stations")) {
        validatePoint(row);
        const auto id = idField(row, "id");
        stationIndices.emplace(id, network.stations.size());
        network.stations.push_back({id, stringField(row, "name"), stringField(row, "description"),
                                    row.value("enabled", true), {}});
    }
    for (const auto& row : arrayField(data, "lines")) {
        Id id = idField(row, "id");
        std::string name = stringField(row, "name");
        // 初始线网的稳定 ID 也用于识别旧快照中已改名的市郊线。
        bool suburban = name == "江跳线" || name == "璧铜线" ||
                        id == 83559013985545LL || id == 250136827208581LL;
        network.lines.push_back({id, name, stringField(row, "color"), row.value("enabled", true), suburban});
    }
    for (const auto& row : arrayField(data, "line_stations")) {
        network.memberships.push_back({idField(row, "station_id"), idField(row, "line_id")});
    }
    for (const auto& row : arrayField(data, "ride_edges")) {
        const auto line = idField(row, "line_id");
        stringField(row, "distance_source");
        stringField(row, "time_source");
        network.edges.push_back({idField(row, "id"), {idField(row, "from_station"), line},
            {idField(row, "to_station"), line}, EdgeType::Ride,
            {weightField(row, "distance_m"), weightField(row, "time_s"), 0},
            row.value("enabled", true)});
    }
    for (const auto& row : arrayField(data, "transfer_edges")) {
        const auto station = idField(row, "station_id");
        stringField(row, "time_source");
        stringField(row, "note");
        network.edges.push_back({idField(row, "id"), {station, idField(row, "from_line_id")},
            {station, idField(row, "to_line_id")}, EdgeType::Transfer,
            {0, weightField(row, "time_s"), 1}, row.value("enabled", true)});
    }
    for (const auto& row : arrayField(data, "facilities")) {
        const auto station = stationIndices.find(idField(row, "station_id"));
        const auto name = stringField(row, "name");
        if (station == stationIndices.end() || name.empty()) throw InputError("设施需要有效站点与名称");
        network.stations[station->second].facilities.push_back(name);
    }
    return network;
}

Json readJson(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("无法打开数据文件：" + path.u8string());
    return Json::parse(file);
}

Snapshot::Snapshot(Json input)
    : json(std::move(input)), data(parseNetwork(json)), graph(data), fareGraph(data, true),
      version(idField(json, "graph_version")) {}

PreparedFloyd Snapshot::prepare(Mode mode) const {
    const auto index = static_cast<std::size_t>(mode);
    std::lock_guard<std::mutex> lock(cacheMutex_.at(index));
    auto& matrix = cache_.at(index);
    if (matrix) return {matrix, 0, true};
    const auto start = std::chrono::steady_clock::now();
    matrix = std::make_shared<Floyd>(graph, mode);
    const auto duration = std::chrono::steady_clock::now() - start;
    return {matrix, std::chrono::duration<double, std::milli>(duration).count(), false};
}

JsonRepository::JsonRepository(std::filesystem::path seed, std::filesystem::path runtime)
    : seed_(std::move(seed)), runtime_(std::move(runtime)) {}

Json JsonRepository::load() const {
    if (!std::filesystem::exists(runtime_)) {
        Json data = readJson(seed_);
        numberStations(data);
        return data;
    }
    Json data = readJson(runtime_);
    if (std::filesystem::exists(seed_)) {
        const Json seed = readJson(seed_);
        numberStations(data, &seed);
    } else {
        numberStations(data);
    }
    return data;
}

void JsonRepository::save(const Json& data) const {
    if (!runtime_.parent_path().empty()) std::filesystem::create_directories(runtime_.parent_path());
    auto temporary = runtime_;
    temporary += ".tmp";
    auto backup = runtime_;
    backup += ".bak";
    auto backupTemporary = backup;
    backupTemporary += ".tmp";
    try {
        std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
        stream.exceptions(std::ios::failbit | std::ios::badbit);
        stream << data.dump(2) << '\n';
        stream.close();
        if (std::filesystem::exists(runtime_)) {
            std::filesystem::copy_file(runtime_, backupTemporary, std::filesystem::copy_options::overwrite_existing);
            replaceFile(backupTemporary, backup);
        }
        replaceFile(temporary, runtime_);
    } catch (...) {
        std::error_code error;
        std::filesystem::remove(temporary, error);
        std::filesystem::remove(backupTemporary, error);
        throw;
    }
}

Store::Store(JsonRepository repository) : repository_(std::move(repository)),
    snapshot_(std::make_shared<Snapshot>(updateNetworkTimes(repository_.load()))) {}

std::shared_ptr<const Snapshot> Store::current() const {
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    return snapshot_;
}

Json Store::mutate(const std::string& collection, std::string_view method, Id id, const Json& body) {
    // 同时只处理一个修改。查询可以继续使用修改前的图。
    std::lock_guard<std::mutex> writeLock(writeMutex_);
    const auto previous = current();
    if (body.contains("graph_version") && idField(body, "graph_version") != previous->version) {
        throw ApiError(409, "数据版本有变化，请刷新后重试");
    }
    auto data = previous->json;
    auto& rows = data.at(collection);
    const bool membership = collection == "line_stations";
    Json result;
    std::size_t editedIndex = 0;
    if (method == "POST") {
        result = Json::object();
        if (!membership) {
            result["id"] = allocateId(data);
            result["enabled"] = body.value("enabled", true);
        }
        applyRecordChanges(result, collection, body);
        if (collection == "ride_edges" || collection == "transfer_edges") {
            updateTravelTime(result, collection == "transfer_edges");
        }
        rows.push_back(result);
        editedIndex = rows.size() - 1;
    } else {
        const auto record = std::find_if(rows.begin(), rows.end(), [&](const Json& row) {
            return membership ? row.at("station_id") == idField(body, "station_id") &&
                                row.at("line_id") == idField(body, "line_id") : row.at("id") == id;
        });
        if (record == rows.end()) throw ApiError(404, "未找到要维护的数据");
        if (method == "DELETE") {
            result = *record;
            removeReferences(data, collection, result, body.value("cascade", false));
            rows.erase(record);
        } else {
            result = *record;
            applyRecordChanges(result, collection, body);
            if (collection == "ride_edges" || collection == "transfer_edges") {
                updateTravelTime(result, collection == "transfer_edges");
            }
            *record = result;
            editedIndex = static_cast<std::size_t>(record - rows.begin());
        }
    }
    if (previous->version == maxJsonInteger) throw ApiError(409, "图版本已用完");
    data["graph_version"] = previous->version + 1;
    numberStations(data);
    if (method != "DELETE") result = rows[editedIndex];
    std::shared_ptr<const Snapshot> candidate = std::make_shared<Snapshot>(std::move(data));
    repository_.save(candidate->json);
    // 保存成功后再换成新图。已经开始的查询仍持有旧图。
    {
        std::lock_guard<std::mutex> lock(snapshotMutex_);
        snapshot_ = candidate;
    }
    return {{"graph_version", candidate->version}, {"record", result}};
}

bool selectableStation(const Snapshot& snapshot, Id id) {
    const auto station = std::find_if(snapshot.data.stations.begin(), snapshot.data.stations.end(),
                                     [&](const auto& item) { return item.id == id; });
    if (station == snapshot.data.stations.end()) throw ApiError(404, "站点不存在");
    return station->enabled;
}

} // namespace metro

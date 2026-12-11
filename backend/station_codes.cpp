#include "repository.hpp"

#include <algorithm>
#include <set>
#include <utility>

namespace metro {
namespace {

bool digits(const std::string& text, std::size_t size) {
    return text.size() == size && text.find_first_not_of("0123456789") == std::string::npos;
}

std::string padded(int number, std::size_t width) {
    std::string text = std::to_string(number);
    return std::string(width - text.size(), '0') + text;
}

using StationOnLine = std::pair<Id, Id>;

StationOnLine stationOnLine(const Json& row) {
    return {idField(row, "station_id"), idField(row, "line_id")};
}

void copySeedCodes(Json& data, const Json& seed) {
    std::map<Id, std::string> lineHints;
    std::map<StationOnLine, std::string> stationHints;
    for (const Json& line : seed.at("lines")) {
        if (line.contains("line_code")) lineHints[idField(line, "id")] = line.at("line_code").get<std::string>();
    }
    for (const Json& row : seed.at("line_stations")) {
        if (row.contains("station_code")) stationHints[stationOnLine(row)] = row.at("station_code").get<std::string>();
    }
    for (Json& line : data.at("lines")) {
        auto hint = lineHints.find(idField(line, "id"));
        if (!line.contains("line_code") && hint != lineHints.end()) line["line_code"] = hint->second;
    }
    for (Json& row : data.at("line_stations")) {
        auto hint = stationHints.find(stationOnLine(row));
        if (!row.contains("station_code") && hint != stationHints.end()) row["station_code"] = hint->second;
    }
}

} // namespace

void numberStations(Json& data, const Json* seed) {
    if (seed != nullptr) copySeedCodes(data, *seed);
    std::map<Id, std::string> lineCodes;
    std::set<std::string> usedPrefixes;
    for (const Json& line : data.at("lines")) {
        if (!line.contains("line_code")) continue;
        std::string prefix = line.at("line_code").get<std::string>();
        if (!digits(prefix, 2)) throw InputError("线号必须是两位数字");
        lineCodes[idField(line, "id")] = prefix;
        usedPrefixes.insert(prefix);
    }
    // 自定义线路从 20 起取未使用的线号，保留既有城市和市郊线号。
    for (Json& line : data.at("lines")) {
        if (line.contains("line_code")) continue;
        std::string prefix;
        for (int offset = 0; offset < 100; ++offset) {
            std::string candidate = padded((20 + offset) % 100, 2);
            if (usedPrefixes.insert(candidate).second) {
                prefix = candidate;
                break;
            }
        }
        if (prefix.empty()) throw InputError("两位线号已用完");
        line["line_code"] = prefix;
        lineCodes[idField(line, "id")] = prefix;
    }

    std::map<std::pair<std::string, Id>, std::string> codes;
    std::map<std::string, Id> owners;
    std::map<std::string, int> lastNumber;
    std::map<Id, std::set<std::string>> stationCodes;
    auto& memberships = data.at("line_stations");
    // 先收集旧编号，再给新增归属编号，避免重新排列旧站。
    for (const Json& row : memberships) {
        Id station = idField(row, "station_id");
        auto line = lineCodes.find(idField(row, "line_id"));
        if (line == lineCodes.end()) throw InputError("站点归属引用了不存在的线路");
        if (!row.contains("station_code")) continue;
        std::string prefix = line->second;
        std::string code = row.at("station_code").get<std::string>();
        if (!digits(code, 5) || code.substr(0, 2) != prefix || code.substr(2) == "000") {
            throw InputError("站点编号必须由两位线号和三位非零站序组成");
        }
        auto owner = owners.find(code);
        auto previous = codes.find({prefix, station});
        if ((owner != owners.end() && owner->second != station) ||
            (previous != codes.end() && previous->second != code)) {
            throw InputError("站点编号冲突");
        }
        owners[code] = station;
        codes[{prefix, station}] = code;
        lastNumber[prefix] = std::max(lastNumber[prefix], std::stoi(code.substr(2)));
    }
    for (Json& row : memberships) {
        Id station = idField(row, "station_id");
        const std::string& prefix = lineCodes.at(idField(row, "line_id"));
        std::string& code = codes[{prefix, station}];
        if (code.empty()) {
            int number = ++lastNumber[prefix];
            if (number > 999) throw InputError("该线号的站点编号已用完");
            code = prefix + padded(number, 3);
        }
        row["station_code"] = code;
        stationCodes[station].insert(code);
    }
    for (Json& station : data.at("stations")) {
        station["station_codes"] = stationCodes[idField(station, "id")];
    }
}

Id stationIdByCode(const Snapshot& state, const std::string& code) {
    if (!digits(code, 5)) throw InputError("站点编号必须是五位字符串，保留前导零");
    for (const Json& row : state.json.at("line_stations")) {
        if (row.contains("station_code") && row.at("station_code") == code) return idField(row, "station_id");
    }
    throw ApiError(404, "站点编号不存在");
}

} // namespace metro

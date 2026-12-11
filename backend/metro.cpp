#include "metro.hpp"

#include <set>
#include <utility>

namespace metro {

Weight addWeights(Weight first, Weight second) {
    if (first == infinity || second >= infinity - first) {
        return infinity;
    }
    return first + second;
}

Weight Metrics::at(Mode mode) const {
    switch (mode) {
        case Mode::Distance: return distance;
        case Mode::Time: return time;
        case Mode::Transfers: return transfers;
    }
    throw std::logic_error("Invalid route mode");
}

void Metrics::add(const Metrics& other) {
    Weight newDistance = addWeights(distance, other.distance);
    Weight newTime = addWeights(time, other.time);
    Weight newTransfers = addWeights(transfers, other.transfers);
    if (newDistance == infinity || newTime == infinity || newTransfers == infinity) {
        throw std::overflow_error("路径累计权重超出可表示范围");
    }
    distance = newDistance;
    time = newTime;
    transfers = newTransfers;
}

Graph::Graph(const Network& data, bool cityOnly) {
    std::map<Id, bool> stations;
    std::map<Id, bool> lines;

    // 先登记站点和线路，建边时才能检查端点是否存在。
    for (const Station& station : data.stations) {
        if (station.id <= 0 || station.name.find_first_not_of(" \t\r\n") == std::string::npos) {
            throw InputError("站点 ID 必须为正数，站名不能为空");
        }
        if (stations.count(station.id) != 0) {
            throw InputError("站点 ID 重复");
        }
        stations[station.id] = station.enabled;
        stationStates_[station.id] = {};
    }
    for (const Line& line : data.lines) {
        bool validColor = line.color.size() == 7 && line.color[0] == '#' &&
            line.color.find_first_not_of("0123456789ABCDEFabcdef", 1) == std::string::npos;
        if (line.id <= 0 || line.name.find_first_not_of(" \t\r\n") == std::string::npos || !validColor) {
            throw InputError("线路需要正数 ID、名称和 #RRGGBB 颜色");
        }
        if (lines.count(line.id) != 0) {
            throw InputError("线路 ID 重复");
        }
        lines[line.id] = line.enabled && !(cityOnly && line.suburban);
    }

    // 站点 ID 和线路 ID 组成查询键。停用的组合也登记，但没有顶点下标。
    std::map<std::pair<Id, Id>, Vertex> vertexByStationLine;
    for (const StationLine& membership : data.memberships) {
        auto station = stations.find(membership.stationId);
        auto line = lines.find(membership.lineId);
        if (station == stations.end() || line == lines.end()) {
            throw InputError("站点归属引用了不存在的站点或线路");
        }

        std::pair<Id, Id> key{membership.stationId, membership.lineId};
        if (vertexByStationLine.count(key) != 0) {
            throw InputError("站点与线路的归属关系重复");
        }
        if (station->second && line->second) {
            Vertex vertex = nodes_.size();
            nodes_.push_back(membership);
            stationStates_[membership.stationId].push_back(vertex);
            vertexByStationLine[key] = vertex;
        } else {
            vertexByStationLine[key] = noVertex;
        }
    }

    adjacency_.resize(nodes_.size());
    std::set<Id> edgeIds;
    for (const EdgeData& edge : data.edges) {
        if (edge.id <= 0 || edgeIds.count(edge.id) != 0) {
            throw InputError("边 ID 必须为正数且全局唯一");
        }
        edgeIds.insert(edge.id);

        auto from = vertexByStationLine.find({edge.from.stationId, edge.from.lineId});
        auto to = vertexByStationLine.find({edge.to.stationId, edge.to.lineId});
        if (from == vertexByStationLine.end() || to == vertexByStationLine.end()) {
            throw InputError("边的端点缺少对应线路归属");
        }

        for (Weight weight : {edge.weights.distance, edge.weights.time}) {
            if (weight < 0 || weight == infinity) {
                throw InputError("边权必须是非负整数，且小于 INT64_MAX");
            }
        }
        bool sameStation = edge.from.stationId == edge.to.stationId;
        bool sameLine = edge.from.lineId == edge.to.lineId;
        if (edge.type == EdgeType::Ride) {
            if (sameStation || !sameLine || edge.weights.transfers != 0) {
                throw InputError("乘车边必须连接同一线路上的不同站点");
            }
        } else if (!sameStation || sameLine || edge.weights.distance != 0 || edge.weights.transfers != 1) {
            throw InputError("换乘边必须连接同站的不同线路，轨道距离为 0");
        }

        // 忽略停用的边。每条边只加到它的起点，所以这是有向图。
        if (!edge.enabled || from->second == noVertex || to->second == noVertex) {
            continue;
        }
        Vertex start = from->second;
        Vertex end = to->second;
        adjacency_[start].push_back(edges_.size());
        edges_.push_back({edge.id, start, end, edge.type, edge.weights});
    }
}

const std::vector<Vertex>& Graph::statesOf(Id station) const {
    auto found = stationStates_.find(station);
    if (found == stationStates_.end()) {
        throw InputError("站点 ID 不存在");
    }
    return found->second;
}

} // namespace metro

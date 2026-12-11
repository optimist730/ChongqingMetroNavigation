#include "metro.hpp"

#include <algorithm>

namespace metro {
namespace {

Vertex closestVertex(const Graph& graph, const Search& search, Id station) {
    Vertex best = noVertex;
    Weight bestDistance = infinity;
    for (Vertex vertex : graph.statesOf(station)) {
        if (search.distance[vertex] < bestDistance) {
            best = vertex;
            bestDistance = search.distance[vertex];
        }
    }
    return best;
}

} // namespace

Search dijkstra(const Graph& graph, Id start, Mode mode, Id target, std::vector<DijkstraStep>* steps) {
    const auto vertexCount = graph.vertexCount();
    Search result;
    result.distance.assign(vertexCount, infinity);
    result.predecessor.assign(vertexCount, noEdge);
    std::vector<bool> settled(vertexCount, false);
    if (target != 0) {
        graph.statesOf(target); // 同时检查目标站 ID 是否有效
    }

    // 可以从起点站的任意一条在用线路出发，初始代价都是 0。
    for (Vertex vertex : graph.statesOf(start)) {
        result.distance[vertex] = 0;
    }

    for (Vertex round = 0; round < vertexCount; ++round) {
        // 贪心选点：找出尚未确定且当前代价最小的可达顶点。
        Vertex from = noVertex;
        Weight best = infinity;
        for (Vertex vertex = 0; vertex < vertexCount; ++vertex) {
            if (!settled[vertex] && result.distance[vertex] < best) {
                from = vertex;
                best = result.distance[vertex];
            }
        }
        if (from == noVertex) break;

        settled[from] = true;
        ++result.settled;
        if (steps != nullptr) {
            steps->push_back({from, noEdge, best});
        }
        if (target != 0 && graph.node(from).stationId == target) {
            break;
        }

        for (EdgeIndex edgeIndex : graph.outgoing(from)) {
            const Edge& edge = graph.edge(edgeIndex);
            Vertex to = edge.to;
            Weight newDistance = addWeights(best, edge.weights.at(mode));
            if (newDistance < result.distance[to]) {
                result.distance[to] = newDistance;
                result.predecessor[to] = edgeIndex;
                ++result.relaxations;
                if (steps != nullptr) {
                    steps->push_back({to, edgeIndex, newDistance});
                }
            }
        }
    }
    return result;
}

Weight bestDistance(const Graph& graph, const Search& search, Id station) {
    Vertex best = closestVertex(graph, search, station);
    if (best == noVertex) {
        return infinity;
    }
    return search.distance[best];
}

Route recoverDijkstra(const Graph& graph, const Search& search, Id to) {
    Route route;
    Vertex vertex = closestVertex(graph, search, to);
    if (vertex == noVertex) {
        return route;
    }
    // 从终点顺着前驱边往回走，最后反转成乘车顺序。
    while (search.predecessor[vertex] != noEdge) {
        if (route.edges.size() >= graph.vertexCount()) {
            throw std::logic_error("Dijkstra 前驱链异常");
        }
        EdgeIndex edgeIndex = search.predecessor[vertex];
        const Edge& edge = graph.edge(edgeIndex);
        route.edges.push_back(edgeIndex);
        route.totals.add(edge.weights);
        vertex = edge.from;
    }
    std::reverse(route.edges.begin(), route.edges.end());
    route.start = vertex;
    return route;
}

Floyd::Floyd(const Graph& graph, Mode mode, std::vector<FloydStep>* steps) : size_(graph.vertexCount()) {
    if (size_ > 1500) {
        throw InputError("Floyd 实验支持至多 1500 个站点—线路状态");
    }
    distance_.assign(size_, std::vector<Weight>(size_, infinity));
    firstEdge_.assign(size_, std::vector<EdgeIndex>(size_, noEdge));
    for (Vertex i = 0; i < size_; ++i) {
        distance_[i][i] = 0;
    }
    for (EdgeIndex index = 0; index < graph.edgeCount(); ++index) {
        const Edge& edge = graph.edge(index);
        Weight weight = edge.weights.at(mode);
        if (weight < distance_[edge.from][edge.to]) {
            distance_[edge.from][edge.to] = weight;
            firstEdge_[edge.from][edge.to] = index;
        }
    }

    // 动态规划：每轮新增一个可用的中转顶点 k，比较原代价和经过 k 的代价。
    for (Vertex k = 0; k < size_; ++k) {
        std::size_t changes = 0;
        for (Vertex i = 0; i < size_; ++i) {
            if (distance_[i][k] == infinity) {
                continue;
            }
            for (Vertex j = 0; j < size_; ++j) {
                Weight throughK = addWeights(distance_[i][k], distance_[k][j]);
                if (throughK < distance_[i][j]) {
                    distance_[i][j] = throughK;
                    firstEdge_[i][j] = firstEdge_[i][k];
                    ++changes;
                }
            }
        }
        if (steps != nullptr) {
            steps->push_back({k, changes, distance_});
        }
    }
}

Floyd::BestPair Floyd::bestPair(const Graph& graph, Id from, Id to) const {
    const std::vector<Vertex>& starts = graph.statesOf(from);
    const std::vector<Vertex>& ends = graph.statesOf(to);
    BestPair best{infinity, noVertex, noVertex};
    for (Vertex start : starts) {
        for (Vertex end : ends) {
            if (distance_[start][end] < best.weight) {
                best = {distance_[start][end], start, end};
            }
        }
    }
    return best;
}

Weight Floyd::distance(const Graph& graph, Id from, Id to) const {
    return bestPair(graph, from, to).weight;
}

Route Floyd::route(const Graph& graph, Id from, Id to) const {
    BestPair best = bestPair(graph, from, to);
    Route route;
    if (best.weight == infinity) {
        return route;
    }
    route.start = best.from;
    Vertex vertex = best.from;
    while (vertex != best.to) {
        EdgeIndex index = firstEdge_[vertex][best.to];
        if (index == noEdge || route.edges.size() >= size_) {
            throw std::logic_error("Floyd 首跳链异常");
        }
        const Edge& edge = graph.edge(index);
        route.edges.push_back(index);
        route.totals.add(edge.weights);
        vertex = edge.to;
    }
    return route;
}

std::size_t Floyd::bytes() const {
    return size_ * size_ * (sizeof(Weight) + sizeof(EdgeIndex));
}

} // namespace metro

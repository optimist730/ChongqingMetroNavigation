#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace metro {

using Id = std::int64_t;
using Weight = std::int64_t;
using Vertex = std::size_t;
using EdgeIndex = std::size_t;
constexpr Weight infinity = std::numeric_limits<Weight>::max();
constexpr Vertex noVertex = std::numeric_limits<Vertex>::max();
constexpr EdgeIndex noEdge = std::numeric_limits<EdgeIndex>::max();

struct InputError : std::runtime_error { using std::runtime_error::runtime_error; };

enum class Mode { Distance, Time, Transfers };
enum class EdgeType { Ride, Transfer };

struct Metrics {
    Weight distance = 0;
    Weight time = 0;
    Weight transfers = 0;
    Weight at(Mode mode) const;
    void add(const Metrics& other);
};

struct Station {
    Id id;
    std::string name;
    std::string description;
    bool enabled = true;
    std::vector<std::string> facilities;
};

struct Line {
    Id id;
    std::string name;
    std::string color;
    bool enabled = true;
    bool suburban = false;
};

// 同一个换乘站，在不同线路上各有一个顶点。
struct StationLine {
    Id stationId;
    Id lineId;
};

struct EdgeData {
    Id id;
    StationLine from;
    StationLine to;
    EdgeType type;
    Metrics weights;
    bool enabled = true;
};

struct Network {
    std::vector<Station> stations;
    std::vector<Line> lines;
    std::vector<StationLine> memberships;
    std::vector<EdgeData> edges;
};

struct Edge {
    Id id;
    Vertex from;
    Vertex to;
    EdgeType type;
    Metrics weights;
};

class Graph {
public:
    explicit Graph(const Network& data, bool cityOnly = false);
    std::size_t vertexCount() const { return nodes_.size(); }
    std::size_t edgeCount() const { return edges_.size(); }
    const StationLine& node(Vertex vertex) const { return nodes_.at(vertex); }
    const Edge& edge(EdgeIndex index) const { return edges_.at(index); }
    const std::vector<EdgeIndex>& outgoing(Vertex vertex) const { return adjacency_.at(vertex); }
    const std::vector<Vertex>& statesOf(Id station) const;

private:
    std::vector<StationLine> nodes_;
    // 邻接表的每一行存这个顶点发出的边在 edges_ 里的下标。
    std::vector<Edge> edges_;
    std::vector<std::vector<EdgeIndex>> adjacency_;
    std::map<Id, std::vector<Vertex>> stationStates_;
};

struct Search {
    std::vector<Weight> distance;
    std::vector<EdgeIndex> predecessor;
    std::size_t settled = 0;
    std::size_t relaxations = 0;
};

struct Route {
    Vertex start = noVertex;
    std::vector<EdgeIndex> edges;
    Metrics totals;
    bool reachable() const { return start != noVertex; }
};

// 步骤演示接口传入记录表。普通查询直接传默认参数。
struct DijkstraStep {
    Vertex vertex;
    EdgeIndex edge; // noEdge 表示确定顶点，其余值表示松弛了哪条边
    Weight distance;
};

struct FloydStep {
    Vertex via;
    std::size_t changes;
    std::vector<std::vector<Weight>> distance;
};

// target 为 0 时查到所有可达站点，否则到目标站就可以停。
Search dijkstra(const Graph& graph, Id start, Mode mode, Id target = 0,
                std::vector<DijkstraStep>* steps = nullptr);
Route recoverDijkstra(const Graph& graph, const Search& search, Id to);
Weight bestDistance(const Graph& graph, const Search& search, Id station);

class Floyd {
public:
    Floyd(const Graph& graph, Mode mode, std::vector<FloydStep>* steps = nullptr);
    Weight distance(const Graph& graph, Id from, Id to) const;
    Route route(const Graph& graph, Id from, Id to) const;
    std::size_t bytes() const;

private:
    struct BestPair {
        Weight weight;
        Vertex from;
        Vertex to;
    };
    BestPair bestPair(const Graph& graph, Id from, Id to) const;
    std::size_t size_;
    std::vector<std::vector<Weight>> distance_;
    std::vector<std::vector<EdgeIndex>> firstEdge_;
};

// 无限大表示不通，累加之前也要防止整数溢出。
Weight addWeights(Weight first, Weight second);

} // namespace metro

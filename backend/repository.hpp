#pragma once

#include "metro.hpp"
#include <nlohmann/json.hpp>

#include <array>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string_view>

namespace metro {

using Json = nlohmann::json;

struct ApiError : InputError {
    int status;
    ApiError(int statusCode, const std::string& message) : InputError(message), status(statusCode) {}
};

constexpr Id maxJsonInteger = 9007199254740991LL;
Id integer(const Json& value, Id min, Id max, const char* field);
Id idField(const Json& row, const char* field);
Network parseNetwork(const Json& data);
Json readJson(const std::filesystem::path& path);

struct PreparedFloyd {
    std::shared_ptr<const Floyd> matrix;
    double preparationMs;
    bool cached;
};

class Snapshot {
public:
    explicit Snapshot(Json input);
    PreparedFloyd prepare(Mode mode) const;

    const Json json;
    const Network data;
    const Graph graph;
    const Graph fareGraph;
    const Id version;

private:
    mutable std::array<std::mutex, 3> cacheMutex_;
    mutable std::array<std::shared_ptr<const Floyd>, 3> cache_;
};

class JsonRepository {
public:
    JsonRepository(std::filesystem::path seed, std::filesystem::path runtime);
    Json load() const;
    void save(const Json& data) const;

private:
    std::filesystem::path seed_, runtime_;
};

class Store {
public:
    explicit Store(JsonRepository repository);
    std::shared_ptr<const Snapshot> current() const;
    Json mutate(const std::string& collection, std::string_view method, Id id, const Json& body);

private:
    JsonRepository repository_;
    std::mutex writeMutex_;
    mutable std::mutex snapshotMutex_;
    std::shared_ptr<const Snapshot> snapshot_;
};

bool selectableStation(const Snapshot& snapshot, Id id);
void numberStations(Json& data, const Json* seed = nullptr);
Id stationIdByCode(const Snapshot& state, const std::string& code);

} // namespace metro

#pragma once

#include "repository.hpp"

namespace metro {

Json stationDetails(const Snapshot& state, Id id);
Json routeQuery(const Snapshot& state, const Json& request, bool compare = false);
Json singleSource(const Snapshot& state, const Json& request);
Json prepareQuery(const Snapshot& state, const Json& request);
Json benchmarkQuery(const Snapshot& state, const Json& request);
Json traceQuery(const Snapshot& fixture, const Json& request);

} // namespace metro

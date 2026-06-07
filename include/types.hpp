#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace gtfs {

// A transit stop (node in the graph).
struct Stop {
    int         node_index;
    std::string stop_id;
    std::string stop_name;
    double      lat;
    double      lon;
};

// A time-dependent connection between stops.
// Strictly 20 bytes to ensure cache-friendly adjacency lists.
struct Edge {
    int32_t  to_node;
    int32_t  trip_id;
    int32_t  departure_sec;
    int32_t  arrival_sec;
    int32_t  route_idx;
};
static_assert(sizeof(Edge) == 20, "Edge must be exactly 20 bytes");

// Lightweight metadata for route display.
struct RouteInfo {
    std::string route_id;
    std::string short_name;
};

// Represents a single stop within a computed route.
struct StopOnRoute {
    int         node_index;
    std::string stop_id;
    std::string stop_name;
    double      lat;
    double      lon;
    int32_t     arrival_sec;
};

// The final routing query result.
struct QueryResult {
    bool                      found;
    std::vector<StopOnRoute>  path;
    int32_t                   total_time_sec;
    int64_t                   engine_ms;
};

} // namespace gtfs
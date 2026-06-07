#pragma once

#include "types.hpp"
#include "csv_parser.hpp"

#include <vector>
#include <string>
#include <string_view>
#include <unordered_map>
#include <chrono>

namespace gtfs {

// Stats returned by Graph::build() for performance logging.
struct BuildStats {
    std::size_t stop_count;
    std::size_t edge_count;
    std::size_t route_count;
    int64_t     parse_ms;
};

// In-memory GTFS graph. Owned by the system; read-only during routing.
class Graph {
public:
    Graph() = default;

    Graph(const Graph&) = delete;
    Graph& operator=(const Graph&) = delete;

    // Parses GTFS files and constructs adjacency list.
    BuildStats build(const std::string& gtfs_dir);

    // O(1) Lookups
    int node_index_of(std::string_view stop_id) const;
    const Stop& stop_at(int node_index) const;
    const std::vector<Edge>& edges_from(int node_index) const;
    int node_count() const;
    const RouteInfo& route_info(int route_idx) const;

    // O(N) Haversine scan to find closest stop.
    int nearest_stop(double lat, double lon) const;

    // Day 5 serialization stubs.
    void serialize(const std::string& filepath) const;
    void deserialize(const std::string& filepath);

private:
    std::vector<Stop>               stops_;
    std::vector<std::vector<Edge>>  adj_;
    std::vector<RouteInfo>          routes_;

    std::unordered_map<std::string, int>  stop_id_to_node_;
    std::unordered_map<std::string, int>  trip_id_str_to_int_;
    std::unordered_map<std::string, int>  route_id_str_to_int_;
    std::unordered_map<int, int>          trip_to_route_;

    void parse_stops(const std::string& filepath);
    void parse_routes(const std::string& filepath);
    void parse_trips(const std::string& filepath);
    void parse_stop_times(const std::string& filepath);
};

// Distance in meters between coordinates.
double haversine(double lat1, double lon1, double lat2, double lon2);

} // namespace gtfs
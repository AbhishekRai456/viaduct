#pragma once

#include "types.hpp"
#include "graph.hpp"
#include <unordered_set>
#include <vector>
#include <cstdint>

namespace gtfs {

// Query parameters for route finding.
struct RouterConfig {
    double  from_lat, from_lon;
    double  to_lat, to_lon;
    int32_t depart_after_sec;
};

// Time-dependent Dijkstra engine with outage support.
class Router {
public:
    explicit Router(const Graph& graph);
    
    Router(const Router&) = delete;
    Router& operator=(const Router&) = delete;

    // Outage management: toggle stops as blocked/unbolcked.
    void block_stop(int node_index);
    void unblock_stop(int node_index);
    bool toggle_stop(int node_index);
    void set_blocked(const std::vector<int>& node_indices);
    void clear_blocked();
    bool is_blocked(int node_index) const;

    // Computes shortest path using time-dependent Dijkstra.
    QueryResult find_route(const RouterConfig& config);

private:
    const Graph&               graph_;
    std::unordered_set<int>    blocked_nodes_;

    // Dijkstra state (pre-allocated to avoid query-time heap churn).
    std::vector<int32_t>       dist_;
    std::vector<int>           prev_node_;

    QueryResult reconstruct_path(int src, int dest, int32_t depart_sec) const;
};

// Input/Output helpers for JSON-based pipe communication.
struct QueryInput {
    RouterConfig      config;
    std::vector<int>  blocked_node_indices;
};

bool parse_query_json(const std::string& json_str, QueryInput& out, std::string& err_out);
std::string serialize_result_json(const QueryResult& result);

} // namespace gtfs
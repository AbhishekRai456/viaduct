#include "router.hpp"

#include <algorithm>
#include <chrono>
#include <climits>
#include <cstdio>
#include <queue>
#include <sstream>
#include <stdexcept>

namespace gtfs {

Router::Router(const Graph& graph) : graph_(graph) {}

void Router::block_stop(int node_index)
{
    blocked_nodes_.insert(node_index);
}

void Router::unblock_stop(int node_index)
{
    blocked_nodes_.erase(node_index);
}

bool Router::toggle_stop(int node_index)
{
    if (blocked_nodes_.count(node_index)) {
        blocked_nodes_.erase(node_index);
        return false;
    }
    blocked_nodes_.insert(node_index);
    return true;
}

void Router::set_blocked(const std::vector<int>& node_indices)
{
    blocked_nodes_.clear();
    for (int idx : node_indices)
        blocked_nodes_.insert(idx);
}

void Router::clear_blocked()
{
    blocked_nodes_.clear();
}

bool Router::is_blocked(int node_index) const
{
    return blocked_nodes_.count(node_index) > 0;
}

// Time-dependent Dijkstra: edge weights depend on the current arrival time.
// Min-heap prioritizes the earliest arrival time: {arrival_sec, node_index}
QueryResult Router::find_route(const RouterConfig& config)
{
    const auto wall_start = std::chrono::high_resolution_clock::now();

    const int N = graph_.node_count();

    // Find nearest stops
    const int src  = graph_.nearest_stop(config.from_lat, config.from_lon);
    const int dest = graph_.nearest_stop(config.to_lat,   config.to_lon);

    if (src < 0 || dest < 0) {
        return QueryResult{false, {}, 0, 0};
    }

    // Reset state. INT32_MAX = unreached, -1 = no predecessor.
    dist_.assign(N, INT32_MAX);
    prev_node_.assign(N, -1);

    using State = std::pair<int32_t, int>;
    std::priority_queue<State, std::vector<State>, std::greater<State>> pq;

    dist_[src] = config.depart_after_sec;
    pq.push({config.depart_after_sec, src});

    // Main Dijkstra loop
    while (!pq.empty()) {
        const auto [cur_time, u] = pq.top();
        pq.pop();

        // Lazy deletion of stale heap entries
        if (cur_time > dist_[u]) continue;

        // Early exit: destination settled
        if (u == dest) break;

        const auto& edges = graph_.edges_from(u);

        // Edges are sorted by departure time. Binary search to skip already departed trips.
        auto it = std::lower_bound(
            edges.begin(), edges.end(), cur_time,
            [](const Edge& e, int32_t t) { return e.departure_sec < t; }
        );

        for (; it != edges.end(); ++it) {
            const Edge& e = *it;

            if (blocked_nodes_.count(e.to_node)) continue;

            // Cost is the arrival time (inherently includes wait + travel time).
            if (e.arrival_sec < dist_[e.to_node]) {
                dist_[e.to_node] = e.arrival_sec;
                prev_node_[e.to_node] = u;
                pq.push({e.arrival_sec, e.to_node});
            }
        }
    }

    // Measure raw routing time before path reconstruction
    const auto wall_end = std::chrono::high_resolution_clock::now();
    const int64_t engine_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            wall_end - wall_start).count();

    // Destination unreachable
    if (dist_[dest] == INT32_MAX) {
        return QueryResult{false, {}, 0, engine_ms};
    }

    QueryResult result = reconstruct_path(src, dest, config.depart_after_sec);
    result.engine_ms = engine_ms;
    return result;
}

// Walk back from dest to src to build the final path array.
QueryResult Router::reconstruct_path(int src_node, int dest_node,
                                      int32_t depart_sec) const
{
    QueryResult result;
    result.found = true;

    // Trace backwards
    std::vector<int> nodes;
    for (int cur = dest_node; cur != -1; cur = prev_node_[cur])
        nodes.push_back(cur);

    // prev_node_[src_node] is -1, so loop terminates after pushing src.
    std::reverse(nodes.begin(), nodes.end());

    result.path.reserve(nodes.size());
    for (int idx : nodes) {
        const Stop& s = graph_.stop_at(idx);
        result.path.push_back(StopOnRoute{
            s.node_index,
            s.stop_id,
            s.stop_name,
            s.lat,
            s.lon,
            dist_[idx]
        });
    }

    result.total_time_sec = dist_[dest_node] - depart_sec;
    return result;
}

// Hand-rolled JSON parser to avoid external dependencies. 
// Expects a flat, predictable structure from the Node.js caller.
bool parse_query_json(const std::string& json_str,
                      QueryInput&        out,
                      std::string&       err_out)
{
    // Helper to extract double fields
    auto parse_double = [&](const char* key, double& val) -> bool {
        const std::string needle = std::string("\"") + key + "\"";
        const auto pos = json_str.find(needle);
        if (pos == std::string::npos) {
            err_out = std::string("missing key: ") + key;
            return false;
        }
        const auto colon = json_str.find(':', pos);
        if (colon == std::string::npos) { err_out = "malformed JSON"; return false; }
        if (std::sscanf(json_str.c_str() + colon + 1, " %lf", &val) != 1) {
            err_out = std::string("bad value for key: ") + key;
            return false;
        }
        return true;
    };

    // Helper to extract int32_t fields
    auto parse_int = [&](const char* key, int32_t& val) -> bool {
        const std::string needle = std::string("\"") + key + "\"";
        const auto pos = json_str.find(needle);
        if (pos == std::string::npos) {
            err_out = std::string("missing key: ") + key;
            return false;
        }
        const auto colon = json_str.find(':', pos);
        if (colon == std::string::npos) { err_out = "malformed JSON"; return false; }
        int tmp = 0;
        if (std::sscanf(json_str.c_str() + colon + 1, " %d", &tmp) != 1) {
            err_out = std::string("bad value for key: ") + key;
            return false;
        }
        val = static_cast<int32_t>(tmp);
        return true;
    };

    // Parse required scalar fields
    if (!parse_double("from_lat",   out.config.from_lat))   return false;
    if (!parse_double("from_lon",   out.config.from_lon))   return false;
    if (!parse_double("to_lat",     out.config.to_lat))     return false;
    if (!parse_double("to_lon",     out.config.to_lon))     return false;
    if (!parse_int   ("depart_sec", out.config.depart_after_sec)) return false;

    // Parse optional "blocked": [n, n, n] array
    out.blocked_node_indices.clear();
    const auto arr_start = json_str.find("\"blocked\"");
    if (arr_start != std::string::npos) {
        const auto bracket = json_str.find('[', arr_start);
        const auto bracket_end = json_str.find(']', bracket);
        if (bracket != std::string::npos && bracket_end != std::string::npos) {
            std::string arr = json_str.substr(bracket + 1,
                                              bracket_end - bracket - 1);
            std::istringstream ss(arr);
            std::string token;
            while (std::getline(ss, token, ',')) {
                try {
                    int v = std::stoi(token);
                    out.blocked_node_indices.push_back(v);
                } catch (...) {}
            }
        }
    }

    return true;
}

// Manual JSON string builder
std::string serialize_result_json(const QueryResult& result)
{
    if (!result.found) {
        return "{\"found\":false,\"error\":\"No route found\"}";
    }

    std::string out;
    out.reserve(512 + result.path.size() * 128);

    char buf[256];
    out += "{\"found\":true,\"route\":[";

    for (std::size_t i = 0; i < result.path.size(); ++i) {
        const StopOnRoute& s = result.path[i];
        if (i > 0) out += ',';

        // Escape quotes in stop_name for valid JSON
        std::string name = s.stop_name;
        for (std::size_t j = 0; j < name.size(); ++j) {
            if (name[j] == '"') { name.insert(j, "\\"); ++j; }
        }

        std::snprintf(buf, sizeof(buf),
            "{\"stop_id\":\"%s\",\"stop_name\":\"%s\","
            "\"lat\":%.6f,\"lon\":%.6f,\"arrival_sec\":%d,\"node_idx\":%d}",
            s.stop_id.c_str(), name.c_str(),
            s.lat, s.lon, static_cast<int>(s.arrival_sec),
            static_cast<int>(s.node_index));
        out += buf;
    }

    std::snprintf(buf, sizeof(buf),
        "],\"total_time_sec\":%d,\"engine_ms\":%lld}",
        static_cast<int>(result.total_time_sec),
        static_cast<long long>(result.engine_ms));
    out += buf;

    return out;
}

} // namespace gtfs
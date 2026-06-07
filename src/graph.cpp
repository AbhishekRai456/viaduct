#include "graph.hpp"
#include "haversine.hpp"

#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <limits>

namespace gtfs {

// Orchestrates the four-phase GTFS ingestion and returns build performance metrics.
BuildStats Graph::build(const std::string& gtfs_dir) {
    const auto t0 = std::chrono::high_resolution_clock::now();

    parse_stops(gtfs_dir + "/stops.txt");
    parse_routes(gtfs_dir + "/routes.txt");
    parse_trips(gtfs_dir + "/trips.txt");
    parse_stop_times(gtfs_dir + "/stop_times.txt");

    const auto t1 = std::chrono::high_resolution_clock::now();
    const int64_t ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();

    std::size_t total_edges = 0;
    for (const auto& bucket : adj_) total_edges += bucket.size();

    return BuildStats{ stops_.size(), total_edges, routes_.size(), ms };
}

void Graph::parse_stops(const std::string& filepath) {
    CsvParser p(filepath);
    stops_.reserve(64'000);

    p.parse([this](const CsvParser::Row& row) -> bool {
        const std::string_view id = row["stop_id"];
        const std::string_view name = row["stop_name"];
        const std::string_view lat = row["stop_lat"];
        const std::string_view lon = row["stop_lon"];

        if (id.empty() || lat.empty() || lon.empty()) return true;

        Stop s;
        s.node_index = static_cast<int>(stops_.size());
        s.stop_id = std::string(id);
        s.stop_name = std::string(name);
        try {
            s.lat = std::stod(std::string(lat));
            s.lon = std::stod(std::string(lon));
        } catch (...) { return true; }

        stop_id_to_node_[s.stop_id] = s.node_index;
        stops_.push_back(std::move(s));
        return true;
    });

    adj_.resize(stops_.size());
}

void Graph::parse_routes(const std::string& filepath) {
    CsvParser p(filepath);
    routes_.reserve(512);

    p.parse([this](const CsvParser::Row& row) -> bool {
        const std::string_view id = row["route_id"];
        const std::string_view short_name = row["route_short_name"];
        if (id.empty()) return true;

        const int idx = static_cast<int>(routes_.size());
        route_id_str_to_int_[std::string(id)] = idx;
        routes_.push_back(RouteInfo{ std::string(id), std::string(short_name) });
        return true;
    });
}

void Graph::parse_trips(const std::string& filepath) {
    CsvParser p(filepath);
    trip_id_str_to_int_.reserve(64'000);

    p.parse([this](const CsvParser::Row& row) -> bool {
        const std::string_view trip_id = row["trip_id"];
        const std::string_view route_id = row["route_id"];
        if (trip_id.empty()) return true;

        const std::string trip_key(trip_id);
        if (trip_id_str_to_int_.count(trip_key)) return true;

        const int trip_int = static_cast<int>(trip_id_str_to_int_.size());
        trip_id_str_to_int_[trip_key] = trip_int;

        auto rit = route_id_str_to_int_.find(std::string(route_id));
        trip_to_route_[trip_int] = (rit != route_id_str_to_int_.end()) ? rit->second : 0;
        return true;
    });
}

// Flat-sort strategy: accumulates all legs, sorts by trip+sequence, then creates edges.
// This is significantly more cache-friendly than per-trip hash maps.
void Graph::parse_stop_times(const std::string& filepath) {
    struct RawLeg {
        int32_t trip_int, stop_sequence, node_index, arrival_sec, departure_sec;
    };

    std::vector<RawLeg> legs;
    legs.reserve(1'000'000);

    CsvParser p(filepath);
    p.parse([this, &legs](const CsvParser::Row& row) -> bool {
        auto tit = trip_id_str_to_int_.find(std::string(row["trip_id"]));
        auto sit = stop_id_to_node_.find(std::string(row["stop_id"]));
        if (tit == trip_id_str_to_int_.end() || sit == stop_id_to_node_.end()) return true;

        const int32_t arr = parse_time_to_seconds(row["arrival_time"]);
        const int32_t dep = parse_time_to_seconds(row["departure_time"]);
        if (arr < 0 || dep < 0) return true;

        int32_t seq = 0;
        for (char c : row["stop_sequence"]) seq = seq * 10 + (c - '0');

        legs.push_back({ tit->second, seq, sit->second, arr, dep });
        return true;
    });

    std::sort(legs.begin(), legs.end(), [](const RawLeg& a, const RawLeg& b) {
        return (a.trip_int != b.trip_int) ? (a.trip_int < b.trip_int) : (a.stop_sequence < b.stop_sequence);
    });

    for (std::size_t i = 0; i + 1 < legs.size(); ++i) {
        const RawLeg& cur = legs[i], &next = legs[i + 1];
        if (cur.trip_int != next.trip_int) continue;

        auto rit = trip_to_route_.find(cur.trip_int);
        adj_[cur.node_index].push_back(Edge{
            next.node_index, cur.trip_int, cur.departure_sec, next.arrival_sec, 
            (rit != trip_to_route_.end()) ? rit->second : 0
        });
    }

    // Sort edges by departure_sec to enable binary search (lower_bound) during routing.
    for (auto& bucket : adj_)
        std::sort(bucket.begin(), bucket.end(), [](const Edge& a, const Edge& b) {
            return a.departure_sec < b.departure_sec;
        });
}

int Graph::node_index_of(std::string_view stop_id) const {
    auto it = stop_id_to_node_.find(std::string(stop_id));
    return (it != stop_id_to_node_.end()) ? it->second : -1;
}

const Stop& Graph::stop_at(int i) const { return stops_.at(i); }
const std::vector<Edge>& Graph::edges_from(int i) const { return adj_.at(i); }
int Graph::node_count() const { return static_cast<int>(stops_.size()); }
const RouteInfo& Graph::route_info(int i) const { return routes_.at(i); }

int Graph::nearest_stop(double lat, double lon) const {
    int best_idx = -1;
    double best_dist = std::numeric_limits<double>::max();
    for (const auto& stop : stops_) {
        const double d = haversine(lat, lon, stop.lat, stop.lon);
        if (d < best_dist) { best_dist = d; best_idx = stop.node_index; }
    }
    return best_idx;
}

void Graph::serialize(const std::string&) const { throw std::runtime_error("Not implemented"); }
void Graph::deserialize(const std::string&) { throw std::runtime_error("Not implemented"); }

} // namespace gtfs
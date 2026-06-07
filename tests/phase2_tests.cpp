// Compile:
//   g++ -std=c++17 -O2 -Iinclude tests/day2_tests.cpp \
//       src/csv_parser.cpp src/graph.cpp src/haversine.cpp src/router.cpp \
//       -o day2_tests
// Run: ./day2_tests

#include "graph.hpp"
#include "router.hpp"
#include "types.hpp"

#include <cassert>
#include <cstring>
#include <iostream>
#include <string>

// Shared graph — built once, reused across all tests.
gtfs::Graph  g_graph;
bool         g_graph_built = false;

void ensure_graph()
{
    if (!g_graph_built) {
        g_graph.build("data");
        g_graph_built = true;
    }
}

// Basic route found
// S1 (Central) -> S7 (Airport) departing at 10:00:00 (36000 sec).
// Only T3 connects them: S1->S4->S6->S7, arriving 11:11 (40260 sec).
void test_basic_route()
{
    ensure_graph();
    gtfs::Router router(g_graph);

    const gtfs::Stop& s1 = g_graph.stop_at(g_graph.node_index_of("S1"));
    const gtfs::Stop& s7 = g_graph.stop_at(g_graph.node_index_of("S7"));

    gtfs::RouterConfig cfg;
    cfg.from_lat         = s1.lat;
    cfg.from_lon         = s1.lon;
    cfg.to_lat           = s7.lat;
    cfg.to_lon           = s7.lon;
    cfg.depart_after_sec = 36000; 

    gtfs::QueryResult r = router.find_route(cfg);

    assert(r.found == true);
    assert(r.path.size() >= 2);
    assert(r.path.front().stop_id == "S1");
    assert(r.path.back().stop_id  == "S7");
    assert(r.total_time_sec > 0);

    std::cout << "  ok: test_basic_route"
              << " (stops=" << r.path.size()
              << " total_sec=" << r.total_time_sec
              << " engine_ms=" << r.engine_ms << ")\n";
}

// No route exists (depart after last trip)
// All trips depart before 20:00:00 (72000 sec). No route should be found.
void test_no_route()
{
    ensure_graph();
    gtfs::Router router(g_graph);

    const gtfs::Stop& s1 = g_graph.stop_at(g_graph.node_index_of("S1"));
    const gtfs::Stop& s7 = g_graph.stop_at(g_graph.node_index_of("S7"));

    gtfs::RouterConfig cfg;
    cfg.from_lat         = s1.lat;
    cfg.from_lon         = s1.lon;
    cfg.to_lat           = s7.lat;
    cfg.to_lon           = s7.lon;
    cfg.depart_after_sec = 72000; 

    gtfs::QueryResult r = router.find_route(cfg);
    assert(r.found == false);

    std::cout << "  ok: test_no_route\n";
}

// Outage: block a node on the only path, expect no route.
// T3: S1->S4->S6->S7. Block S4 -> no path to S7.
void test_outage_blocks_route()
{
    ensure_graph();
    gtfs::Router router(g_graph);

    const int s4_idx = g_graph.node_index_of("S4");
    router.block_stop(s4_idx);

    const gtfs::Stop& s1 = g_graph.stop_at(g_graph.node_index_of("S1"));
    const gtfs::Stop& s7 = g_graph.stop_at(g_graph.node_index_of("S7"));

    gtfs::RouterConfig cfg;
    cfg.from_lat         = s1.lat;
    cfg.from_lon         = s1.lon;
    cfg.to_lat           = s7.lat;
    cfg.to_lon           = s7.lon;
    cfg.depart_after_sec = 36000;

    gtfs::QueryResult r = router.find_route(cfg);
    assert(r.found == false);

    std::cout << "  ok: test_outage_blocks_route\n";
}

// Outage: block then unblock, route restored.
void test_outage_unblock_restores()
{
    ensure_graph();
    gtfs::Router router(g_graph);

    const int s4_idx = g_graph.node_index_of("S4");
    router.block_stop(s4_idx);
    router.unblock_stop(s4_idx);

    const gtfs::Stop& s1 = g_graph.stop_at(g_graph.node_index_of("S1"));
    const gtfs::Stop& s7 = g_graph.stop_at(g_graph.node_index_of("S7"));

    gtfs::RouterConfig cfg;
    cfg.from_lat         = s1.lat;
    cfg.from_lon         = s1.lon;
    cfg.to_lat           = s7.lat;
    cfg.to_lon           = s7.lon;
    cfg.depart_after_sec = 36000;

    gtfs::QueryResult r = router.find_route(cfg);
    assert(r.found == true);

    std::cout << "  ok: test_outage_unblock_restores\n";
}

// set_blocked() replaces entire set.
void test_set_blocked()
{
    ensure_graph();
    gtfs::Router router(g_graph);

    router.block_stop(g_graph.node_index_of("S2"));
    router.set_blocked({g_graph.node_index_of("S3")});

    assert(!router.is_blocked(g_graph.node_index_of("S2")));
    assert( router.is_blocked(g_graph.node_index_of("S3")));

    std::cout << "  ok: test_set_blocked\n";
}

// Path completeness: all intermediate stops included.
// S1->S7 via T3 must include S4 and S6, not just endpoints.
void test_path_completeness()
{
    ensure_graph();
    gtfs::Router router(g_graph);

    const gtfs::Stop& s1 = g_graph.stop_at(g_graph.node_index_of("S1"));
    const gtfs::Stop& s7 = g_graph.stop_at(g_graph.node_index_of("S7"));

    gtfs::RouterConfig cfg;
    cfg.from_lat         = s1.lat;
    cfg.from_lon         = s1.lon;
    cfg.to_lat           = s7.lat;
    cfg.to_lon           = s7.lon;
    cfg.depart_after_sec = 36000;

    gtfs::QueryResult r = router.find_route(cfg);
    assert(r.found);
    
    // T3 visits S1->S4->S6->S7 = 4 stops
    assert(r.path.size() == 4);
    assert(r.path[0].stop_id == "S1");
    assert(r.path[1].stop_id == "S4");
    assert(r.path[2].stop_id == "S6");
    assert(r.path[3].stop_id == "S7");

    std::cout << "  ok: test_path_completeness\n";
}

// JSON round-trip: parse input, serialize output.
void test_json_roundtrip()
{
    ensure_graph();

    const std::string json_in =
        "{\"from_lat\":51.5074,\"from_lon\":-0.1278,"
        "\"to_lat\":51.477,\"to_lon\":-0.0450,"
        "\"depart_sec\":36000,\"blocked\":[1,2,3]}";

    gtfs::QueryInput qi;
    std::string err;
    bool ok = parse_query_json(json_in, qi, err);
    assert(ok);
    assert(std::abs(qi.config.from_lat - 51.5074) < 1e-6);
    assert(std::abs(qi.config.from_lon - (-0.1278)) < 1e-6);
    assert(qi.config.depart_after_sec == 36000);
    assert(qi.blocked_node_indices.size() == 3);
    assert(qi.blocked_node_indices[0] == 1);
    assert(qi.blocked_node_indices[2] == 3);

    gtfs::QueryResult result;
    result.found = true;
    result.total_time_sec = 1234;
    result.engine_ms      = 7;
    result.path.push_back({0, "S1", "Central", 51.5074, -0.1278, 36000});
    result.path.push_back({3, "S7", "Airport",  51.477, -0.045,  40260});

    std::string json_out = serialize_result_json(result);
    assert(json_out.find("\"found\":true")     != std::string::npos);
    assert(json_out.find("\"S1\"")             != std::string::npos);
    assert(json_out.find("\"S7\"")             != std::string::npos);
    assert(json_out.find("\"total_time_sec\"") != std::string::npos);
    assert(json_out.find("\"engine_ms\"")      != std::string::npos);

    gtfs::QueryResult no_result;
    no_result.found = false;
    std::string json_fail = serialize_result_json(no_result);
    assert(json_fail.find("\"found\":false") != std::string::npos);

    std::cout << "  ok: test_json_roundtrip\n";
}

// Bad JSON returns false with error message, no crash.
void test_bad_json()
{
    gtfs::QueryInput qi;
    std::string err;

    assert(!parse_query_json("", qi, err));
    assert(!err.empty());

    assert(!parse_query_json("{}", qi, err));
    assert(!err.empty());

    assert(!parse_query_json("not json at all", qi, err));

    std::cout << "  ok: test_bad_json\n";
}

int main()
{
    std::cout << "Running Day 2 verification tests...\n\n";
    
    test_basic_route();
    test_no_route();
    test_outage_blocks_route();
    test_outage_unblock_restores();
    test_set_blocked();
    test_path_completeness();
    test_json_roundtrip();
    test_bad_json();
    
    std::cout << "\nDone. All Phase 2 tests passed.\n";
    return 0;
}
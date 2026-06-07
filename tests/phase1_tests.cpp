// Compile: g++ -std=c++17 -O2 -Iinclude tests/day1_tests.cpp
//              src/csv_parser.cpp src/graph.cpp src/haversine.cpp
//              src/router.cpp -o day1_tests
// Run:     ./day1_tests

#include "graph.hpp"
#include "csv_parser.hpp"
#include "haversine.hpp"
#include "types.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <fstream>

// Ensure strict layout for memory access patterns
void test_memory_layout()
{
    static_assert(sizeof(gtfs::Edge) == 20, "Edge must be exactly 20 bytes");

    gtfs::Edge e{};
    const char* base = reinterpret_cast<const char*>(&e);
    assert(reinterpret_cast<const char*>(&e.to_node)       - base ==  0);
    assert(reinterpret_cast<const char*>(&e.trip_id)       - base ==  4);
    assert(reinterpret_cast<const char*>(&e.departure_sec) - base ==  8);
    assert(reinterpret_cast<const char*>(&e.arrival_sec)   - base == 12);
    assert(reinterpret_cast<const char*>(&e.route_idx)     - base == 16);

    std::cout << "  ok: test_memory_layout\n";
}

void test_parse_time()
{
    using gtfs::parse_time_to_seconds;

    assert(parse_time_to_seconds("08:00:00") == 28800);
    assert(parse_time_to_seconds("08:10:00") == 29400);
    assert(parse_time_to_seconds("00:00:00") == 0);
    assert(parse_time_to_seconds("23:59:59") == 86399);

    // GTFS allows >24h for trips ending after midnight
    assert(parse_time_to_seconds("25:05:00") == 90300);
    assert(parse_time_to_seconds("25:20:00") == 91200);
    assert(parse_time_to_seconds("25:35:00") == 92100);
    assert(parse_time_to_seconds("30:00:00") == 108000); 

    assert(parse_time_to_seconds("9:00:00")  == 32400);

    // Rejects invalid formats gracefully
    assert(parse_time_to_seconds("")          == -1);
    assert(parse_time_to_seconds("bad")       == -1);
    assert(parse_time_to_seconds("08:60:00")  == -1); 
    assert(parse_time_to_seconds("08:00:60")  == -1); 
    assert(parse_time_to_seconds("08-00-00")  == -1); 

    std::cout << "  ok: test_parse_time\n";
}

void test_haversine()
{
    // London -> Paris: ~340-345 km
    double d1 = gtfs::haversine(51.5074, -0.1278, 48.8566, 2.3522);
    assert(d1 > 330'000.0 && d1 < 360'000.0);

    double d2 = gtfs::haversine(51.5, -0.1, 51.5, -0.1);
    assert(d2 < 1e-6);

    // Antipodal: half Earth circumference (~20,015 km)
    double d3 = gtfs::haversine(0.0, 0.0, 0.0, 180.0);
    assert(std::abs(d3 - 20'015'000.0) < 10'000.0);

    std::cout << "  ok: test_haversine\n";
}

void test_graph_integrity()
{
    gtfs::Graph g;
    auto stats = g.build("data");

    assert(stats.stop_count == 8);
    // T1: 3 edges, T2: 2 edges, T3: 3 edges, T4: 2 edges -> Total: 10
    assert(stats.edge_count == 10);
    assert(stats.route_count == 3);

    int idx = g.node_index_of("S1");
    assert(idx >= 0);
    assert(g.stop_at(idx).stop_id == "S1");
    assert(g.node_index_of("DOES_NOT_EXIST") == -1);

    for (int i = 0; i < g.node_count(); ++i) {
        const auto& edges = g.edges_from(i);
        for (std::size_t j = 1; j < edges.size(); ++j)
            assert(edges[j].departure_sec >= edges[j-1].departure_sec);
    }

    bool found_postmidnight = false;
    for (int i = 0; i < g.node_count(); ++i)
        for (const auto& e : g.edges_from(i))
            if (e.departure_sec > 86400) found_postmidnight = true;
    assert(found_postmidnight);

    const gtfs::Stop& s1 = g.stop_at(g.node_index_of("S1"));
    assert(g.nearest_stop(s1.lat, s1.lon) == s1.node_index);

    std::cout << "  ok: test_graph_integrity\n";
}

void test_csv_edge_cases()
{
    // Write a CSV with BOM + CRLF + quoted fields to a temp file
    const std::string tmp = "/tmp/gtfs_day1_test.csv";
    {
        std::ofstream f(tmp, std::ios::binary);
        // UTF-8 BOM
        f << "\xef\xbb\xbf";
        // Header with CRLF
        f << "stop_id,stop_name,stop_lat,stop_lon\r\n";
        // Field with comma inside quotes
        f << "X1,\"Name, With Comma\",51.50,-0.12\r\n";
        // Field with escaped double-quote
        f << "X2,\"Quote \"\"test\"\"\",51.51,-0.13\r\n";
    }

    int count = 0;
    gtfs::CsvParser p(tmp);
    p.parse([&](const gtfs::CsvParser::Row& row) -> bool {
        if (count == 0) {
            assert(row["stop_id"]   == "X1");
            assert(row["stop_name"] == "Name, With Comma");
        }
        if (count == 1) {
            assert(row["stop_id"]   == "X2");
            assert(row["stop_name"] == "Quote \"test\"");
        }
        ++count;
        return true;
    });
    assert(count == 2);

    std::cout << "  ok: test_csv_edge_cases\n";
}

void test_error_handling()
{
    bool threw = false;
    try {
        gtfs::CsvParser p("/nonexistent/path/to/file.txt");
    } catch (const std::runtime_error&) {
        threw = true;
    }
    assert(threw);

    threw = false;
    try {
        gtfs::Graph g;
        g.build("/nonexistent/dir");
    } catch (const std::runtime_error&) {
        threw = true;
    }
    assert(threw);

    std::cout << "  ok: test_error_handling\n";
}

int main()
{
    std::cout << "Running Day 1 verification tests...\n\n";
    test_memory_layout();
    test_parse_time();
    test_haversine();
    test_graph_integrity();
    test_csv_edge_cases();
    test_error_handling();
    std::cout << "\nDone. All Phase 1 tests passed.\n";
    return 0;
}
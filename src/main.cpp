// Usage: ./router <gtfs_dir>
// Loads GTFS once, then reads JSON queries from stdin in a loop,
// writing one JSON result to stdout per query. Runs until stdin is closed.

#include "graph.hpp"
#include "router.hpp"

#include <iostream>
#include <string>
#include <stdexcept>

int main(int argc, char* argv[])
{
    if (argc < 2) {
        std::cout << "{\"found\":false,\"error\":\"Usage: router <gtfs_dir>\"}\n";
        std::cout.flush();
        return 1;
    }

    // Build graph once. Stats go to stderr to avoid breaking stdout parsing.
    gtfs::Graph graph;
    try {
        const gtfs::BuildStats stats = graph.build(argv[1]);
        std::cerr << "[gtfs] stops=" << stats.stop_count
                  << " edges=" << stats.edge_count
                  << " routes=" << stats.route_count
                  << " parse_ms=" << stats.parse_ms << "\n";
        std::cerr.flush();
    } catch (const std::exception& e) {
        std::cout << "{\"found\":false,\"error\":\"Graph build failed: "
                  << e.what() << "\"}\n";
        std::cout.flush();
        return 1;
    }

    gtfs::Router router(graph);

    // Query loop, one JSON line in, one JSON line out.
    // Runs until Node closes stdin (process.stdin.end() on shutdown).
    std::string json_input;
    while (std::getline(std::cin, json_input)) {
        if (json_input.empty()) continue;

        gtfs::QueryInput query;
        std::string parse_err;

        if (!parse_query_json(json_input, query, parse_err)) {
            std::cout << "{\"found\":false,\"error\":\"Bad query JSON: "
                      << parse_err << "\"}\n";
            std::cout.flush();
            continue;  // do not exit, keep loop alive for next query
        }

        router.set_blocked(query.blocked_node_indices);

        const gtfs::QueryResult result = router.find_route(query.config);
        std::cout << serialize_result_json(result) << "\n";
        std::cout.flush();
    }

    return 0;
}
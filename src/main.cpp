// Usage: echo '<json>' | ./router <gtfs_dir>
// Loads GTFS, reads one JSON query from stdin, writes JSON result to stdout, and exits.

#include "graph.hpp"
#include "router.hpp"

#include <iostream>
#include <string>
#include <stdexcept>

int main(int argc, char* argv[])
{
    if (argc < 2) {
        std::cout << "{\"found\":false,\"error\":\"Usage: router <gtfs_dir>\"}\n";
        return 1;
    }

    // Build graph. Stats go to stderr to avoid breaking Node.js stdout parsing.
    gtfs::Graph graph;
    try {
        const gtfs::BuildStats stats = graph.build(argv[1]);
        std::cerr << "[gtfs] stops=" << stats.stop_count
                  << " edges=" << stats.edge_count
                  << " routes=" << stats.route_count
                  << " parse_ms=" << stats.parse_ms << "\n";
    } catch (const std::exception& e) {
        std::cout << "{\"found\":false,\"error\":\"Graph build failed: "
                  << e.what() << "\"}\n";
        return 1;
    }

    // Read a single JSON query from stdin
    std::string json_input;
    if (!std::getline(std::cin, json_input) || json_input.empty()) {
        std::cout << "{\"found\":false,\"error\":\"No query received on stdin\"}\n";
        return 1;
    }

    // Parse query, run router, and serialize the result
    gtfs::Router router(graph);

    gtfs::QueryInput query;
    std::string parse_err;
    if (!parse_query_json(json_input, query, parse_err)) {
        std::cout << "{\"found\":false,\"error\":\"Bad query JSON: "
                  << parse_err << "\"}\n";
        return 1;
    }

    router.set_blocked(query.blocked_node_indices);

    const gtfs::QueryResult result = router.find_route(query.config);
    std::cout << serialize_result_json(result) << "\n";

    return 0;
}
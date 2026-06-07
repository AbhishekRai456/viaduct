#include "graph.hpp"
#include <iostream>
#include <stdexcept>

int main(int argc, char* argv[])
{
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <gtfs_dir>\n";
        return 1;
    }

    try {
        gtfs::Graph graph;
        const gtfs::BuildStats stats = graph.build(argv[1]);

        std::cerr << "[gtfs] Parse complete\n"
                  << "  stops   : " << stats.stop_count  << "\n"
                  << "  edges   : " << stats.edge_count  << "\n"
                  << "  routes  : " << stats.route_count << "\n"
                  << "  time_ms : " << stats.parse_ms    << "\n";

        // Smoke-test: first 5 stops
        std::cout << "First 5 stops:\n";
        for (int i = 0; i < std::min(5, graph.node_count()); ++i) {
            const gtfs::Stop& s = graph.stop_at(i);
            std::cout << "  [" << i << "] " << s.stop_id
                      << " | " << s.stop_name
                      << " | lat=" << s.lat << " lon=" << s.lon
                      << " | out_edges=" << graph.edges_from(i).size() << "\n";
        }

    } catch (const std::exception& e) {
        std::cerr << "[error] " << e.what() << "\n";
        return 1;
    }
    return 0;
}
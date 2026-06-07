#include "router.hpp"
#include <stdexcept>

namespace gtfs{

    Router::Router(const Graph &graph) : graph_(graph) {}

    void Router::block_stop(int) {}
    void Router::unblock_stop(int) {}
    bool Router::toggle_stop(int) { return false; }
    void Router::set_blocked(const std::vector<int> &) {}
    void Router::clear_blocked() {}
    bool Router::is_blocked(int) const { return false; }

    QueryResult Router::find_route(const RouterConfig &){
        throw std::runtime_error("Router::find_route() not implemented — Day 2");
    }

    QueryResult Router::reconstruct_path(int, int, int32_t) const{
        return QueryResult{false, {}, 0, 0};
    }

    bool parse_query_json(const std::string &, QueryInput &, std::string &err){
        err = "parse_query_json() not implemented — Day 2";
        return false;
    }

    std::string serialize_result_json(const QueryResult &){
        return R"({"found":false,"error":"not implemented"})";
    }

} // namespace gtfs
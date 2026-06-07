cmake_minimum_required(VERSION 3.16)
project(gtfs_router CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_options(
    -O2
    -Wall
    -Wextra
    -Wpedantic
    -Wno-unused-parameter
)

include_directories(include)

add_executable(router
    src/main.cpp
    src/csv_parser.cpp
    src/graph.cpp
    src/haversine.cpp
    src/router.cpp
)
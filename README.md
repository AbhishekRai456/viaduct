# GTFS Transit Routing Engine

A high-performance transit router built in C++17, exposed over a Node.js REST API, with a React/Leaflet frontend. Routes across the UK national bus and coach network in milliseconds, on a graph of 54 million edges.

![Demo: Local routing inside London [33ms]](docs/route-london-to-birmingham.png)

![Demo: Cross-country routing [122ms]](docs/route-westminster-to-wood-green.png)

## What it does

You click an origin and a destination on a map. The engine finds the fastest transit route between the two nearest stops, draws it as a polyline, and tells you the total journey time. You can then click any intermediate stop to simulate a station closure and instantly see if a fallback route exists.

## Why I built it this way

Most routing demos use a database. My project loads the entire GTFS dataset directly into RAM on startup and keeps it there. The routing query never touches disk. This is why it is fast.

The architecture is layered as:

- **C++ core**: owns all data. Parses CSV, builds the graph, runs Dijkstra. No external libraries.
- **Node.js shell**: owns the network. Spawns the C++ binary once, proxies HTTP requests to it over stdin/stdout.
- **React frontend**: owns the display. Renders whatever the API returns.

Each layer has exactly one job. The C++ binary does not know HTTP exists. The Node server does not know what Dijkstra is.

## Performance

Tested on the UK national bus GTFS feed (311,186 stops, 54,515,843 edges, 13,817 routes):

|             Metric             |      Value      |
|--------------------------------|-----------------|
| Graph load (54.5M edges)       | 50,501ms (~50s) |
| Local London route (UI)        | ~35ms           | 
| London–Birmingham route (cURL) | 108ms           |
| London-Birmingham route (UI)   | 122ms           |

The graph loads once at server startup. All subsequent queries hit warm RAM.

## Architecture

```mermaid
graph TD
    Client([HTTP POST /route]) --> Node[Node.js Express API]
    Node -->|stdin / stdout JSON| CPP[C++ Engine Binary]
    
    subgraph C++ Internal Architecture
        CPP --- Parser[CsvParser: Zero-copy tokenizer]
        CPP --- Graph[Graph: Adjacency list, time-sorted edges]
        CPP --- Router[Router: Time-dependent Dijkstra]
    end
```

## Why these specific decisions

**20-byte Edge struct.** Five int32_t fields, nothing else. A static_assert enforces this at compile time so nobody accidentally bloats it later.On 54M edges, keeping each edge small enough to fit three per CPU cache line is what keeps the Dijkstra hot loop fast.

**Zero-copy CSV parsing.** The whole file goes into one std::string. The tokenizer hands back std::string_view slices into that buffer, no copying, no per-field allocation. The UK stop_times.txt alone has tens of millions of rows.

**Persistent child process.** The UK graph takes ~50 seconds to load. Spawning the binary per HTTP request would be unusable. It spawns once, graph stays in RAM, every query after that is just Dijkstra time.

**Adjacency sorted by departure_sec.** Sorting each stop's edge list at build time means the Dijkstra inner loop can binary search for the earliest valid departure instead of scanning every edge. Matters a lot on stops served by dozens of routes.

**Hand-rolled JSON.** sscanf to parse, snprintf to serialize. The schema never changes so a general-purpose library would just be dead weight.

## Dataset

Uses the UK Bus Open Data Service (BODS) national GTFS feed from the Department for Transport. This covers national coaches (National Express, Megabus), regional buses, and regional light rail/trams across England. It does not include heavy National Rail trains or London Underground/TfL services (which are published in separate feeds).

The engine accepts any standard static GTFS feed, swapping to a different country or adding the London TfL feed is as simple as changing one environment variable.

```bash
GTFS_DIR=/path/to/your/gtfs node api/server.js
```

## Building

Requires GCC with C++17 support and Node.js 20+. Tested on Ubuntu 24 (WSL2).

```bash
# Build the C++ engine
g++ -std=c++17 -O2 -Wall -Iinclude \
    src/main.cpp src/csv_parser.cpp src/graph.cpp \
    src/haversine.cpp src/router.cpp -o router

# Start the API (loads GTFS on startup, ~50s for full UK dataset)
cd api && npm install && node server.js

# Start the frontend dev server
cd frontend && npm install && npm run dev
# Open http://localhost:5173
```

## Project layout

```
gtfs-engine/
├── include/        C++ headers
├── src/            C++ source
├── tests/          Phase test files (phase1, phase2)
├── api/            Node.js API server
├── frontend/       React + Leaflet UI
└── data/           GTFS feed directory
```
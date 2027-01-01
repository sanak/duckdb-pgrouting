// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Which pgRouting driver an overload runs, and what that driver returns. Includes neither DuckDB
// nor the compat postgres.h: the spec tables, the exec function and the pg_compat-side adapter all
// use it.

#include <cstddef>
#include <cstdint>
#include <string>

namespace duckdb_pgrouting {

// One per algorithm a public function family runs, whichever upstream driver serves it: pgRouting's
// unified drivers (do_shortestPath, do_shortestPathWithPoints, do_astar, do_spanningTree,
// do_maxFlow, do_coloring, do_ordering, do_allpairs, do_metrics) serve several each, selected by
// upstream's `enum Which`; the rest have a driver of their own. The pg_compat adapter
// (src/pg_compat/src/family_drivers.cpp) calls them. SHORTEST_PATH is Dijkstra.
enum class DriverKind : uint8_t {
	SHORTEST_PATH,
	WITH_POINTS,
	BD_DIJKSTRA,
	BELLMAN_FORD,
	EDWARD_MOORE,
	DAG_SHORTEST_PATH,
	BINARY_BFS,
	CONNECTED_COMPONENTS,
	ASTAR,
	BD_ASTAR,
	DRIVING_DISTANCE,
	WITH_POINTS_DD,
	KRUSKAL,
	PRIM,
	BREADTH_FIRST_SEARCH,
	DEPTH_FIRST_SEARCH,
	KSP,
	WITH_POINTS_KSP,
	DIJKSTRA_VIA,
	WITH_POINTS_VIA,
	TRSP,
	TRSP_WITH_POINTS,
	TRSP_VIA,
	TRSP_VIA_WITH_POINTS,
	TURN_RESTRICTED_PATH,
	TSP,
	EUCLIDEAN_TSP,
	ARTICULATION_POINTS,
	BICONNECTED_COMPONENTS,
	BRIDGES,
	STRONG_COMPONENTS,
	MAKE_CONNECTED,
	SEQUENTIAL_VERTEX_COLORING,
	BIPARTITE,
	EDGE_COLORING,
	CUTHILL_MCKEE_ORDERING,
	KING_ORDERING,
	SLOAN_ORDERING,
	TOPOLOGICAL_SORT,
	JOHNSON,
	FLOYD_WARSHALL,
	BETWEENNESS_CENTRALITY,
	BANDWIDTH,
	IS_PLANAR,
	LINE_GRAPH,
	LINE_GRAPH_FULL,
	TRANSITIVE_CLOSURE,
	DOMINATOR_TREE,
	STOER_WAGNER,
	HAWICK_CIRCUITS,
	HAWICK_UNIQUE_CIRCUITS,
	MAX_FLOW,
	MIN_COST_MAX_FLOW,
	EDGE_DISJOINT_PATHS,
	MAX_CARDINALITY_MATCH,
	CHINESE_POSTMAN,
	CONTRACTION,
	CONTRACTION_HIERARCHIES,
	CORE_NUMBERS,
	MAKE_BICONNECTED_PLANAR,
	MAX_WEIGHTED_MATCH,
	PLANAR_FACES
};

// The upstream result struct a driver fills, and how its C entry numbers the rows. It decides
// _pgr_exec's output columns (src/exec/result_emitters.cpp) and how DriverResult frees the rows.
// The generic shapes (IDS, ID_VALUE) name their columns after the struct's fields rather than
// after one public function; each public overload over them renames the columns the way
// upstream's SQL wrapper selects them (Projection::COLUMNS, src/functions/function_spec.hpp).
// A driver that returns one value rather than rows (pgr_bandwidth, pgr_isPlanar) fills a single IDS
// row.
enum class ResultShape : uint8_t {
	PATH,     // Path_rt
	PAIRS,    // II_t_rt, as seq, d2 (component), d1 (node)
	MST,      // MST_rt
	KSP,      // Path_rt, numbered as upstream's K-shortest-path and edge-disjoint-paths C entries number it (path_id)
	ROUTES,   // Routes_t
	TSP_TOUR, // TSP_tour_rt
	IDS,      // int64_t, as seq, id
	ID_VALUE, // II_t_rt, as seq, d1, d2
	TRIPLES,  // IID_t_rt, as from_vid, to_vid, cost
	EDGE,            // Edge_rt, as its C entry (src/lineGraph/lineGraph.c) emits it: seq, then all but id
	LINE_GRAPH_FULL, // Line_graph_full_rt, as src/lineGraph/lineGraphFull.c emits it: seq, then all but id
	TRANSITIVE_CLOSURE, // TransitiveClosure_rt: seq, vid and the vid's targets as a list; every row owns its array
	STOER_WAGNER, // StoerWagner_t, as src/mincut/stoerWagner.c emits it: its own seq replaced by the row number
	CIRCUITS, // Path_rt, numbered as src/circuits/hawickCircuits.c numbers it (path_id, depth, pred)
	FLOW, // Flow_t, as src/max_flow/minCostMaxFlow.c emits it: seq, then every field
	// contracted_rt, as src/contraction/contractGraph.c emits it: type, id, contracted_vertices as a
	// list, source, target, cost; every row owns its array
	CONTRACTED,
	// contractionHierarchies_rt, as src/contraction/contractionHierarchies.c emits it: CONTRACTED's
	// columns, then metric and vertex_order; every row owns its array
	CONTRACTION_HIERARCHIES,
};

// A check upstream's C entry or process file runs on the parameters before it calls the driver, even
// when the edge query returns nothing. Checks the drivers make themselves are not listed. _pgr_exec runs it at bind time, unless an argument is NULL: a
// STRICT function is never entered then. Some checks make the C entry return no rows instead of
// raising; CheckRequest then reports that the driver is not called.
enum class RequestCheck : uint8_t {
	NONE,
	// distance >= 0: src/spanningTree/spanningTree_process.cpp.
	DRIVING_DISTANCE,
	// estimate_drivingSide (r, l or b in either case), then distance >= 0:
	// src/driving_distance/driving_distance_withPoints.c.
	WITH_POINTS_DD,
	// src/spanningTree/spanningTree_process.cpp: distance >= 0 with the DD suffix, max_depth >= 0
	// with BFS or DFS, nothing without a suffix (pgr_kruskal passes -1 for both).
	SPANNING_TREE,
	// max_depth >= 0: src/spanningTree/spanningTree_process.cpp.
	TRAVERSAL,
	// estimate_drivingSide (r, l or b in either case): src/withPoints/withPointsVia.c,
	// src/trsp/trsp_withPoints.c and src/trsp/trspVia_withPoints.c.
	DRIVING_SIDE,
	// K >= 0: src/ksp/turnRestrictedPath.c.
	TURN_RESTRICTED_PATH,
	// algorithm 1, 2 or 3 (push-relabel, Boykov-Kolmogorov, Edmonds-Karp): src/max_flow/max_flow.c
	// raises "Unknown algorithm" before anything else. The public wrappers pass a constant, so only
	// a direct _pgr_exec call can reach it.
	MAX_FLOW_ALGORITHM,
	// cycles < 1 returns no rows, silently, before the driver is called:
	// src/contraction/contractGraph.c.
	CONTRACTION_CYCLES
};

struct DriverInfo {
	DriverKind kind;
	const char *name; // the spelling _pgr_exec's `driver` argument takes
	ResultShape shape;
	RequestCheck check;
	// Whether the driver reads points_sql and the two edge queries derived from it.
	bool takes_points = false;
};

// One row per DriverKind, in enumerator order: the only list of drivers.
inline constexpr DriverInfo DRIVERS[] = {
    {DriverKind::SHORTEST_PATH, "shortest_path", ResultShape::PATH, RequestCheck::NONE},
    {DriverKind::WITH_POINTS, "with_points", ResultShape::PATH, RequestCheck::NONE, true},
    {DriverKind::BD_DIJKSTRA, "bd_dijkstra", ResultShape::PATH, RequestCheck::NONE},
    {DriverKind::BELLMAN_FORD, "bellman_ford", ResultShape::PATH, RequestCheck::NONE},
    {DriverKind::EDWARD_MOORE, "edward_moore", ResultShape::PATH, RequestCheck::NONE},
    {DriverKind::DAG_SHORTEST_PATH, "dag_shortest_path", ResultShape::PATH, RequestCheck::NONE},
    {DriverKind::BINARY_BFS, "binary_bfs", ResultShape::PATH, RequestCheck::NONE},
    {DriverKind::CONNECTED_COMPONENTS, "connected_components", ResultShape::PAIRS, RequestCheck::NONE},
    {DriverKind::ASTAR, "astar", ResultShape::PATH, RequestCheck::NONE},
    {DriverKind::BD_ASTAR, "bd_astar", ResultShape::PATH, RequestCheck::NONE},
    {DriverKind::DRIVING_DISTANCE, "driving_distance", ResultShape::MST, RequestCheck::DRIVING_DISTANCE},
    {DriverKind::WITH_POINTS_DD, "with_points_dd", ResultShape::MST, RequestCheck::WITH_POINTS_DD, true},
    {DriverKind::KRUSKAL, "kruskal", ResultShape::MST, RequestCheck::SPANNING_TREE},
    {DriverKind::PRIM, "prim", ResultShape::MST, RequestCheck::SPANNING_TREE},
    {DriverKind::BREADTH_FIRST_SEARCH, "breadth_first_search", ResultShape::MST, RequestCheck::TRAVERSAL},
    {DriverKind::DEPTH_FIRST_SEARCH, "depth_first_search", ResultShape::MST, RequestCheck::TRAVERSAL},
    {DriverKind::KSP, "ksp", ResultShape::KSP, RequestCheck::NONE},
    {DriverKind::WITH_POINTS_KSP, "with_points_ksp", ResultShape::KSP, RequestCheck::NONE, true},
    {DriverKind::DIJKSTRA_VIA, "dijkstra_via", ResultShape::ROUTES, RequestCheck::NONE},
    {DriverKind::WITH_POINTS_VIA, "with_points_via", ResultShape::ROUTES, RequestCheck::DRIVING_SIDE, true},
    {DriverKind::TRSP, "trsp", ResultShape::PATH, RequestCheck::NONE},
    {DriverKind::TRSP_WITH_POINTS, "trsp_with_points", ResultShape::PATH, RequestCheck::DRIVING_SIDE, true},
    {DriverKind::TRSP_VIA, "trsp_via", ResultShape::ROUTES, RequestCheck::NONE},
    {DriverKind::TRSP_VIA_WITH_POINTS, "trsp_via_with_points", ResultShape::ROUTES, RequestCheck::DRIVING_SIDE, true},
    {DriverKind::TURN_RESTRICTED_PATH, "turn_restricted_path", ResultShape::KSP, RequestCheck::TURN_RESTRICTED_PATH},
    {DriverKind::TSP, "tsp", ResultShape::TSP_TOUR, RequestCheck::NONE},
    {DriverKind::EUCLIDEAN_TSP, "euclidean_tsp", ResultShape::TSP_TOUR, RequestCheck::NONE},
    {DriverKind::ARTICULATION_POINTS, "articulation_points", ResultShape::IDS, RequestCheck::NONE},
    {DriverKind::BICONNECTED_COMPONENTS, "biconnected_components", ResultShape::PAIRS, RequestCheck::NONE},
    {DriverKind::BRIDGES, "bridges", ResultShape::IDS, RequestCheck::NONE},
    {DriverKind::STRONG_COMPONENTS, "strong_components", ResultShape::PAIRS, RequestCheck::NONE},
    {DriverKind::MAKE_CONNECTED, "make_connected", ResultShape::ID_VALUE, RequestCheck::NONE},
    {DriverKind::SEQUENTIAL_VERTEX_COLORING, "sequential_vertex_coloring", ResultShape::ID_VALUE, RequestCheck::NONE},
    {DriverKind::BIPARTITE, "bipartite", ResultShape::ID_VALUE, RequestCheck::NONE},
    {DriverKind::EDGE_COLORING, "edge_coloring", ResultShape::ID_VALUE, RequestCheck::NONE},
    {DriverKind::CUTHILL_MCKEE_ORDERING, "cuthill_mckee_ordering", ResultShape::IDS, RequestCheck::NONE},
    {DriverKind::KING_ORDERING, "king_ordering", ResultShape::IDS, RequestCheck::NONE},
    {DriverKind::SLOAN_ORDERING, "sloan_ordering", ResultShape::IDS, RequestCheck::NONE},
    {DriverKind::TOPOLOGICAL_SORT, "topological_sort", ResultShape::IDS, RequestCheck::NONE},
    {DriverKind::JOHNSON, "johnson", ResultShape::TRIPLES, RequestCheck::NONE},
    {DriverKind::FLOYD_WARSHALL, "floyd_warshall", ResultShape::TRIPLES, RequestCheck::NONE},
    {DriverKind::BETWEENNESS_CENTRALITY, "betweenness_centrality", ResultShape::TRIPLES, RequestCheck::NONE},
    {DriverKind::BANDWIDTH, "bandwidth", ResultShape::IDS, RequestCheck::NONE},
    {DriverKind::IS_PLANAR, "is_planar", ResultShape::IDS, RequestCheck::NONE},
    {DriverKind::LINE_GRAPH, "line_graph", ResultShape::EDGE, RequestCheck::NONE},
    {DriverKind::LINE_GRAPH_FULL, "line_graph_full", ResultShape::LINE_GRAPH_FULL, RequestCheck::NONE},
    {DriverKind::TRANSITIVE_CLOSURE, "transitive_closure", ResultShape::TRANSITIVE_CLOSURE, RequestCheck::NONE},
    {DriverKind::DOMINATOR_TREE, "lengauer_tarjan_dominator_tree", ResultShape::ID_VALUE, RequestCheck::NONE},
    {DriverKind::STOER_WAGNER, "stoer_wagner", ResultShape::STOER_WAGNER, RequestCheck::NONE},
    {DriverKind::HAWICK_CIRCUITS, "hawick_circuits", ResultShape::CIRCUITS, RequestCheck::NONE},
    {DriverKind::HAWICK_UNIQUE_CIRCUITS, "hawick_unique_circuits", ResultShape::CIRCUITS, RequestCheck::NONE},
    {DriverKind::MAX_FLOW, "max_flow", ResultShape::FLOW, RequestCheck::MAX_FLOW_ALGORITHM},
    {DriverKind::MIN_COST_MAX_FLOW, "min_cost_max_flow", ResultShape::FLOW, RequestCheck::NONE},
    {DriverKind::EDGE_DISJOINT_PATHS, "edge_disjoint_paths", ResultShape::KSP, RequestCheck::NONE},
    {DriverKind::MAX_CARDINALITY_MATCH, "max_cardinality_match", ResultShape::IDS, RequestCheck::NONE},
    {DriverKind::CHINESE_POSTMAN, "chinese_postman", ResultShape::PATH, RequestCheck::NONE},
    {DriverKind::CONTRACTION, "contraction", ResultShape::CONTRACTED, RequestCheck::CONTRACTION_CYCLES},
    {DriverKind::CONTRACTION_HIERARCHIES, "contraction_hierarchies", ResultShape::CONTRACTION_HIERARCHIES,
     RequestCheck::NONE},
    {DriverKind::CORE_NUMBERS, "core_numbers", ResultShape::ID_VALUE, RequestCheck::NONE},
    {DriverKind::MAKE_BICONNECTED_PLANAR, "make_biconnected_planar", ResultShape::ID_VALUE, RequestCheck::NONE},
    {DriverKind::MAX_WEIGHTED_MATCH, "max_weighted_match", ResultShape::IDS, RequestCheck::NONE},
    {DriverKind::PLANAR_FACES, "planar_faces", ResultShape::TRIPLES, RequestCheck::NONE},
};

inline constexpr std::size_t DRIVER_COUNT = sizeof(DRIVERS) / sizeof(DRIVERS[0]);

constexpr bool DriversInEnumeratorOrder() {
	for (std::size_t i = 0; i < DRIVER_COUNT; i++) {
		if (static_cast<std::size_t>(DRIVERS[i].kind) != i) {
			return false;
		}
	}
	return true;
}
static_assert(DriversInEnumeratorOrder(), "DRIVERS must list every DriverKind once, in enumerator order");
// Update to the last enumerator whenever one is added.
static_assert(DRIVER_COUNT == static_cast<std::size_t>(DriverKind::PLANAR_FACES) + 1,
              "DRIVERS must have a row for every DriverKind");

inline const DriverInfo &InfoOf(DriverKind kind) {
	return DRIVERS[static_cast<std::size_t>(kind)];
}

// nullptr when no driver has that name.
inline const DriverInfo *FindDriver(const std::string &name) {
	for (const auto &info : DRIVERS) {
		if (name == info.name) {
			return &info;
		}
	}
	return nullptr;
}

} // namespace duckdb_pgrouting

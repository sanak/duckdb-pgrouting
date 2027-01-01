// SPDX-License-Identifier: GPL-2.0-or-later

// The drivers whose rows are paths (ResultShape::PATH): upstream's unified do_shortestPath
// (src/dijkstra/shortestPath_driver.cpp), do_shortestPathWithPoints
// (src/dijkstra/shortestPathWithPoints_driver.cpp) and do_astar (src/astar/astar_driver.cpp).
// drivers_routes.cpp, drivers_flow.cpp and drivers_analysis.cpp run do_shortestPath too, through
// RunShortestPath. Each call passes what its upstream C entry and process file pass.

#include "driver_groups.hpp"

#include "drivers/astar_driver.hpp"
#include "drivers/shortestPathWithPoints_driver.hpp"
#include "drivers/shortestPath_driver.hpp"

namespace duckdb_pgrouting {

// src/dijkstra/shortestPath_process.cpp, src/ksp/kPaths_process.cpp and
// src/circuits/circuits_process.cpp each fix the arguments their functions do not take.
void RunShortestPath(const DriverRequest &request, const DriverArrays &arrays, Which which, DriverCall &call) {
	bool directed = request.directed;
	bool only_cost = request.only_cost;
	bool normal = true;
	int64_t n_goals = 0;
	bool global = true;
	int k = 0;
	bool heap_paths = false;
	int64_t min_depth = 0;
	int64_t max_depth = 0;
	bool self_loops = true;
	bool u_turn_on_edge = true;
	switch (which) {
	case DIJKSTRA:
		normal = request.normal;
		n_goals = request.n_goals;
		global = request.global;
		break;
	case DAGSP:
		// The C entry always asks for a directed graph.
		directed = true;
		normal = request.normal;
		break;
	case EDWARDMOORE:
	case EDGEDISJOINT:
		// These have no Cost variant.
		only_cost = false;
		break;
	case BINARYBFS:
		only_cost = false;
		global = false;
		break;
	case KSP:
		only_cost = false;
		n_goals = -1;
		global = false;
		k = request.k;
		heap_paths = request.heap_paths;
		break;
	case HAWICKCIRCUITS:
	case HAWICKUNIQUECIRCUITS:
		directed = true;
		only_cost = false;
		n_goals = -1;
		min_depth = request.min_depth;
		max_depth = request.max_depth;
		self_loops = request.self_loops;
		u_turn_on_edge = request.u_turn_on_edge;
		break;
	default:
		break; // BDDIJKSTRA and BELLMANFORD
	}
	DriverStreams streams;
	bool is_matrix = false; // upstream reads it only to name the function in a timing message
	pgrouting::drivers::do_shortestPath(request.edges_sql, request.combinations_sql, arrays.starts, arrays.ends, directed,
	                                    only_cost, normal, n_goals, global, k, heap_paths, nullptr, nullptr,
	                                    min_depth, max_depth, self_loops, u_turn_on_edge, which, is_matrix,
	                                    call.path_rows, call.count, streams.log, streams.notice, streams.err);
	streams.Store(call);
}

bool CallPathDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call) {
	switch (request.driver) {
	case DriverKind::SHORTEST_PATH:
		RunShortestPath(request, arrays, DIJKSTRA, call);
		return true;
	case DriverKind::WITH_POINTS: {
		// src/dijkstra/shortestPathWithPoints_process.cpp: no n_goals, global, no K. The driver derives
		// the two edge queries itself (withpoints_keys.hpp) and checks the driving side.
		DriverStreams streams;
		bool is_matrix = false;
		pgrouting::drivers::do_shortestPathWithPoints(
		    request.edges_sql, request.points_sql, request.combinations_sql, arrays.starts, arrays.ends,
		    request.directed, request.only_cost, request.normal, 0, true, request.driving_side, request.details, -1,
		    false, nullptr, nullptr, WITHPOINTS, is_matrix, call.path_rows, call.count, streams.log, streams.notice,
		    streams.err);
		streams.Store(call);
		return true;
	}
	case DriverKind::BD_DIJKSTRA:
		RunShortestPath(request, arrays, BDDIJKSTRA, call);
		return true;
	case DriverKind::BELLMAN_FORD:
		RunShortestPath(request, arrays, BELLMANFORD, call);
		return true;
	case DriverKind::EDWARD_MOORE:
		RunShortestPath(request, arrays, EDWARDMOORE, call);
		return true;
	case DriverKind::DAG_SHORTEST_PATH:
		RunShortestPath(request, arrays, DAGSP, call);
		return true;
	case DriverKind::BINARY_BFS:
		RunShortestPath(request, arrays, BINARYBFS, call);
		return true;
	case DriverKind::ASTAR:
	case DriverKind::BD_ASTAR: {
		// pgr_bdAstar's C entry passes a constant normal = true.
		const bool bidirectional = request.driver == DriverKind::BD_ASTAR;
		DriverStreams streams;
		bool is_matrix = false;
		pgrouting::drivers::do_astar(request.edges_sql, request.combinations_sql, arrays.starts, arrays.ends,
		                             request.directed, request.only_cost, bidirectional || request.normal,
		                             request.heuristic, request.factor, request.epsilon,
		                             bidirectional ? BDASTAR : ASTAR, is_matrix, call.path_rows, call.count,
		                             streams.log, streams.notice, streams.err);
		streams.Store(call);
		return true;
	}
	default:
		return false;
	}
}

} // namespace duckdb_pgrouting

// SPDX-License-Identifier: GPL-2.0-or-later

// The drivers whose rows are trees (ResultShape::MST): every vertex reached from one or more roots,
// with its predecessor, depth and cost. All but pgr_withPointsDD's are upstream's unified
// do_spanningTree (src/spanningTree/spanningTree_driver.cpp). Each call passes what its upstream C
// entry (src/<family>/*.c) passes; the parameter checks of spanningTree_process.cpp are
// _pgr_exec's (RequestCheck).

#include "driver_groups.hpp"

#include "drivers/driving_distance/driving_distance_withPoints_driver.h"
#include "drivers/spanningTree_driver.hpp"
#include "pgrouting/withpoints_keys.hpp"

namespace duckdb_pgrouting {

namespace {

void RunSpanningTree(const DriverRequest &request, const DriverArrays &arrays, bool directed, int64_t max_depth,
                     double distance, bool equicost, Which which, DriverCall &call) {
	DriverStreams streams;
	pgrouting::drivers::do_spanningTree(request.edges_sql, arrays.roots, directed, max_depth, distance, equicost,
	                                    which, call.mst_rows, call.count, streams.log, streams.notice, streams.err);
	streams.Store(call);
}

// spanningTree_process.cpp turns the kruskal and prim families' suffix into an offset from the
// family's first Which value; any other suffix is the whole forest.
Which ForestKind(Which family, const std::string &suffix) {
	const int offset = suffix == "DD" ? 1 : suffix == "DFS" ? 2 : suffix == "BFS" ? 3 : 0;
	return static_cast<Which>(static_cast<int>(family) + offset);
}

} // namespace

bool CallTreeDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call) {
	switch (request.driver) {
	case DriverKind::DRIVING_DISTANCE:
		RunSpanningTree(request, arrays, request.directed, 0, request.distance, request.equicost, DIJKSTRADD, call);
		return true;
	case DriverKind::WITH_POINTS_DD: {
		// The C entry lowercases the side (LowerDrivingSide) and derives the two edge queries with
		// get_new_queries (src/withPoints/get_new_queries.cpp), whose template WithPointsDerivedKeys
		// reproduces: those strings are the keys the derived inputs are registered under.
		const auto keys = WithPointsDerivedKeys(request.edges_sql, request.points_sql);
		pgr_do_withPointsDD(keys.no_points.c_str(), request.points_sql.c_str(), keys.of_points.c_str(),
		                    arrays.roots, request.distance, LowerDrivingSide(request), request.directed,
		                    request.details, request.equicost, &call.mst_rows, &call.count, &call.log,
		                    &call.notice, &call.err);
		return true;
	}
	case DriverKind::KRUSKAL:
		RunSpanningTree(request, arrays, false, request.max_depth, request.distance, false,
		                ForestKind(KRUSKAL, request.mst_suffix), call);
		return true;
	case DriverKind::PRIM:
		RunSpanningTree(request, arrays, false, request.max_depth, request.distance, false,
		                ForestKind(PRIM, request.mst_suffix), call);
		return true;
	case DriverKind::BREADTH_FIRST_SEARCH:
		RunSpanningTree(request, arrays, request.directed, request.max_depth, 0, false, BFS, call);
		return true;
	case DriverKind::DEPTH_FIRST_SEARCH:
		RunSpanningTree(request, arrays, request.directed, request.max_depth, 0, false, DFS, call);
		return true;
	default:
		return false;
	}
}

} // namespace duckdb_pgrouting

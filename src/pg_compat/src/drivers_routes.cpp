// SPDX-License-Identifier: GPL-2.0-or-later

// The drivers that return several paths per request: the K shortest paths between each start and end
// (Path_rt, ResultShape::KSP), which upstream's unified shortest-path drivers find, and routes
// through a list of vertices (Routes_t, ResultShape::ROUTES), which still have per-family drivers.
// Each case passes exactly the arguments its upstream C entry (src/<family>/*.c) passes.

#include "driver_groups.hpp"

#include "drivers/dijkstra/dijkstraVia_driver.h"
#include "drivers/shortestPathWithPoints_driver.hpp"
#include "drivers/withPoints/withPointsVia_driver.h"
#include "pgrouting/withpoints_keys.hpp"

namespace duckdb_pgrouting {

bool CallRoutesDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call) {
	const char *edges = request.edges_sql.c_str();
	switch (request.driver) {
	case DriverKind::KSP:
		RunShortestPath(request, arrays, KSP, call);
		return true;
	case DriverKind::WITH_POINTS_KSP: {
		// src/ksp/kPathsWithPoints_process.cpp. The driver derives the two edge queries itself
		// (withpoints_keys.hpp), and checks K and the driving side.
		DriverStreams streams;
		bool is_matrix = false;
		pgrouting::drivers::do_shortestPathWithPoints(
		    request.edges_sql, request.points_sql, request.combinations_sql, arrays.starts, arrays.ends,
		    request.directed, false, true, -1, false, request.driving_side, request.details, request.k,
		    request.heap_paths, nullptr, nullptr, KSPWITHPOINTS, is_matrix, call.path_rows, call.count, streams.log,
		    streams.notice, streams.err);
		streams.Store(call);
		return true;
	}
	case DriverKind::DIJKSTRA_VIA:
		pgr_do_dijkstraVia(edges, arrays.via, request.directed, request.strict, request.u_turn_on_edge,
		                   &call.route_rows, &call.count, &call.log, &call.notice, &call.err);
		return true;
	case DriverKind::WITH_POINTS_VIA: {
		// get_new_queries (src/withPoints/get_new_queries.cpp) derives the two edge queries the
		// driver fetches; WithPointsDerivedKeys reproduces its template, so these are the keys the
		// derived inputs are registered under. The side comes before details, strict and
		// U_turn_on_edge in this driver's argument list.
		const auto keys = WithPointsDerivedKeys(request.edges_sql, request.points_sql);
		pgr_do_withPointsVia(keys.no_points.c_str(), request.points_sql.c_str(), keys.of_points.c_str(),
		                     arrays.via, request.directed, LowerDrivingSide(request), request.details,
		                     request.strict, request.u_turn_on_edge, &call.route_rows, &call.count,
		                     &call.log, &call.notice, &call.err);
		return true;
	}
	default:
		return false;
	}
}

} // namespace duckdb_pgrouting

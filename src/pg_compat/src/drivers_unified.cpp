// SPDX-License-Identifier: GPL-2.0-or-later

// Three of upstream's unified drivers: do_ordering (src/ordering/ordering_driver.cpp), whose rows are
// ids, do_allpairs (src/allpairs/allpairs_driver.cpp) and do_metrics
// (src/metrics/metrics_driver.cpp). Each case passes the Which value its C entry
// (src/ordering/*.c, src/components/*.c, src/max_flow/*.c, src/allpairs/*.c, src/metrics/*.c,
// src/planar/planarFaces.c) passes.

#include "driver_groups.hpp"

#include "drivers/allpairs_driver.hpp"
#include "drivers/metrics_driver.hpp"
#include "drivers/ordering_driver.hpp"

namespace duckdb_pgrouting {

namespace {

void RunOrdering(const DriverRequest &request, bool directed, Which which, DriverCall &call) {
	DriverStreams streams;
	pgrouting::drivers::do_ordering(request.edges_sql, directed, which, call.id_rows, call.count, streams.log,
	                                streams.notice, streams.err);
	streams.Store(call);
}

void RunAllPairs(const DriverRequest &request, bool directed, Which which, DriverCall &call) {
	DriverStreams streams;
	pgrouting::drivers::do_allpairs(request.edges_sql, directed, which, call.triple_rows, call.count, streams.log,
	                                streams.notice, streams.err);
	streams.Store(call);
}

} // namespace

bool CallUnifiedDriver(const DriverRequest &request, const DriverArrays &, DriverCall &call) {
	switch (request.driver) {
	case DriverKind::CUTHILL_MCKEE_ORDERING:
		RunOrdering(request, false, CUTCHILL, call);
		return true;
	case DriverKind::KING_ORDERING:
		RunOrdering(request, false, KING, call);
		return true;
	case DriverKind::SLOAN_ORDERING: {
		// Boost's sloan_ordering (src/ordering/sloanOrdering.cpp) crashes the process on a graph
		// whose vertices have no edge between them -- an edge query whose every row has both costs
		// negative, since do_ordering still extracts those rows' vertices. Nothing is ordered; the
		// driver is not called. Boost sizes a vector by the graph's maximum degree and indexes it by
		// degree; with no inserted edge that vector is empty. Upstream answers one or two vertices
		// itself, without calling Boost, so those graphs reach the driver.
		const auto census = CountEdges(request);
		if (census.readable && census.vertices > 2 && census.inserted == 0) {
			return true;
		}
		RunOrdering(request, false, SLOAN, call);
		return true;
	}
	case DriverKind::TOPOLOGICAL_SORT:
		RunOrdering(request, true, TOPOSORT, call);
		return true;
	case DriverKind::ARTICULATION_POINTS:
		RunOrdering(request, false, ARTICULATIONPOINTS, call);
		return true;
	case DriverKind::BRIDGES:
		RunOrdering(request, false, BRIDGES, call);
		return true;
	case DriverKind::MAX_CARDINALITY_MATCH:
		RunOrdering(request, false, MAXCARDINALITYMATCH, call);
		return true;
	case DriverKind::MAX_WEIGHTED_MATCH:
		if (!NoUsableEdge(request)) {
			RunOrdering(request, false, MAXWEIGHTMATCH, call);
		}
		return true;
	case DriverKind::JOHNSON:
		RunAllPairs(request, request.directed, JOHNSON, call);
		return true;
	case DriverKind::FLOYD_WARSHALL:
		RunAllPairs(request, request.directed, FLOYD, call);
		return true;
	case DriverKind::BETWEENNESS_CENTRALITY:
		RunAllPairs(request, request.directed, BETWEENCENTRALITY, call);
		return true;
	case DriverKind::PLANAR_FACES:
		// from_vid is the face, to_vid the edge and cost the side, 1 or 2.
		RunAllPairs(request, false, PLANARFACES, call);
		return true;
	case DriverKind::BANDWIDTH: {
		// The C entry (src/metrics/bandwidth.c) returns the value itself; here it becomes one row.
		// do_metrics has no notice stream, and returns 0 with err set on failure.
		DriverStreams streams;
		const uint64_t bandwidth =
		    pgrouting::drivers::do_metrics(request.edges_sql, BANDWIDTH, streams.log, streams.err);
		if (streams.err.str().empty()) {
			call.id_rows = SingleIdRow(static_cast<int64_t>(bandwidth));
			call.count = 1;
		}
		streams.Store(call);
		return true;
	}
	default:
		return false;
	}
}

} // namespace duckdb_pgrouting

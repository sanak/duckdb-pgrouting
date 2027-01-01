// SPDX-License-Identifier: GPL-2.0-or-later

// The drivers of the structural graph-analysis functions: planarity, line graphs, transitive
// closure, dominator tree, circuits and minimum cut. The circuits come from upstream's unified
// do_shortestPath, the others from per-family drivers. Each case passes exactly the
// arguments its upstream C entry (src/planar/isPlanar.c, src/lineGraph/*.c,
// src/transitiveClosure/transitiveClosure.c, src/dominator/lengauerTarjanDominatorTree.c,
// src/circuits/hawickCircuits.c, src/mincut/stoerWagner.c) passes.

#include "driver_groups.hpp"

#include "drivers/dominator/lengauerTarjanDominatorTree_driver.h"
#include "drivers/lineGraph/lineGraphFull_driver.h"
#include "drivers/lineGraph/lineGraph_driver.h"
#include "drivers/mincut/stoerWagner_driver.h"
#include "drivers/planar/isPlanar_driver.h"
#include "drivers/transitiveClosure/transitiveClosure_driver.h"

namespace duckdb_pgrouting {

bool CallAnalysisDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call) {
	const char *edges = request.edges_sql.c_str();
	switch (request.driver) {
	case DriverKind::IS_PLANAR: {
		// The C entry returns the driver's bool. An empty edge query is false, with no message.
		const bool planar = pgr_do_isPlanar(edges, &call.log, &call.notice, &call.err);
		if (call.err == nullptr) {
			call.id_rows = SingleIdRow(planar ? 1 : 0);
			call.count = 1;
		}
		return true;
	}
	case DriverKind::LINE_GRAPH:
		pgr_do_lineGraph(edges, request.directed, &call.edge_rows, &call.count, &call.log, &call.notice,
		                 &call.err);
		return true;
	case DriverKind::LINE_GRAPH_FULL:
		// The driver writes its whole line graph into the log (a debugging `#if 1` upstream), which
		// reaches DUCKDB_LOG_DEBUG like every driver log.
		pgr_do_lineGraphFull(edges, &call.line_graph_full_rows, &call.count, &call.log, &call.notice,
		                     &call.err);
		return true;
	case DriverKind::TRANSITIVE_CLOSURE:
		pgr_do_transitiveClosure(edges, &call.closure_rows, &call.count, &call.log, &call.notice, &call.err);
		return true;
	case DriverKind::DOMINATOR_TREE:
		// idom is the dominator's vertex index + 1 (its row's seq), as upstream emits it.
		pgr_do_LTDTree(edges, request.root, &call.pair_rows, &call.count, &call.log, &call.notice, &call.err);
		return true;
	case DriverKind::STOER_WAGNER:
		pgr_do_stoerWagner(edges, &call.min_cut_rows, &call.count, &call.log, &call.notice, &call.err);
		return true;
	case DriverKind::HAWICK_CIRCUITS:
		// Every elementary circuit is listed, so the answer can grow exponentially with the graph; the
		// driver polls for cancellation only before it starts.
		RunShortestPath(request, arrays, HAWICKCIRCUITS, call);
		return true;
	case DriverKind::HAWICK_UNIQUE_CIRCUITS:
		// The same enumeration; only the cheapest circuit of each vertex sequence is kept.
		RunShortestPath(request, arrays, HAWICKUNIQUECIRCUITS, call);
		return true;
	default:
		return false;
	}
}

} // namespace duckdb_pgrouting

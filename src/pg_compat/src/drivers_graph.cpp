// SPDX-License-Identifier: GPL-2.0-or-later

// Upstream's unified do_coloring (src/coloring/coloring_driver.cpp), whose rows are pairs: the
// components, pgr_makeConnected, the colorings, pgr_coreNumbers and pgr_makeBiconnectedPlanar. Each
// case passes the Which value its C entry (src/components/*.c, src/coloring/*.c,
// src/metrics/coreNumbers.c, src/planar/makeBiconnectedPlanar.c) passes.

#include "driver_groups.hpp"

#include <initializer_list>
#include <unordered_set>

#include "drivers/coloring_driver.hpp"
#include "pgrouting/input_access.hpp"

namespace duckdb_pgrouting {

EdgeCensus CountEdges(const DriverRequest &request) {
	const auto &input = LookupInput(request.edges_sql, KIND_EDGES);
	const int id = FindColumn(input, "id");
	const int source = FindColumn(input, "source");
	const int target = FindColumn(input, "target");
	const int cost = FindColumn(input, "cost");
	const int reverse_cost = FindColumn(input, "reverse_cost");
	const auto integer = [&](int column) {
		return column != -1 && ColumnClassOf(input, column) == ColumnClass::INTEGER;
	};
	const auto number = [&](int column) {
		return column != -1 && (ColumnClassOf(input, column) == ColumnClass::INTEGER ||
		                        ColumnClassOf(input, column) == ColumnClass::NUMERIC);
	};
	EdgeCensus census;
	if (!integer(id) || !integer(source) || !integer(target) || !number(cost) ||
	    (reverse_cost != -1 && !number(reverse_cost))) {
		return census;
	}
	census.rows = InputRowCount(input);
	std::unordered_set<int64_t> vertices;
	for (std::size_t row = 0; row < census.rows; row++) {
		for (const int column : {id, source, target, cost, reverse_cost}) {
			if (column != -1 && IsNull(input, row, column)) {
				return EdgeCensus();
			}
		}
		const auto source_id = ReadInt64(input, row, source);
		const auto target_id = ReadInt64(input, row, target);
		vertices.insert(source_id);
		vertices.insert(target_id);
		const bool inserted =
		    ReadDouble(input, row, cost) >= 0 || (reverse_cost != -1 && ReadDouble(input, row, reverse_cost) >= 0);
		if (!inserted) {
			continue;
		}
		census.inserted++;
		if (source_id == target_id) {
			census.self_loops++;
		}
	}
	census.vertices = vertices.size();
	census.readable = true;
	return census;
}

bool NoUsableEdge(const DriverRequest &request) {
	const auto census = CountEdges(request);
	return census.readable && census.rows > 0 && census.inserted == 0;
}

namespace {

void RunColoring(const DriverRequest &request, bool directed, Which which, DriverCall &call) {
	DriverStreams streams;
	pgrouting::drivers::do_coloring(request.edges_sql, directed, which, call.pair_rows, call.count, streams.log,
	                                streams.notice, streams.err);
	streams.Store(call);
}

} // namespace

bool CallGraphDriver(const DriverRequest &request, const DriverArrays &, DriverCall &call) {
	switch (request.driver) {
	case DriverKind::CONNECTED_COMPONENTS:
		RunColoring(request, false, CONNECTEDCOMPONENTS, call);
		return true;
	case DriverKind::STRONG_COMPONENTS:
		RunColoring(request, true, STRONGCOMPONENTS, call);
		return true;
	case DriverKind::BICONNECTED_COMPONENTS: {
		// Boost's biconnected_components puts a self-loop in no component, and upstream's
		// biconnectedComponents (src/components/components.cpp) files every edge under the index an
		// associative map reads back -- 0 for a self-loop -- in a vector sized by the component
		// count. A graph whose every inserted edge is a self-loop has no component, so that is
		// element 0 of an empty vector: undefined behaviour that crashes the process (PostgreSQL's
		// backend too). Such a graph has no biconnected component; the driver is not called.
		const auto census = CountEdges(request);
		if (census.readable && census.inserted > 0 && census.self_loops == census.inserted) {
			return true;
		}
		RunColoring(request, false, BICONNECTEDCOMPONENTS, call);
		return true;
	}
	case DriverKind::MAKE_CONNECTED:
		RunColoring(request, false, MAKECONNECTED, call);
		return true;
	case DriverKind::SEQUENTIAL_VERTEX_COLORING:
		RunColoring(request, false, SEQUENTIAL, call);
		return true;
	case DriverKind::BIPARTITE:
		RunColoring(request, false, BIPARTITE, call);
		return true;
	case DriverKind::EDGE_COLORING:
		RunColoring(request, false, EDGECOLORING, call);
		return true;
	case DriverKind::CORE_NUMBERS:
		RunColoring(request, false, CORENUMBERS, call);
		return true;
	case DriverKind::MAKE_BICONNECTED_PLANAR:
		if (!NoUsableEdge(request)) {
			RunColoring(request, false, BICONNECTEDPLANAR, call);
		}
		return true;
	default:
		return false;
	}
}

} // namespace duckdb_pgrouting

// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Shared by family_drivers.cpp and the drivers_*.cpp files, all on the pg_compat side. Each
// drivers_*.cpp calls one group of upstream's drivers, so no single file includes every driver
// header; family_drivers.cpp asks each group in turn.

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>

#include "c_common/enums.h"
#include "pgrouting/family_drivers.hpp"

struct Edge_rt;
struct Flow_t;
struct contracted_rt;
struct contractionHierarchies_rt;
struct II_t_rt;
struct IID_t_rt;
struct Line_graph_full_rt;
struct MST_rt;
struct Path_rt;
struct Routes_t;
struct StoerWagner_t;
struct TSP_tour_rt;
struct TransitiveClosure_rt;

namespace duckdb_pgrouting {

// A driver's raw outputs. One row pointer per upstream row struct, so every driver writes through a
// pointer of its own row type; RunFamilyDriver hands on the one its shape names (II_t_rt rows serve
// PAIRS and ID_VALUE, Path_rt rows PATH, KSP and CIRCUITS).
struct DriverCall {
	Path_rt *path_rows = nullptr;
	II_t_rt *pair_rows = nullptr;
	MST_rt *mst_rows = nullptr;
	Routes_t *route_rows = nullptr;
	TSP_tour_rt *tour_rows = nullptr;
	int64_t *id_rows = nullptr;
	IID_t_rt *triple_rows = nullptr;
	Edge_rt *edge_rows = nullptr;
	Line_graph_full_rt *line_graph_full_rows = nullptr;
	TransitiveClosure_rt *closure_rows = nullptr;
	StoerWagner_t *min_cut_rows = nullptr;
	Flow_t *flow_rows = nullptr;
	contracted_rt *contracted_rows = nullptr;
	contractionHierarchies_rt *hierarchy_rows = nullptr;
	std::size_t count = 0;
	char *log = nullptr;
	char *notice = nullptr;
	char *err = nullptr;
};

// Upstream's unified drivers report through streams, which its process files hand to
// report_messages. Store makes them DriverCall's malloc'd messages instead, as the per-family
// drivers write them.
struct DriverStreams {
	std::ostringstream log;
	std::ostringstream notice;
	std::ostringstream err;
	void Store(DriverCall &call) const;
};

// Upstream's C entries pass NULL as the combinations query of an array form, and the per-family
// drivers branch on that pointer: "" must therefore never reach them. The unified drivers take a
// string and read "" as "none".
inline const char *CombinationsOrNull(const DriverRequest &request) {
	return request.combinations_sql.empty() ? nullptr : request.combinations_sql.c_str();
}

// The withPoints C entries pass estimate_drivingSide's lowercased side; _pgr_exec has already
// rejected anything but r, l and b.
inline char LowerDrivingSide(const DriverRequest &request) {
	return static_cast<char>(std::tolower(static_cast<unsigned char>(request.driving_side)));
}

// The edge query's rows counted as base_graph.hpp's graph_add_edge inserts them: a row enters the
// graph when its cost or its reverse_cost is non-negative. `readable` is false when a column the
// count needs (id, source, target, cost, and reverse_cost if present) is missing, not of upstream's
// type class, or NULL in some row; the driver then reports that itself. The crash guards read it.
struct EdgeCensus {
	bool readable = false;
	std::size_t rows = 0;
	std::size_t inserted = 0;
	std::size_t self_loops = 0; // inserted rows whose source is their target
	std::size_t vertices = 0;   // distinct ends of all rows, inserted or not
};
EdgeCensus CountEdges(const DriverRequest &request);

// Whether the edge query has rows but none enters the graph. pgr_makeBiconnectedPlanar
// (src/planar/makeBiconnectedPlanar.cpp) and pgr_maxWeightedMatch
// (src/max_flow/maxWeightedMatching.cpp) then take the address of the first element of an empty
// vector, undefined behaviour; such a graph has nothing to add or match, so their drivers are not
// called. An empty query is left to the driver, which reports it.
bool NoUsableEdge(const DriverRequest &request);

// A driver that returns one value rather than rows (pgr_bandwidth's, pgr_isPlanar's) hands it on as
// the single row of ResultShape::IDS; the public overload names and types that column.
inline int64_t *SingleIdRow(int64_t value) {
	auto *row = static_cast<int64_t *>(std::malloc(sizeof(int64_t)));
	if (row == nullptr) {
		throw std::string("Out of memory!");
	}
	*row = value;
	return row;
}

// Runs do_shortestPath for one of the functions it serves, filling path_rows (drivers_path.cpp).
void RunShortestPath(const DriverRequest &request, const DriverArrays &arrays, Which which, DriverCall &call);

// Each calls request.driver if it belongs to the group and returns false otherwise.
bool CallPathDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call);
bool CallGraphDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call);
bool CallTreeDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call);
bool CallRoutesDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call);
bool CallTrspDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call);
bool CallTspDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call);
bool CallUnifiedDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call);
bool CallAnalysisDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call);
bool CallFlowDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call);
bool CallContractionDriver(const DriverRequest &request, const DriverArrays &arrays, DriverCall &call);

} // namespace duckdb_pgrouting

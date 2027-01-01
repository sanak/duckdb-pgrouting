// SPDX-License-Identifier: GPL-2.0-or-later

// The overload table of sql/metrics/*.sql: _pgr_betweennessCentrality(edges, directed), whose driver
// fills an IID_t_rt with the vertex in from_vid and its centrality in cost, _pgr_bandwidth(edges), whose
// one value the driver returns as a single IDS row, and _pgr_coreNumbers(edges).

#include "function_spec.hpp"

namespace duckdb_pgrouting {

const duckdb::vector<FunctionSpec> METRICS_SPECS = {
    {"pgr_betweennessCentrality", {ArgKind::EDGES_SQL}, {DIRECTED},
     ColumnsFlags(DriverKind::BETWEENNESS_CENTRALITY, "from_vid AS vid, cost AS centrality")},
    {"pgr_bandwidth", {ArgKind::EDGES_SQL}, {}, ColumnsFlags(DriverKind::BANDWIDTH, "id AS bandwidth"), "bandwidth"},
    {"pgr_coreNumbers", {ArgKind::EDGES_SQL}, {},
     ColumnsFlags(DriverKind::CORE_NUMBERS, "seq, id AS node, value AS core")},
};

} // namespace duckdb_pgrouting

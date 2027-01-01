// SPDX-License-Identifier: GPL-2.0-or-later

// The overload table of sql/circuits/*.sql: _pgr_hawickCircuits_v4(edges, starts, min_depth,
// max_depth, self_loops, u_turn_on_edge), whose C entry's columns the wrappers return as they are. The
// one-argument form is deprecated upstream and passes no starts, 0, BIGINT's maximum, true and true.

#include "function_spec.hpp"

namespace duckdb_pgrouting {

const duckdb::vector<FunctionSpec> CIRCUITS_SPECS = {
    {"pgr_hawickCircuits", {ArgKind::EDGES_SQL}, {},
     FamilyFlags(DriverKind::HAWICK_CIRCUITS, false, Projection::ALL)},
};

} // namespace duckdb_pgrouting

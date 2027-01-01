// SPDX-License-Identifier: GPL-2.0-or-later

// The overload table of sql/circuits/*.sql: _pgr_hawickCircuits_v4 and _pgr_hawickUniqueCircuits, both
// (edges, starts, min_depth, max_depth, self_loops, u_turn_on_edge), whose C entries' columns the
// wrappers return as they are. A single start vertex of 0 is passed as no start vertex. The
// one-argument pgr_hawickCircuits is deprecated upstream and passes no starts, 0, BIGINT's maximum, true
// and true.

#include "function_spec.hpp"

namespace duckdb_pgrouting {

namespace {

DriverFlags CircuitsFlags(DriverKind driver) {
	return FamilyFlags(driver, false, Projection::ALL);
}

} // namespace

const duckdb::vector<FunctionSpec> CIRCUITS_SPECS = {
    {"pgr_hawickCircuits", {ArgKind::EDGES_SQL}, {}, CircuitsFlags(DriverKind::HAWICK_CIRCUITS)},
    {"pgr_hawickCircuits", {ArgKind::EDGES_SQL, ArgKind::CIRCUIT_VID},
     {MIN_DEPTH, MAX_DEPTH, SELF_LOOPS, CIRCUIT_U_TURN}, CircuitsFlags(DriverKind::HAWICK_CIRCUITS)},
    {"pgr_hawickCircuits", {ArgKind::EDGES_SQL, ArgKind::START_VIDS},
     {MIN_DEPTH, MAX_DEPTH, SELF_LOOPS, CIRCUIT_U_TURN}, CircuitsFlags(DriverKind::HAWICK_CIRCUITS)},
    {"pgr_hawickUniqueCircuits", {ArgKind::EDGES_SQL},
     {CIRCUIT_START, MIN_DEPTH, MAX_DEPTH, SELF_LOOPS, CIRCUIT_U_TURN},
     CircuitsFlags(DriverKind::HAWICK_UNIQUE_CIRCUITS)},
    {"pgr_hawickUniqueCircuits", {ArgKind::EDGES_SQL, ArgKind::START_VIDS},
     {MIN_DEPTH, MAX_DEPTH, SELF_LOOPS, CIRCUIT_U_TURN}, CircuitsFlags(DriverKind::HAWICK_UNIQUE_CIRCUITS)},
};

} // namespace duckdb_pgrouting

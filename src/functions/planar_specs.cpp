// SPDX-License-Identifier: GPL-2.0-or-later

// The overload table of sql/planar/*.sql: _pgr_isPlanar(edges) RETURNS BOOLEAN, whose driver's bool
// arrives as a single IDS row. Without an OUT parameter PostgreSQL names the column after the
// function, lower-cased. _pgr_makeBiconnectedPlanar(edges) and _pgr_planarFaces(edges) return sets; the
// latter's C entry numbers the rows and passes the face, the edge and the side (an INTEGER) through.

#include "function_spec.hpp"

namespace duckdb_pgrouting {

const duckdb::vector<FunctionSpec> PLANAR_SPECS = {
    {"pgr_isPlanar", {ArgKind::EDGES_SQL}, {},
     ColumnsFlags(DriverKind::IS_PLANAR, "CAST(id AS BOOLEAN) AS pgr_isplanar"), "pgr_isplanar"},
    {"pgr_makeBiconnectedPlanar", {ArgKind::EDGES_SQL}, {},
     ColumnsFlags(DriverKind::MAKE_BICONNECTED_PLANAR, "seq, id AS start_vid, value AS end_vid")},
    {"pgr_planarFaces", {ArgKind::EDGES_SQL}, {},
     ColumnsFlags(DriverKind::PLANAR_FACES, "row_number() OVER () AS seq, from_vid AS face_id, "
                                            "to_vid AS edge_id, CAST(cost AS INTEGER) AS side")},
};

} // namespace duckdb_pgrouting

// SPDX-License-Identifier: GPL-2.0-or-later

#include "pgrouting/withpoints_keys.hpp"

namespace duckdb_pgrouting {

// A character-for-character copy of pgrouting::get_new_queries
// (third_party/pgrouting/src/cpp_common/utilities.cpp). do_shortestPathWithPoints calls that function
// to build the two SQL strings it then fetches. Its header belongs to the pg_compat side, which the
// callers in src/exec and src/functions never include, so the template is copied. The strings are only registry keys: the rows behind them are
// built by DuckDB from an equivalent parsed query (spec_functions.cpp). If upstream
// changes its template, every withPoints query fails with "no 'edges' input registered for query"
// naming upstream's new string; docs/UPSTREAM_SYNC.md makes diffing the two a step of every bump.
// The same template is `get_new_queries` in third_party/pgrouting/src/withPoints/get_new_queries.cpp,
// which the C entry of pgr_withPointsDD (src/driving_distance/driving_distance_withPoints.c) calls;
// that driver's inputs are registered under these keys too.
WithPointsKeys WithPointsDerivedKeys(const std::string &edges_sql, const std::string &points_sql) {
	WithPointsKeys keys;
	// clang-format off
	keys.of_points = std::string("WITH ")
	    + " edges AS (" + edges_sql + "), "
	    + " points AS (" + points_sql + ")"
	    + " SELECT DISTINCT edges.* FROM edges JOIN points ON (id = edge_id)";

	keys.no_points = std::string("WITH ")
	    + " edges AS (" + edges_sql + "), "
	    + " points AS (" + points_sql + ")"
	    + " SELECT edges.*"
	    + " FROM edges"
	    + " WHERE NOT EXISTS (SELECT edge_id FROM points WHERE id = edge_id)";
	// clang-format on
	return keys;
}

} // namespace duckdb_pgrouting

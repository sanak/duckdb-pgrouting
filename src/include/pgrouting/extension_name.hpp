// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// This extension's name, as LOAD and duckdb_extensions() spell it and as the `ext` tag of every
// function it registers holds it. Includes neither DuckDB nor the compat postgres.h. The name also
// appears where a constant cannot reach: the entry-point macro in pgr_duck_extension.cpp, the
// build files (CMakeLists.txt, extension_config.cmake, Makefile) and the release tooling.

namespace duckdb {

constexpr const char *PGR_DUCK_EXTENSION_NAME = "pgr_duck";

} // namespace duckdb

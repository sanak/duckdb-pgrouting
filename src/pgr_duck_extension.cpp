// SPDX-License-Identifier: GPL-2.0-or-later
#define DUCKDB_EXTENSION_MAIN

#include "pgr_duck_extension.hpp"

#include "duckdb.hpp"
#include "pgrouting/extension_name.hpp"
#include "pgrouting/register.hpp"

namespace duckdb {

static void LoadInternal(ExtensionLoader &loader) {
	RegisterMetaFunctions(loader);
	RegisterExec(loader);
	RegisterSpecFunctions(loader);
	RegisterExtractVertices(loader);
	RegisterFindCloseEdges(loader);
	RegisterDegree(loader);
}

void PgrDuckExtension::Load(ExtensionLoader &loader) {
	LoadInternal(loader);
}

std::string PgrDuckExtension::Name() {
	return PGR_DUCK_EXTENSION_NAME;
}

std::string PgrDuckExtension::Version() const {
#ifdef EXT_VERSION_PGR_DUCK
	return EXT_VERSION_PGR_DUCK;
#else
	return "";
#endif
}

} // namespace duckdb

extern "C" {

DUCKDB_CPP_EXTENSION_ENTRY(pgr_duck, loader) {
	duckdb::LoadInternal(loader);
}
}

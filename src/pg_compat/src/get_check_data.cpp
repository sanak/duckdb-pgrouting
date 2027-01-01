// SPDX-License-Identifier: GPL-2.0-or-later

// Link-time replacement for pgRouting's get_check_data.cpp. Upstream reads PostgreSQL tuples
// through heap_getattr and the type cache; here every value comes from a DuckDB vector, reached
// through input_access.hpp. Error texts are upstream's, character for character, because they
// are part of the documented behaviour.

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "pgrouting/pg_types.hpp"
#include "cpp_common/alloc.hpp"
#include "cpp_common/get_check_data.hpp"
#include "cpp_common/info_t.hpp"

namespace pgrouting {

bool column_found(int colNumber) {
	return colNumber != -1;
}

namespace {

bool Accepts(expectType expected, duckdb_pgrouting::ColumnClass actual) {
	using duckdb_pgrouting::ColumnClass;
	switch (expected) {
	case expectType::ANY_INTEGER:
		return actual == ColumnClass::INTEGER;
	case expectType::ANY_NUMERICAL:
		return actual == ColumnClass::INTEGER || actual == ColumnClass::NUMERIC;
	case expectType::TEXT:
		return actual == ColumnClass::TEXT;
	case expectType::CHAR1:
		return actual == ColumnClass::CHAR1 || actual == ColumnClass::TEXT;
	case expectType::ANY_INTEGER_ARRAY:
		return actual == ColumnClass::INTEGER_ARRAY;
	}
	return false;
}

const char *ExpectedName(expectType expected) {
	switch (expected) {
	case expectType::ANY_INTEGER:
		return "ANY-INTEGER";
	case expectType::ANY_NUMERICAL:
		return "ANY-NUMERICAL";
	case expectType::TEXT:
		return "TEXT";
	case expectType::CHAR1:
		return "TEXT";
	case expectType::ANY_INTEGER_ARRAY:
		return "ANY-INTEGER-ARRAY";
	}
	return "UNKNOWN";
}

// A column the query does not have reads as NULL. fetch_column_info leaves an optional column it did
// not find at -1, and upstream's fetch_basic_edge still reads the legacy `going` column when the
// query has neither `cost` nor `going`.
bool IsAbsent(const HeapTuple tuple, const Column_info_t &info) {
	return info.colNumber == -1 || duckdb_pgrouting::IsNull(*tuple->input, tuple->row, info.colNumber);
}

} // namespace

void fetch_column_info(const TupleDesc &tupdesc, std::vector<Column_info_t> &info) {
	for (auto &col : info) {
		col.colNumber = duckdb_pgrouting::FindColumn(*tupdesc->input, col.name);
		if (col.colNumber == -1) {
			if (col.strict) {
				throw std::string("Column '") + col.name + "' not Found";
			}
			continue;
		}
		const auto actual = duckdb_pgrouting::ColumnClassOf(*tupdesc->input, col.colNumber);
		if (!Accepts(col.eType, actual)) {
			throw std::string("Unexpected Column '") + col.name + "' type. Expected " + ExpectedName(col.eType);
		}
	}
}

int64_t getBigInt(const HeapTuple tuple, const TupleDesc &, const Column_info_t &info) {
	if (IsAbsent(tuple, info)) {
		throw std::string("Unexpected Null value in column ") + info.name;
	}
	return duckdb_pgrouting::ReadInt64(*tuple->input, tuple->row, info.colNumber);
}

double getFloat8(const HeapTuple tuple, const TupleDesc &, const Column_info_t &info) {
	if (IsAbsent(tuple, info)) {
		throw std::string("Unexpected Null value in column ") + info.name;
	}
	return duckdb_pgrouting::ReadDouble(*tuple->input, tuple->row, info.colNumber);
}

char getChar(const HeapTuple tuple, const TupleDesc &, const Column_info_t &info, bool strict, char default_value) {
	if (IsAbsent(tuple, info)) {
		if (strict) {
			throw std::string("Unexpected Null value in column ") + info.name;
		}
		return default_value;
	}
	return duckdb_pgrouting::ReadChar(*tuple->input, tuple->row, info.colNumber);
}

char *getText(const HeapTuple tuple, const TupleDesc &, const Column_info_t &info) {
	if (IsAbsent(tuple, info)) {
		throw std::string("Unexpected Null value in column ") + info.name;
	}
	return to_pg_msg(duckdb_pgrouting::ReadText(*tuple->input, tuple->row, info.colNumber));
}

// Upstream's getBigIntArr: a NULL cell, a column the query lacks and an empty array all read as no
// array (nullptr, size 0; get_array(..., allow_empty = true)), which the TRSP drivers then skip
// (`if (r.via)`). No driver frees the array, so the input registry keeps it (KeepArray) instead of pgr_alloc.
int64_t *getBigIntArr(const HeapTuple tuple, const TupleDesc &, const Column_info_t &info, size_t *size) {
	*size = 0;
	if (IsAbsent(tuple, info)) {
		return nullptr;
	}
	auto values = duckdb_pgrouting::ReadInt64Array(*tuple->input, tuple->row, info.colNumber);
	if (values.empty()) {
		return nullptr;
	}
	*size = values.size();
	return duckdb_pgrouting::KeepArray(std::move(values));
}

std::set<int64_t> get_pgset(ArrayType *v) {
	std::set<int64_t> result;
	if (v) {
		result.insert(v->values.begin(), v->values.end());
	}
	return result;
}

std::vector<int64_t> get_pgarray(ArrayType *v, bool allow_empty) {
	if (!v) {
		return {};
	}
	if (v->values.empty() && !allow_empty) {
		throw std::string("No elements found");
	}
	return v->values;
}

int64_t *get_array(ArrayType *v, size_t *size, bool allow_empty) {
	const auto values = get_pgarray(v, allow_empty);
	*size = values.size();
	auto *out = pgr_alloc(values.size(), static_cast<int64_t *>(nullptr));
	std::copy(values.begin(), values.end(), out);
	return out;
}

} // namespace pgrouting

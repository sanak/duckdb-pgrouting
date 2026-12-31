# pgr_duck

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/header-dark.svg">
  <img alt="pgr_duck: pgRouting for DuckDB" src="docs/images/header-light.svg">
</picture>

A DuckDB extension that brings [pgRouting](https://pgrouting.org/)'s graph algorithms to DuckDB,
with pgRouting's own SQL API, `pgr_` function names included. pgRouting's C++ code is compiled
unmodified and statically linked; only its PostgreSQL-specific layers are replaced.

> **Unofficial.** This extension is not affiliated with, endorsed by or sponsored by the pgRouting
> project or the Open Source Geospatial Foundation. pgRouting is a trademark of its owners; DuckDB
> is a trademark of the DuckDB Foundation.

[Playground](https://sanak.github.io/pgr_duck/) ·
[Functions](docs/FUNCTIONS.md) ·
[Differences from pgRouting](docs/DIFFERENCES.md) ·
[DuckDB-Wasm](docs/WASM.md) ·
[pgRouting documentation](https://docs.pgrouting.org/4.0/en/)

## Install

`pgr_duck` is a [DuckDB community extension](https://duckdb.org/community_extensions/). In DuckDB
v2.0.1:

```sql
INSTALL pgr_duck FROM community;
LOAD pgr_duck;
```

To update, run `UPDATE EXTENSIONS (pgr_duck);` and restart DuckDB.

Platforms: `linux_amd64`, `linux_arm64`, `osx_arm64`, `windows_amd64`, `windows_amd64_mingw`, and
[DuckDB-Wasm](docs/WASM.md).

For an older DuckDB version, an Intel Mac, or the extension's former name `pgrouting`, see
[Installing from a GitHub Release (deprecated)](docs/LEGACY_RELEASES.md).

## Example

```sql
CREATE TABLE edges (id BIGINT, source BIGINT, target BIGINT, cost DOUBLE, reverse_cost DOUBLE);
INSERT INTO edges VALUES (1, 5, 6, 1, 1), (2, 6, 10, -1, 1), (3, 6, 7, 1, 1), (4, 10, 7, 1, -1);

SELECT * FROM pgr_dijkstra('SELECT id, source, target, cost, reverse_cost FROM edges', 5, 7);
```

```
┌───────┬──────────┬───────────┬─────────┬───────┬───────┬────────┬──────────┐
│  seq  │ path_seq │ start_vid │ end_vid │ node  │ edge  │  cost  │ agg_cost │
│ int32 │  int32   │   int64   │  int64  │ int64 │ int64 │ double │  double  │
├───────┼──────────┼───────────┼─────────┼───────┼───────┼────────┼──────────┤
│     1 │        1 │         5 │       7 │     5 │     1 │    1.0 │      0.0 │
│     2 │        2 │         5 │       7 │     6 │     3 │    1.0 │      1.0 │
│     3 │        3 │         5 │       7 │     7 │    -1 │    0.0 │      2.0 │
└───────┴──────────┴───────────┴─────────┴───────┴───────┴────────┴──────────┘
```

The inner query is ordinary DuckDB SQL, so it can read any table, view or file DuckDB can.
Parameters with a default can be passed positionally, as in pgRouting, or by name:

```sql
SELECT * FROM pgr_dijkstraCost(
  'SELECT id, source, target, cost, reverse_cost FROM edges', 5, [7, 10], directed := false);
```

## Functions

Eighty-five pgRouting functions are available: shortest paths (Dijkstra, A*, K shortest paths, turn
restrictions), driving distance, traveling salesperson, spanning trees, components, flow, contraction
and more. See the [full list](docs/FUNCTIONS.md).

## Good to know

- **Equal-cost routes can vary between runs.** DuckDB scans in parallel, so where two routes cost
  exactly the same, either one may be returned.
- **Arguments must be constants**, not columns or subqueries. Use `SET VARIABLE` and `getvariable()`
  to pass a computed value.
- **Geometry needs duckdb-spatial.** Run `INSTALL spatial; LOAD spatial;` before
  `pgr_findCloseEdges`, or `pgr_extractVertices` on geometry.

[Differences from pgRouting](docs/DIFFERENCES.md) has the details and the known limits.

## In the browser

The [Playground](https://sanak.github.io/pgr_duck/) runs `pgr_duck` in DuckDB-Wasm and draws the
routes on a map, with nothing to install. Its data is pgRouting's sample graph, the Hiroshima road
network of the [pgRouting workshop](https://workshop.pgrouting.org/), and Overture Maps roads for an
area you choose. To use the extension in your own page, see [DuckDB-Wasm](docs/WASM.md).

## Building from source

Clone with submodules (`git clone --recurse-submodules …`, or
`git submodule update --init --recursive` in an existing clone), then see [AGENTS.md](AGENTS.md) for
the prerequisites and the build and test commands. [docs/RELEASE.md](docs/RELEASE.md) describes how
releases are made.

## License

GPL-2.0-or-later (see [LICENSE](LICENSE)), because pgRouting's GPL-2.0-or-later code is
statically linked. The corresponding source of each released binary is this repository at the commit its Release
names, including the submodules recorded there.

The workshop-hiroshima data under `test/data/workshop-hiroshima/` is © OpenStreetMap contributors,
available under the Open Database License 1.0; see its
[NOTICE.md](test/data/workshop-hiroshima/NOTICE.md).

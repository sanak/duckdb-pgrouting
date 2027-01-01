# Differences from pgRouting

`pgr_duck` runs pgRouting's own C++ code, so the algorithms are the same. This page lists what you
may notice when you move a query from PostgreSQL to DuckDB.

- [Writing queries](#writing-queries)
- [Results that can vary](#results-that-can-vary)
- [Fixed differences in results](#fixed-differences-in-results)
- [Geometry functions](#geometry-functions)
- [Limits](#limits)

## Writing queries

- **Inner queries are DuckDB SQL.** Array arguments are DuckDB lists: `[7, 10]` or `ARRAY[7, 10]`.
- **Named arguments** use DuckDB's `:=` (or `=>`).
- **A `NULL` argument returns no rows**, as it does for pgRouting's `STRICT` functions.
- **Every argument must be a constant.** No function takes a column as an argument.
- **A subquery cannot be an argument.** pgRouting's documentation sometimes passes
  `(SELECT geom FROM ...)` as a point. In DuckDB, use `SET VARIABLE` and `getvariable()` instead.
- **One-value functions work both ways.** `pgr_bandwidth`, `pgr_isPlanar`, `pgr_maxFlow`,
  `pgr_maxFlowMinCost_Cost` and `pgr_chinesePostmanCost` return a single value. Both
  `SELECT pgr_isPlanar('…')` and `SELECT * FROM pgr_isPlanar('…')` work.
- **`pgr_hawickUniqueCircuits`' start vertex is named `start_vid`.** pgRouting leaves that parameter
  unnamed.

## Results that can vary

DuckDB scans in parallel, so the order in which the inner query's rows reach the algorithm is not
fixed. An `ORDER BY` in the inner query does not change that. Where a problem has several valid
answers, the same query may therefore return a different one between runs. PostgreSQL's unordered
scans give pgRouting the same property.

Every answer is valid for its problem. Shortest paths are always equally short, apart from the
[A* case below](#limits).

| Functions | What can vary | What stays the same |
|---|---|---|
| Shortest paths | which of several equal-cost routes is returned | the cost |
| `pgr_ksp`, `pgr_withPointsKSP`, `pgr_turnRestrictedPath` with `heap_paths := true` | which extra candidate paths are returned, and their costs | |
| `pgr_kruskal*`, `pgr_prim*` | which of several minimum spanning forests is returned († for `pgr_kruskal*`) | the total cost |
| `pgr_TSP`, `pgr_TSPeuclidean` | the tour and its total cost, since both are approximations | the tour is valid |
| `pgr_makeConnected`, `pgr_sequentialVertexColoring`, `pgr_bipartite`, `pgr_topologicalSort`, `pgr_makeBiconnectedPlanar` | which valid answer is returned | |
| `pgr_edgeColoring` | which coloring is returned; it is not always valid, see [below](#fixed-differences-in-results) | |
| `pgr_cuthillMckeeOrdering`, `pgr_kingOrdering`, `pgr_sloanOrdering` | which valid ordering is returned (†) | |
| `pgr_lineGraph` | the orientation and order of the rows | |
| `pgr_lineGraphFull` | the negative ids it hands out | |
| `pgr_transitiveClosure` | the order inside each list | |
| `pgr_hawickCircuits`, `pgr_hawickUniqueCircuits` | the numbering and, without a start vertex, where each circuit starts; for `pgr_hawickUniqueCircuits` also which of several equally cheap parallel edges it uses | the vertices each circuit visits and its cost |
| `pgr_planarFaces` | the faces, their numbering and `side` | how many faces |
| `pgr_stoerWagner` | which of several equally cheap cuts is returned | the cut's cost |
| `pgr_lengauerTarjanDominatorTree` | `seq` and `idom` | |
| `pgr_pushRelabel`, `pgr_boykovKolmogorov`, `pgr_edmondsKarp`, `pgr_maxFlowMinCost` | which edges carry the flow | the flow's value and cost |
| `pgr_edgeDisjointPaths` | which paths are returned | how many |
| `pgr_maxCardinalityMatch` | which edges are matched (†) | how many |
| `pgr_maxWeightedMatch` | which edges are matched | their total cost |
| `pgr_chinesePostman` | where the tour starts: the first edge row's source | the tour's cost |
| `pgr_contraction`, `pgr_contractionDeadEnd`, `pgr_contractionLinear` | shortcut ids, their direction in an undirected graph, and which vertex a contracted tree collapses onto | shortest distances between the remaining vertices |
| `pgr_contractionHierarchies` | `metric`, `vertex_order` and the shortcuts | shortest distances |

† Some of these ties also follow the C++ standard library, so the answer can differ between Linux,
macOS, Windows and Wasm.

`pgr_TSPeuclidean` without `start_id` and `end_id` starts from whichever row arrives first. With
`end_id` alone, the tour starts at `end_id`.

## Fixed differences in results

- **`pgr_degree`** returns its rows sorted by vertex. Upstream's order is unspecified.
- **`pgr_extractVertices`** sorts `in_edges` and `out_edges`, and returns its rows ordered by `id`.
- **`pgr_findCloseEdges`** gives each input point its own `cap`, even when the same point is given
  twice. Upstream groups identical points into one `cap`. Rows come in input-point order, then by
  distance.

These may look like bugs of this extension, but pgRouting behaves the same way:

- **`pgr_edgeDisjointPaths` with many sources and one target** swaps `start_vid` and `end_vid`:
  `start_vid` shows the target, and `end_vid` the source.
- **`pgr_lengauerTarjanDominatorTree`'s `idom`** is the `seq` of the dominator's row, not a vertex id.
- **`pgr_edgeColoring` lists an edge twice** when its `cost` and `reverse_cost` are both usable and
  differ. For such edges, and for parallel edges, the colors can be wrong: two edges that share a
  vertex may have the same one. Give each pair of vertices one edge, with only a `cost`.
- **`pgr_planarFaces` may report the same `side` for both faces of an edge.** The faces are right.
- **`pgr_dagShortestPath` uses a two-way edge only from `source` to `target`.**
- **An empty array of end vertices** makes most shortest-path functions answer for every pair of the
  start vertices. `pgr_withPoints`, `pgr_trsp` and `pgr_dijkstraNear` return no rows instead.
- **An empty array of roots** makes `pgr_kruskal*` and `pgr_prim*` answer for the whole forest.

`pgr_hawickCircuits` changed in pgRouting 4.1, and so in `pgr_duck` v0.7.0: the column `path_seq` is
now `depth`, `pred` is new, each circuit opens instead of closing with a row of edge -1, and parallel
edges each give a circuit of their own.

## Geometry functions

`pgr_findCloseEdges`, and `pgr_extractVertices` on geometry, need
[duckdb-spatial](https://duckdb.org/docs/stable/core_extensions/spatial/overview):

```sql
INSTALL spatial;
LOAD spatial;
```

- **Automatic loading.** DuckDB itself does not autoload spatial. These functions load it when
  `autoload_known_extensions` is on, and first install it when `autoinstall_known_extensions` is
  also on (the default in release builds).
- **`GEOMETRY` is DuckDB's own type**, so `'POINT(1 2)'::GEOMETRY` works without spatial.
- **Lists of points.** `pgr_findCloseEdges` takes `GEOMETRY[]`. Build the list with `ST_Point`, or
  cast each element to `GEOMETRY`. A list of `ST_MakePoint` results (`POINT_2D`) is not cast
  implicitly, though a single `ST_MakePoint` point works.
- **`side` in `pgr_findCloseEdges`** follows the edge's direction at the closest point, because
  duckdb-spatial has no single-sided buffer. Near a vertex where an edge turns, it can differ from
  upstream. Upstream's corner cases are kept: `r` on the line, end points included; `l` past either
  end off the line, or with tolerance 0.
- **`dryrun := true`** writes the generated query to DuckDB's log instead of a NOTICE. Logging is off
  by default. Turn it on first with `SET enable_logging = true;` and a readable `logging_storage`
  such as `'memory'`, then read the query from `duckdb_logs` (level INFO).

## Limits

Except for `memory_limit`, which is a DuckDB setting, these come from pgRouting's own code.

- **Memory.** pgRouting's own allocations are not counted against DuckDB's `memory_limit`.
- **Very long routes can end the process on macOS**, because upstream's recursion can overflow a
  worker thread's stack. This affects a turn-restricted route re-routed over more than about ten
  thousand edges, and a Chinese Postman tour of more than about five thousand steps.
- **`pgr_aStar`, `pgr_aStarCost` and `pgr_aStarCostMatrix`** can return a route that costs more than
  the best one when one source has several targets. Use `pgr_dijkstra` where that matters.
- **The `pgr_bdDijkstra` and `pgr_bdAstar` families** occasionally return a route that costs more
  than the best one, even for one source and one target. Where an edge costs 0, the route can also
  pass through a vertex twice. Use `pgr_dijkstra` where that matters.
- **`pgr_contractionHierarchies`** is slow on large graphs: thousands of road segments take seconds
  to minutes. Its output is not a query-ready hierarchy either. `vertex_order` is not the
  contraction order, and the shortcuts do not always complete the hierarchy.
- **`pgr_TSP` and `pgr_TSPeuclidean`** slow down steeply with the number of stops, and cannot be
  cancelled while they improve the tour.

The [backlog](BACKLOG.md) records these and further upstream behaviours in technical detail.

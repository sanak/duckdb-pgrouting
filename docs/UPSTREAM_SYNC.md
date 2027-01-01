# Upstream sync procedure

pgRouting is a submodule pinned to a release tag and is never modified. Moving to a new tag is
the following checklist, in order. Every step either passes or tells you exactly what changed.

1. Bump `third_party/pgrouting` to the new tag and build (`GEN=ninja make release`). Compile
   errors are expected only in `src/exec` (a driver signature changed), in `src/pg_compat` (a new
   PostgreSQL seam appeared, or a per-family driver's signature changed in one of the
   `src/pg_compat/src/drivers_*.cpp` files).
   An error anywhere else means an upstream file joined the compiled set without being added to
   `cmake/pgrouting_sources.cmake`.

   Most families run on one of upstream's unified drivers, told apart by `enum Which`
   (`include/c_common/enums.h`). Each case passes the constants its C entry and `*_process.cpp` file
   pass, so diff both for every family at a bump, and `src/cpp_common/utilities.cpp` with them:

   | driver | called from | families |
   |---|---|---|
   | `do_shortestPath` | `RunShortestPath` in `drivers_path.cpp` | pgr_dijkstra (and Cost, CostMatrix, Near, NearCost), pgr_bdDijkstra, pgr_bellmanFord, pgr_edwardMoore, pgr_dagShortestPath, pgr_binaryBreadthFirstSearch, pgr_ksp, pgr_edgeDisjointPaths, pgr_hawickCircuits, pgr_hawickUniqueCircuits |
   | `do_shortestPathWithPoints` | `drivers_path.cpp`, `drivers_routes.cpp` | pgr_withPoints (and Cost, CostMatrix), pgr_withPointsKSP |
   | `do_astar` | `drivers_path.cpp` | pgr_aStar, pgr_bdAstar |
   | `do_spanningTree` | `drivers_tree.cpp` | pgr_kruskal and pgr_prim (and BFS, DFS, DD), pgr_breadthFirstSearch, pgr_depthFirstSearch, pgr_drivingDistance |
   | `do_maxFlow` | `drivers_flow.cpp` | pgr_maxFlow, pgr_pushRelabel, pgr_boykovKolmogorov, pgr_edmondsKarp |
   | `do_coloring` | `drivers_graph.cpp` | pgr_connectedComponents, pgr_strongComponents, pgr_biconnectedComponents, pgr_makeConnected, pgr_sequentialVertexColoring, pgr_bipartite, pgr_edgeColoring, pgr_coreNumbers, pgr_makeBiconnectedPlanar |
   | `do_ordering` | `drivers_unified.cpp` | the three orderings, pgr_topologicalSort, pgr_articulationPoints, pgr_bridges, pgr_maxCardinalityMatch, pgr_maxWeightedMatch |
   | `do_allpairs` | `drivers_unified.cpp` | pgr_johnson, pgr_floydWarshall, pgr_betweennessCentrality, pgr_planarFaces |
   | `do_metrics` | `drivers_unified.cpp` | pgr_bandwidth |

   These still have drivers of their own: pgr_dijkstraVia and pgr_withPointsVia
   (`drivers_routes.cpp`); pgr_trsp, pgr_trsp_withPoints, pgr_trspVia, pgr_trspVia_withPoints and
   pgr_turnRestrictedPath (`drivers_trsp.cpp`); pgr_withPointsDD (`drivers_tree.cpp`); pgr_TSP and
   pgr_TSPeuclidean (`drivers_tsp.cpp`); pgr_maxFlowMinCost, pgr_maxFlowMinCost_Cost,
   pgr_chinesePostman and pgr_chinesePostmanCost (`drivers_flow.cpp`); pgr_isPlanar, pgr_lineGraph,
   pgr_lineGraphFull, pgr_transitiveClosure, pgr_lengauerTarjanDominatorTree and pgr_stoerWagner
   (`drivers_analysis.cpp`); and the four contraction functions (`drivers_contraction.cpp`). If
   upstream moves one onto a unified driver, change its case to call that one, keep its `DriverKind`
   and its spec rows, and drop its driver file from `cmake/pgrouting_sources.cmake`.

   A C entry can also change the driver's rows while it returns them, and only its own source shows
   that: `src/max_flow/edge_disjoint_paths.c` sums `agg_cost` (`AddAggCosts` in `drivers_flow.cpp`) and
   `src/circuits/hawickCircuits.c` numbers the circuits (`EmitCircuits` in
   `src/exec/result_emitters.cpp`). Diff the `values[...]` part of every C entry at a bump. The checks
   that `src/spanningTree/spanningTree_process.cpp` makes before its driver are transcribed in
   `CheckRequest` (`src/exec/exec_function.cpp`).

   Re-read `include/chinese/chinesePostman.hpp` at every bump: the adapter's
   `PostmanStartsOffTheGraph` guard exists because its constructor crashes when the first edge row's
   source lies on no positive-cost direction and the positive directions are one connected piece or
   none, and goes once upstream no longer does. `pgr_edgeDisjointPaths(TEXT, ANYARRAY, BIGINT)` copies
   its SQL wrapper's `start_vid`/`end_vid` swap (`EdgeDisjointSwappedFlags` in
   `src/functions/max_flow_specs.cpp`); re-read `sql/max_flow/edgeDisjointPaths.sql` at every bump and
   drop the swap when upstream does. Re-read `sql/contraction/deadEndContraction.sql` and
   `linearContraction.sql` too (`ContractionFlags` in `src/functions/contraction_specs.cpp` copies
   their fixed methods and cycles).
2. Update `cmake/pgrouting_sources.cmake` for added or removed upstream files, one entry at a
   time. Never glob: the list is deliberately explicit so that a new upstream file is a decision
   rather than an accident. Do not list a `*_process.cpp` (those talk to PostgreSQL and this
   extension replaces them) and do not list an upstream file that upstream's own CMake omits.
3. Re-export the fixtures: `python3 scripts/export_sampledata.py`. A diff here means upstream
   changed the sample graph, which changes every expected result below it.
4. Regenerate the documentation-query tests: `python3 scripts/gen_docqueries_tests.py`. This runs
   every translated query against the build you just made, so it reports three different things
   and they must not be confused:
   - a clean run with no diff: nothing to do;
   - a diff in `test/pgrouting_ties.json`: an equal-cost tie now falls the other way, or a
     `pgr_kruskal*`/`pgr_prim*` block's spanning-forest invariant entry changed. That is a Boost,
     vcpkg or row-order change, not a routing defect. Review it and commit it.
   - a non-zero exit with a `Mismatch`: this build's answer is not an equal-cost alternative to
     upstream's. Investigate before committing anything.
   Read the diff against upstream's release notes either way.
   Only each implemented function's own documentation page is processed; a generated file that
   is no longer produced (its function's page vanished upstream, or it emits nothing) is removed
   by a regenerating run and reported by `--check`.
5. Re-diff the three PL/pgSQL functions this extension reimplements:
   `git -C third_party/pgrouting diff <old tag> <new tag> -- sql/utilities/extractVertices.sql sql/utilities/findCloseEdges.sql sql/metrics/degree.sql`.
   Carry any change to their column checks, modes, error texts or query into
   `src/functions/extract_vertices.cpp`, `src/functions/find_close_edges.cpp`
   and `src/functions/degree.cpp`. The generated `test/sql/pgrouting/utilities/*.test` and
   `metrics/degree.test` cover only the documented queries, so a silent change elsewhere would go
   unnoticed. Also re-diff the A* SQL wrappers' constant flags (`normal := false` in the
   many-to-one forms, astarCost's `ORDER BY`, bdAstar's `NUMERIC` defaults): their wording and flags
   are pinned only by hand-written tests, not by the generator.

   `src/pg_compat/src/drivers_trsp.cpp` refuses a NULL or empty restriction path for
   pgr_turnRestrictedPath because `Rule::Rule` (`src/cpp_common/rule.cpp`) takes the path's last
   element and `turnRestrictedPath_driver.cpp` builds a Rule from every row. Re-read both at a
   bump: if upstream skips such rows there (as its TRSP drivers do with `if (r.via)`) or guards
   `Rule`, delete the guard.

   `src/pg_compat/src/drivers_graph.cpp` and `drivers_unified.cpp` answer some graphs with no rows
   instead of calling the driver: pgr_biconnectedComponents over self-loops only
   (`biconnectedComponents` in `src/components/components.cpp` indexes an empty vector),
   pgr_sloanOrdering over more than two vertices without edges (Boost's `sloan_ordering` crashes;
   since 4.0.3 `src/ordering/sloanOrdering.cpp` answers one or two vertices itself), and
   pgr_makeBiconnectedPlanar and pgr_maxWeightedMatch without a usable edge (both take the address of
   an empty vector's first element; `NoUsableEdge`). Re-read them at a bump; if upstream guards one,
   delete the guard and its tests' comments.

   Three upstream faults are documented rather than worked around; rerun their examples at a bump and
   correct `docs/BACKLOG.md` and `docs/DIFFERENCES.md` when they are fixed: the dearer routes of the
   bidirectional searches (`include/cpp_common/bidirectional.hpp`), and `pgr_edgeColoring`'s and
   `pgr_planarFaces`' answers.
6. Run `python3 scripts/check_signatures.py`. It reports signatures that upstream added, removed or
   retyped. Adapt the overload tables (`src/functions/*_specs.cpp`) for new, changed or
   removed overloads. For a new upstream function whose name collides with a DuckDB name, or which
   does not apply to DuckDB, add it to `test/pgrouting_not_ported.json` with a reason. Never rename
   a function to dodge a collision. Diff `src/exec/withpoints_keys.cpp`
   against `pgrouting::get_new_queries` in `third_party/pgrouting/src/cpp_common/utilities.cpp` and copy
   any change verbatim: those strings are the keys `do_shortestPathWithPoints` looks the pgr_withPoints
   and pgr_withPointsKSP inputs up by. A drift shows up as every such query failing with "no 'edges'
   input registered for query". Upstream keeps a second copy of the same template in
   `third_party/pgrouting/src/withPoints/get_new_queries.cpp`, which the C entries of pgr_withPointsDD,
   pgr_withPointsVia, pgr_trsp_withPoints and pgr_trspVia_withPoints call; `drivers_tree.cpp`,
   `drivers_routes.cpp` and `drivers_trsp.cpp` pass their drivers the same `WithPointsDerivedKeys`
   strings, so diff that copy too.
7. Run the full suite: `make test_debug`, then push and let CI cover the remaining
   platforms and the two Wasm variants.
8. The bump lands on `main` only; the frozen `v1.5-variegata` branch does not take it.
9. Update `AGENTS.md` if the bump changed build commands, layout or conventions.
10. Users get the new pgRouting version only with a new release (`docs/RELEASE.md`).

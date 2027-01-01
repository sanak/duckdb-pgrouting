# Backlog

Work that was looked at and deliberately not done, each entry with the reason it was not done.
Nothing here is a correctness regression; the list exists so that every one of these is a recorded
decision rather than an oversight.

## Accepted as it is

- **`AssertFailedException` mapped to `InternalException`** in `src/exec/exec_common.cpp`. This is
  the only remaining path that can invalidate the whole DuckDB instance, and it is debug-only:
  CMake's default `CMAKE_CXX_FLAGS_RELEASE` is `-O3 -DNDEBUG`, this project never touches `NDEBUG`,
  and `NDEBUG` compiles upstream's `pgassert`/`pgassertwm` to `((void)0)`, so the arm cannot fire
  in a release build. Where it can fire it is the right mapping — an upstream invariant violation
  genuinely should stop everything in a debug build — so it is accepted rather than changed.
- **DuckDB CLI's `.mode json` does not quote string elements inside a `LIST` column.**
  `SELECT [1,2,3]` renders as `[1, 2, 3]`, which is valid JSON, but a `VARCHAR[]` column renders as
  bare identifiers, for example `[col0, col1, directed]`, which `json.loads` rejects — so
  `duckdbcli.query()` raises when a query returns such a column. `check_signatures.py` works around
  it locally by joining each list with `array_to_string(..., chr(31))` in SQL and splitting the
  result in Python. The fix does not belong in the shared `duckdbcli` module: the fault is in the
  CLI's own JSON renderer, not in anything `duckdbcli` decides.
- **`duckdbcli.query()` starts two subprocesses per query** — one for `DESCRIBE`, one for the
  query itself — and each one reruns the whole SQL preamble, which now loads five CSV fixtures.
  Across the 134 blocks that reach `db.query()` out of the 142 total across the fifteen selected
  pages (`pgr_dijkstra`, `pgr_dijkstraCost`, `pgr_dijkstraCostMatrix`, `pgr_dijkstraNear`,
  `pgr_dijkstraNearCost`, `pgr_withPoints`, `pgr_withPointsCost`, `pgr_withPointsCostMatrix`,
  `pgr_bdDijkstra`, `pgr_bdDijkstraCost`, `pgr_bdDijkstraCostMatrix`, `pgr_bellmanFord`,
  `pgr_edwardMoore`, `pgr_dagShortestPath`, `pgr_binaryBreadthFirstSearch`; 8 blocks are skipped),
  that is 268 process starts; each call now has a 120-second timeout. Acceptable for a tool that
  only runs at regeneration time, not in any inner loop a developer waits on repeatedly. Measured
  with all fifteen MVP functions implemented: 9.53 s for the whole argument-free run.
- **A defaulted parameter given both positionally and by name silently prefers the positional
  value.** For example `pgr_dijkstraNearCost(edges_sql, 6, [10, 11, 1], true, 2, cap := 1)` returns
  the same rows as `cap := 2` (the positional value), not `cap := 1` (the named one); PostgreSQL
  rejects such a call outright. DuckDB resolves named and positional arguments independently and
  this extension does not add its own check for the overlap.
- **`pgr_bdDijkstra*`, `pgr_bdAstar*` and `pgr_binaryBreadthFirstSearch` cannot be cancelled once
  the algorithm is running.** Upstream's `include/bdDijkstra/bdDijkstra.hpp`,
  `include/bdAstar/bdAstar.hpp`, `include/cpp_common/bidirectional.hpp` and
  `include/breadthFirstSearch/binaryBreadthFirstSearch.hpp` never call `CHECK_FOR_INTERRUPTS`,
  unlike `pgr_bellmanFord`, `pgr_edwardMoore` and `pgr_dagShortestPath`, whose headers do poll it
  inside their main loop. PostgreSQL runs the same unmodified algorithm bodies and is equally
  uncancellable there, so this is not a regression introduced by the shared interrupt path.
- **`pgr_trsp`, `pgr_trsp_withPoints`, `pgr_trspVia` and `pgr_trspVia_withPoints` cannot be
  cancelled while their restricted pass runs.** Each first finds plain shortest paths through
  `algorithms::dijkstra`, which polls `CHECK_FOR_INTERRUPTS` once per run, and then re-routes the
  paths a restriction applies to through upstream's `TrspHandler` (`src/trsp/trspHandler.cpp`),
  which never polls it. PostgreSQL runs the same code and is equally uncancellable there.
  `pgr_turnRestrictedPath` runs Yen's algorithm like `pgr_ksp` and is cancellable between its
  Dijkstra runs.
- **`pgr_turnRestrictedPath` refuses a restriction whose `path` is NULL or empty**
  (`Unexpected NULL or empty array in column path`). Upstream builds a `Rule` from every
  restriction row, and `Rule`'s constructor takes the path's last element, which is undefined
  behaviour for an empty path; the other four turn-restriction functions skip such a row, as
  upstream's `if (r.via)` does. The check (`src/pg_compat/src/drivers_trsp.cpp`) runs before the
  driver, so it fires even on an empty edge set.
- **`pgr_TSP` and `pgr_TSPeuclidean` keep upstream's tour rules, including the surprising ones.**
  A matrix whose vertices do not form one connected graph is toured only within the start's
  component, silently; self-loops and negative costs are dropped. `start_id := 0` means "not
  given", and with both `start_id` and `end_id` given a real vertex 0 disappears from the tour,
  because upstream adds its temporary vertex under id 0 (`do_tsp`, `src/tsp/tsp.cpp`). Where two
  consecutive stops have no direct matrix entry, `get_min_cost` sums the distances of the path's
  predecessors instead of its edge weights and under-reports the cost (over `1-2` of cost 1 and
  `2-3` of cost 10, `1 → 3` is reported as 1). All of it runs unmodified here as under PostgreSQL;
  `test/sql/tsp_exec.test` pins each case. The last one is a candidate to report upstream.
- **`pgr_TSP` and `pgr_TSPeuclidean` cannot be cancelled during their improvement pass, and its
  time grows with about the fourth power of the number of stops.** `crossover_optimize`
  (`src/tsp/tsp.cpp`) re-evaluates the whole tour for every pair of positions; upstream polls
  `CHECK_FOR_INTERRUPTS` only before the approximation and inside the Dijkstra run of a missing
  matrix entry, which a complete matrix never needs. Upstream's code built on its own took 3.8 s
  for 400 random points and 68 s for 800 (macOS arm64). PostgreSQL runs the same code.
- **Three upstream crashes on degenerate graphs are answered with no rows instead.**
  `pgr_biconnectedComponents` over a graph whose every usable edge is a self-loop makes upstream's
  `biconnectedComponents` (`src/components/components.cpp`) index an empty vector, and
  `pgr_sloanOrdering` over more than two vertices without a usable edge crashes inside Boost's
  `sloan_ordering` (upstream answers one or two vertices itself since 4.0.3);
  either ends the process, as it would end a PostgreSQL backend. The adapter checks the
  materialized edges first and returns no rows without calling the driver
  (`src/pg_compat/src/drivers_graph.cpp`, `drivers_unified.cpp`). `pgr_chinesePostman` and
  `pgr_chinesePostmanCost` start their tour at the first edge row's source, and crash when that
  vertex lies on no direction with a positive cost and the positive directions are all one
  connected piece, or there are none (`include/chinese/chinesePostman.hpp` reads the last key of an
  empty map, or dereferences a null edge); where upstream survives such a start it returns no tour,
  so `src/pg_compat/src/drivers_flow.cpp` answers those crashing inputs with no rows without
  calling it. `pgr_makeBiconnectedPlanar` and `pgr_maxWeightedMatch` take the address of the first
  element of an empty vector when no row of the edge query is usable, which is undefined behaviour;
  the adapter answers those graphs with no rows as well (`NoUsableEdge`,
  `src/pg_compat/src/driver_groups.hpp`). All of these are candidates to report upstream.
  `sloan_ordering` also touches one element past the end of its degree-indexed bit vector
  (`shrink_trace[maximum_degree]`) on ordinary graphs, which stays inside the allocated storage
  unless the maximum degree is a multiple of 64.
- **The graph-analysis functions keep upstream's answers on degenerate and doubled edges.** An
  undirected function reads an edge whose `cost` and `reverse_cost` are both usable and differ as
  two parallel edges (`graph_add_edge`, `include/cpp_common/base_graph.hpp`): `pgr_bridges` never
  reports it, `pgr_biconnectedComponents` lists it twice (and, in `test/sql/components_exec.test`'s
  example, files the next edge with it), and `pgr_bridges` misses a bridge whose end carries a
  self-loop. `pgr_biconnectedComponents` also files a self-loop under the first real component: over
  `(1,1,1,1,1),(2,2,3,1,1)` (edge 1 a self-loop on vertex 1, edge 2 from 2 to 3) it answers
  `(1,1,1) (2,1,2)`. `pgr_edgeColoring` lists such an edge twice as well, and since
  4.1.0 it also lists self-loops and parallel edges, which 4.0.3 left out: Boost's `edge_coloring` is
  for graphs without parallel edges, and with them two edges that share a vertex can get one color. On
  60 random graphs of 12 edges with unequal costs, every answer of 4.1.0 had such a clash and none of
  4.0.3's had. A candidate to report upstream. `pgr_sloanOrdering` orders only one connected part and repeats the smallest vertex id in the
  remaining positions (upstream's own pgTAP test marks it TODO).
- **The structural graph functions keep upstream's answers.** `pgr_lengauerTarjanDominatorTree`'s
  `idom` is the dominator's vertex index + 1 — the `seq` of the dominator's own row — rather than a
  vertex id, and 0 for the root and unreachable vertices. `pgr_stoerWagner` names each cut edge by
  the first edge between its two vertices with the same cost, so a bundle of equal parallel edges is
  reported as one id repeated; it raises Boost's `the input graph must have at least two vertices.`
  on a graph of fewer than two vertices, and returns nothing, silently, for a disconnected one.
  `pgr_hawickCircuits` reports a directed self-loop as a circuit and, among parallel edges, one circuit
  for every combination of them, so their number multiplies. `pgr_planarFaces` takes `side` from the
  direction in which Boost's embedding holds an edge (`FaceVisitor`, `src/planar/planarFaces.cpp`),
  which can be the same on both of the edge's visits: over the sample graph, read in id order, edges 8 and 9
  are then listed twice with side 2, where its documentation promises sides 1 and 2. A candidate to report
  upstream. `pgr_transitiveClosure` lists a vertex twice in its own list for a two-way
  self-loop. `pgr_bandwidth` raises `No edges found` for an empty edge query, where
  `pgr_isPlanar` answers false. `pgr_lineGraph` drops the line graph's self-loops when undirected
  and keeps them when directed.
- **The line graphs, the closure lists, the circuits' numbering, the planar faces, the pairs of
  `pgr_makeBiconnectedPlanar`, the dominator tree's numbering and `pgr_stoerWagner`'s tied cuts depend
  on the edge order.** Each follows the order the vertices or
  edges enter the graph (see `docs/DIFFERENCES.md`); the tests assert the order-free facts
  wherever the answer is not forced.
- **The flow functions keep upstream's answers.** `pgr_edgeDisjointPaths` with many sources and
  one target swaps `start_vid` and `end_vid` (its SQL wrapper selects them in the other order);
  among parallel edges it names the one read first for every path that uses either; it skips a
  pair whose source is its target silently where the max-flow functions raise `A source found as
  sink`; and upstream's C entry restarts `path_seq` only after edge -1 where this extension's
  K-shortest-path numbering restarts after any negative edge, which differs only for negative
  edge ids of the caller's own. `pgr_chinesePostmanCost` counts a cost for two separate cycles
  whose tour `pgr_chinesePostman` does not return, and among parallel edges the tour always takes
  the cheapest while the cost counts each one. A tour that cannot be completed reports `No paths
  found` only to the log. `pgr_maxCardinalityMatch` over a query with neither `cost` nor `going`
  raises `Unexpected Null value in column going`: upstream reads that column regardless, and a
  column the query lacks reads as NULL here. `pgr_pushRelabel` can report flow going both ways
  along one edge, a circulation of value 0, even when no target is reachable; the other two
  algorithms and `pgr_maxFlow` report none.
- **Which edges carry a maximum flow, which disjoint paths, which matched edges and where the
  Postman's tour starts depend on the edge order.** The values do not: a flow's value and cost,
  the number of paths per pair, the size of the matching, and the tour's length and cost. Which
  maximum matching `pgr_maxCardinalityMatch` returns also depends on the C++ standard library:
  Boost's greedy start sorts equal-degree edges with an unstable sort, so Linux and macOS return
  different matchings of the same size. The tests assert those wherever the answer is not forced.
- **The contraction functions keep upstream's answers, and they depend on the edge order.**
  Shortcut ids are handed out in creation order and, in an undirected graph, a shortcut points
  the way the edges were read; a tree component collapses onto whichever vertex the order leaves,
  and in a directed graph a vertex with incoming edges only counts as a dead end and is listed
  under every vertex that reaches it. What holds in any order: between the vertices left, the
  contracted graph keeps every shortest distance. `methods => []` raises `No elements found`
  (PostgreSQL says `One dimension expected`, since its empty arrays have no dimension).
- **`pgr_contractionHierarchies` keeps upstream's hierarchy, which is not a complete one.** Its
  ranking, its metrics and its shortcuts all change with the edge order; `vertex_order` numbers
  the vertices by a second queue keyed by metric, not in contraction order, and upstream's
  shortcut rules do not always add every shortcut an upward/downward search needs. What holds:
  every vertex not forbidden is ranked once, and the original graph plus the shortcuts keeps
  every shortest distance. Its undirected graph keeps one edge per vertex pair (parallel edges,
  and a `cost` that differs from `reverse_cost`, collapse to the last one read), and its witness
  search bound is an integer, so with every cost below 1 no shortcut is made. Candidates to
  report upstream.
- **A Chinese Postman tour of thousands of steps can exhaust a thread's stack.** Upstream's
  `EulerCircuitDFS` (`include/chinese/chinesePostman.hpp`) recurses once per step of the tour: on
  a 512 KB stack (a macOS worker thread) a tour of 5000 to 8000 steps overflows it and ends the
  process, on 8 MB one of 70000 to 100000; ASan builds need more stack per frame. No test builds
  a long tour. Fixing it would mean changing upstream's recursion.
- **Graph orderings, colorings, `pgr_makeConnected` and `pgr_topologicalSort` depend on the edge
  order, and the bandwidth orderings on the C++ standard library.** Their vertices enter the graph
  in the order the edges are read, and Boost's `cuthill_mckee_ordering`, `king_ordering` and
  `sloan_ordering` break ties with `std::sort`, `std::make_heap` and `std::priority_queue`. On
  upstream's own ten-vertex example this build's king ordering starts `4 0` where upstream's
  transcript starts `0 4`. Every answer is valid; the tests assert validity wherever the answer is
  not forced.
- **The graph-analysis functions cannot be cancelled once their algorithm runs.** Each polls
  `CHECK_FOR_INTERRUPTS` once, before its Boost call (`pgr_biconnectedComponents` never does).
  `pgr_bridges` runs one connected-components pass per candidate edge, so its time grows with about
  the square of the edge count, and `pgr_johnson` / `pgr_floydWarshall` allocate their
  vertices-squared matrix before polling. PostgreSQL runs the same code. `pgr_bandwidth`,
  `pgr_isPlanar`, `pgr_lengauerTarjanDominatorTree`, `pgr_hawickCircuits`, `pgr_hawickUniqueCircuits`,
  `pgr_coreNumbers` and `pgr_maxWeightedMatch` poll once as well, and `pgr_makeBiconnectedPlanar` and
  `pgr_planarFaces` only between their Boost calls;
  `pgr_lineGraph`, `pgr_lineGraphFull`, `pgr_transitiveClosure` and `pgr_stoerWagner` never do.
  `pgr_hawickCircuits` lists every elementary circuit, whose number can grow exponentially with the
  graph, and `pgr_transitiveClosure` holds up to vertices-squared ids. `pgr_pushRelabel`,
  `pgr_boykovKolmogorov`, `pgr_edmondsKarp` and `pgr_maxFlow` poll once before their Boost call,
  `pgr_edgeDisjointPaths` once per pair and `pgr_maxCardinalityMatch` once; the minimum-cost flow
  functions and the Chinese Postman never do. The contraction functions poll only in
  two places: the dead-end pass, once per dead end removed, and `pgr_contractionHierarchies`, once
  per witness search, so Hierarchies can be cancelled between witness searches. Linear contraction
  and the repetition of `cycles` never poll, and a huge `cycles` (such as 2147483647) is not
  bounded: where only linear work remains it cannot be cancelled (upstream behaves the same).
  `pgr_contractionHierarchies` over 8000 road segments takes about 16 seconds undirected, and over
  16000 more than two minutes and 2.5 GB.
- **A turn-restricted path that must be re-routed over thousands of edges can exhaust a thread's
  stack.** Upstream's `TrspHandler::construct_path` (`src/trsp/trspHandler.cpp`) recurses once per
  edge of the path it rebuilds. PostgreSQL runs it on a backend's main thread (8 MB of stack by
  default); DuckDB runs table functions on worker threads, whose stack is much smaller on some
  platforms (512 KB on macOS; Linux worker threads normally get 8 MB, and Wasm was not measured).
  An overflow aborts the process rather than raising an error. On a macOS release build, a
  re-routed path of 10000 edges works and 15000 crashes the process (SIGBUS) on a 512 KB worker
  thread; under the ASan build a re-routed path of 1500 edges already overflows a macOS worker.
  Which thread runs the function — a worker, or the calling thread with its larger stack — is not
  fixed, so the same query may crash only sometimes. The tests keep re-routed paths below 1000
  edges. Fixing it would mean changing upstream's recursion.
- **An empty array argument is read the way upstream's unified drivers read it.** With starts but no
  ends the unified shortest-path drivers pair every start with every other start (`get_combinations`,
  `src/cpp_common/combinations.cpp`), as the cost-matrix functions rely on, so
  `pgr_bellmanFord(edges, [6, 10], [])` answers both pairs; the max-flow driver does the same and then
  refuses them with `A source found as sink`. Without roots the kruskal and prim families answer for
  the whole forest. Before 4.1.0 only the pgr_dijkstra and
  pgr_withPointsCost families did so; the others returned nothing, or raised `No elements found`.
  `pgr_withPoints` many-to-many still returns nothing, because it searches the reversed graph and the
  starts are then the empty side, and so does `pgr_trsp`, whose driver uses an older
  `get_combinations`.
- **`pgr_dagShortestPath` reads an edge usable both ways as source to target only**
  (`add_no_edge_cycle`, `include/cpp_common/base_graph.hpp`, since 4.1.0), where 4.0.3 raised
  `The graph must be a DAG.` A longer cycle still raises it.
- **`pgr_aStar` / `pgr_aStarCost` / `pgr_aStarCostMatrix` can return a dearer-than-optimal cost when
  a source has several targets.** `distance_heuristic::operator()` in
  `include/astar/astar.hpp` minimizes over the still-open goals but erases a goal from that set as
  soon as it is first discovered, before its cost is final; from then on the heuristic is no longer
  admissible for that goal, so A* can settle for a worse route to it. It never returns a cheaper
  route than Dijkstra's, only a costlier one, and only when a source has more than one target (see
  `test/sql/astar_workshop.test`, which checks the one-target-per-source case exactly and the
  many-target case only for that direction). PostgreSQL runs the same unmodified header and has the
  same behaviour, so this is not a regression introduced here; it is not fixed here because upstream
  files are never modified. A candidate to report upstream.
- **The `pgr_bdDijkstra` and `pgr_bdAstar` families can return a dearer-than-optimal route.** Both
  search through `include/cpp_common/bidirectional.hpp`, whose `found()` considers only vertices
  finished from both sides and ends the search at the first one that is dearer than the best so
  far, without comparing the two queues' tops with that best; a cheaper route whose meeting vertex
  is not finished yet is lost. Over `(1,3,4,3,5),(2,2,4,3,9),(3,1,4,5,3),(4,1,2,3,3),(5,3,2,9,1)`
  (`id, source, target, cost, reverse_cost`), directed, `pgr_bdDijkstra` from 1 to 4 answers 6 where
  `pgr_dijkstra` answers 5. `pgr_bdAstar` does the same with a heuristic that is always 0, so the
  heuristic is not the cause. `found()` also moves the meeting vertex to a later one of equal cost
  (`>=`), so a zero-cost edge can add a detour: `(1,1,3,3,-1),(2,2,3,3,0)`, undirected, from 1 to 3
  passes `1, 3, 2, 3`, at the right total cost. The search is the same from 4.0.2 to 4.1.0, and
  both examples still answer so; it is not fixed here because upstream files are never modified. A candidate to report upstream.
- **Driver allocations are not counted by `memory_limit`.** pgRouting's drivers build their graphs
  and results with `new` and `malloc`, which DuckDB's buffer manager never sees, so a query's
  routing work can exceed `memory_limit` (and, in Wasm, press against the 4 GB address space)
  without DuckDB refusing it. PostgreSQL's `work_mem` does not bound them either. Accepted: the
  alternative is an allocator shim inside unmodified upstream code.

## Closed as declined

- **A pgrouting-specific log tag.** `DUCKDB_LOG_INFO` has no tag parameter, and adding one needs a
  `LogType` class plus the `DUCKDB_LOG` macro. The extension's messages are therefore not
  filterable by tag name in `duckdb_logs`. They are still visible: they arrive with an empty
  `type` and the level upstream chose — `INFO` for a notice, `DEBUG` for a log line — which is
  what `test/sql/dijkstra_errors.test` asserts against. Reopen only if something needs tag-based
  filtering for its own sake.

## Test tooling gaps

- **Three of the eight tie-downgraded `pgr_dijkstra` blocks have no exact-row counterpart anywhere
  in the repository.** `q93`, `q133` and `q136` are pinned only by the `differing_rows` count
  recorded for them in `test/pgrouting_ties.json`; `test/sql/dijkstra.test` keeps an exact-row block
  for every other tie-downgraded shape (q4, q5, q6, q7 and q96) but never mentions q93, q133 or
  q136. This is acceptable today: every tie-downgraded block, these three included, still asserts
  upstream's own `start_vid`/`end_vid`, row count and total `agg_cost` (the companion query's
  `GROUP BY start_vid, end_vid` / `count(*)` / `max(agg_cost)`); only the specific `node`/`edge`
  route on the equal-cost tie is left unpinned. All three are, in fact, the same documented (12, 7)
  tie that q96's exact-row block in `test/sql/dijkstra.test` already covers (q93 and q133 each
  compute that single pair directly; q136's 12-row result contains it as one of four combinations,
  and its `differing_rows: 2` matches q93/q133's own two differing cells exactly). A future
  contributor who wants an exact-row regression signal for one of these three specifically, rather
  than relying on q96's coverage of the same tie, should add a hand-written block for it to
  `test/sql/dijkstra.test` the way q4/q5/q6/q7/q96 already have one. Those per-family functions' own
  tie-downgraded blocks (18 in `test/pgrouting_ties.json` across pgr_bdDijkstra, pgr_bellmanFord,
  pgr_edwardMoore, pgr_dagShortestPath and pgr_binaryBreadthFirstSearch) are pinned the same way: by
  `start_vid`/`end_vid`, row count and `agg_cost` only, never the specific node/edge route on the
  tie. The hand-written layer-3 tests for those families (`test/sql/bd_dijkstra.test`,
  `test/sql/bellman_ford.test`, `test/sql/dag_shortest_path.test` and `test/sql/binary_bfs.test`)
  likewise assert `start_vid`, `end_vid` and `agg_cost`, never a path.

## Unreachable today

Each of these would be a change no test could observe, so none of them is made:

- `duckdb_pgrouting::ColumnClass::CHAR1` in `src/include/pgrouting/input_access.hpp` is never
  produced by `ClassOf`, so the `CHAR1` arm of `Accepts` in `src/pg_compat/src/get_check_data.cpp`
  cannot fire.
- `getText` in `src/pg_compat/src/get_check_data.cpp` returns a `std::malloc`'d buffer with no
  owner. Unreachable on the pgr_dijkstra path, which fetches no TEXT column.
- `seq[i] = NumericCast<int32_t>(k + 1)` in `src/exec/result_emitters.cpp` throws past 2^31
  result rows. Upstream uses `int` for `seq` too, so matching it is the deliberate choice.
- `TagFunctions` in `src/functions/spec_functions.cpp` resolves the same catalog entry
  once per spec, so two specs disagreeing on `pgrouting_name` for one public name would resolve
  silently to the first.
- The "No elements found" text in `get_pgarray` (`src/pg_compat/src/get_check_data.cpp`) has no
  test, because no registered pgr_dijkstra overload reaches it: an empty id list, for example
  `pgr_dijkstra(sql, []::BIGINT[], 3)`, returns zero rows rather than raising.
- **`to_list_literal`'s empty-but-present array case is unexercised.** `export_sampledata.py`'s
  `to_list_literal` turns PostgreSQL's `{}` into `[]`; an `""` cell (no array text at all) instead
  short-circuits to `""` before that conversion runs. No row in the current fixture set carries an
  empty-but-present array, so the `{}` → `[]` path is not pinned by any test.

## No coverage, by nature

- The `InternalException` and `OutOfMemoryException` arms of the error mapping in
  `src/exec/exec_common.cpp` have no test coverage, because neither is reachable from plain SQL
  without fault injection. The rest of that mapping is pinned by `test/sql/dijkstra_errors.test`,
  but any claim that the mapping is covered has to carry this qualifier — it is never true
  unqualified.
- **`dijkstra/dijkstraCostMatrix.pg` produces no generated test file.** Its only runnable
  block, q1, passes a scalar subquery (`(SELECT array_agg(id) FROM vertices WHERE id IN (...))`)
  as the vertex array, which DuckDB rejects in the argument of a table function that is not
  in-out (`Table function cannot contain subqueries`), so it is skipped in
  `test/pgrouting_skip.json`; q2 nests the same subquery inside `pgr_TSP`'s matrix query and is
  skipped for the same reason. Coverage for `pgr_dijkstraCostMatrix` instead comes from the
  hand-written `test/sql/dijkstra_cost.test`. The workaround for the scalar-subquery shape, used
  there and available to any caller: `SET VARIABLE ids = (SELECT list(id) FROM vertices WHERE
  ...);` then pass `getvariable('ids')` as the vertex-array argument. Every other stem of the
  category has a generated file.
- **`bdDijkstra/bdDijkstraCostMatrix.pg` produces no generated test file either**, for the same
  reason: its only runnable block, q2, passes a scalar subquery as the vertex array and is
  skipped in `test/pgrouting_skip.json`; q3 nests it inside `pgr_TSP`'s matrix query and is
  skipped too. Coverage for `pgr_bdDijkstraCostMatrix` comes from the hand-written
  `test/sql/bd_dijkstra.test`, which also pins upstream's q2 rows.
- **`astar/aStarCostMatrix.pg` and `bdAstar/bdAstarCostMatrix.pg` produce no generated test
  file either**, for the same reason: q2 passes a scalar subquery and is skipped in
  `test/pgrouting_skip.json`, and q3, which nests the same subquery inside `pgr_TSP`'s matrix
  query, is skipped too. `test/sql/astar.test` and `test/sql/bd_astar.test` pin both q2 results.
- **`driving_distance/dijksraDD-issue729.pg` produces no generated test file.** It is a regression
  script with no named blocks.
- **A depth- or distance-limited `pgr_kruskalBFS`/`kruskalDFS`/`kruskalDD`/`primBFS`/`primDFS`/
  `primDD` generated block asserts only the tree structure, not which vertices are reached.**
  Its spanning-forest invariant (each root's single depth-0 row, no repeated node, every other
  row hanging off its predecessor one level up) holds for any equal-cost forest a `max_depth` or
  a `distance` bound is applied to, but not which vertices fall inside that bound: which forest is
  built among equal-cost edges depends on the C++ standard library, and a bounded walk of a
  different forest can legitimately stop at different vertices. Only the unlimited `*BFS`/`*DFS`
  forms (no `max_depth` given) add a fifth column asserting each root's total row count, since an
  unlimited walk always reaches its whole connected component regardless of which forest was
  built. `test/sql/spanning_tree.test` is the hand-written coverage for a bound's own behaviour
  (`max_depth`/`distance` limits, negative-value errors, defaults).
- **`trsp/trspVia.pg` and `trsp/trspVia_withPoints.pg` q9 are skipped**
  (`test/pgrouting_skip.json`): their final `SELECT`, a `UNION` feeding a `LEFT JOIN`, has no
  `ORDER BY`, so its row order is not defined; this build returns upstream's own rows, just in
  another order.
- **`tsp/TSPeuclidean.pg` produces no generated test file, and `tsp/TSP.pg` only its q3.**
  `TSPeuclidean.pg` q1 reads a `vertices.geom` column the sample data does not carry and q2–q4
  read upstream's `wi29` table; `TSP.pg` q1, q2, q4 and q5 pass a scalar subquery. Besides, most
  of those tours depend on the row order. `test/sql/tsp.test` runs only the q1/q2 matrix
  (`pgr_dijkstraCostMatrix` over the sample vertices other than 2, 4, 13 and 14) through
  `getvariable()` and asserts what every valid tour over it shares; q4's six-vertex directed
  matrix, and q5's tour of it, have no counterpart there. `test/sql/tsp_exec.test` and
  `test/sql/tsp_euclidean_exec.test` pin the tours of inputs small enough to have one answer.
- **No test crosses a 2048-row output chunk for `pgr_TSP` or `pgr_TSPeuclidean`.** A tour that
  long has more than 2047 stops, which upstream's improvement pass would take about an hour on
  (see "Accepted as it is"). Their emitter numbers `seq` from the chunk offset exactly as the
  tree emitter does, which `test/sql/driving_distance_exec.test` crosses chunks with.
- **`components/makeConnected.pg` and `ordering/topologicalSort.pg` produce no generated test
  file, and `coloring/bipartite.pg` q3, `ordering/kingOrdering.pg` q2 and
  `ordering/sloanOrdering.pg` q4 are skipped.** makeConnected's and topologicalSort's answers depend
  on the edge order (upstream's UNION, and a sample table read in another order); the other three
  read tables or rows that earlier, result-less blocks create. `test/sql/components.test`,
  `coloring.test` and `ordering.test` cover the same inputs with this build's answers and their
  validity. The three bandwidth orderings' pages are asserted through the ordering invariant only.
- **`circuits/hawickCircuits.pg`, `circuits/hawickUniqueCircuits.pg`, `planar/makeBiconnectedPlanar.pg`,
  `max_flow/maxWeightedMatch.pg` and `dominator/lengauerTarjanDominatorTree.pg` produce no generated
  test file**, and several blocks of `lineGraph/*.pg`, `metrics/bandwidth.pg`,
  `metrics/degree.pg`, `planar/isPlanar.pg` and `planar/planarFaces.pg` are skipped (see `test/pgrouting_skip.json`).
  The transcripts of the first five come from the sample table's physical order,
  which this build does not reproduce; the others read tables that earlier, result-less blocks
  create, need PostGIS, or have no ORDER BY. `test/sql/hawick_circuits.test`,
  `hawick_unique_circuits.test`, `make_biconnected_planar.test`, `max_weighted_match.test`,
  `planar_faces.test`, `dominator_tree.test`, `line_graph.test`, `scalar_functions.test` and `degree.test` cover the
  same inputs with this build's answers and their order-free facts.
- **No test crosses a 2048-row output chunk for `pgr_chinesePostman`.** A tour that long recurses
  more than two thousand frames deep, which a macOS worker thread under ASan, or a Wasm build, may
  not hold (see the stack entry above); its rows are `PATH` rows, whose chunk continuity
  `test/sql/dijkstra_long_input.test` already covers.
- **`max_flow/edgeDisjointPaths.pg` q4, q51, q6, `max_flow/maxCardinalityMatch.pg` q2 and
  `chinese/chinesePostman.pg` q1 are skipped** (see `test/pgrouting_skip.json`): their answers
  depend on the edge order (the matching's also on the C++ standard library) and upstream's
  transcripts were made from another one. `test/sql/edge_disjoint_paths.test`,
  `max_cardinality_match.test` and `chinese_postman.test` assert their order-free facts.
- **The contraction documentation pages are asserted through invariants only** (see
  `test/pgrouting_ties.json`), and their `cg*` blocks that read what earlier blocks create are
  skipped (`test/pgrouting_skip.json`). `test/sql/contraction.test` checks what those blocks show:
  that the contracted graph keeps the distances between the vertices left.
- **No test runs `pgr_contractionHierarchies` on a road network.** Thousands of segments take
  seconds to minutes; the 2049-vertex path in `test/sql/contraction_hierarchies.test` crosses the
  output chunk instead.

## Open decision

- **`ListOfRows` and `ORDER BY`: performance against run-to-run reproducibility.** `ListOfRows` in
  `src/functions/spec_functions.cpp` emits `(SELECT list(_pgr_row) FROM (<sql>)
  _pgr_row)`. DuckDB's `list()` does not preserve scan order once the scan runs on several threads,
  and Boost breaks an equal-cost predecessor tie by adjacency-list insertion order, so on a large
  enough edge set the same query on the same data can return different — equally optimal — routes
  between runs. Adding `ORDER BY _pgr_row` would buy reproducibility at the price of a sort over
  the whole edge set on every query, and DuckDB struct ordering does not cover every child type, so
  it would need verification of its own. It may belong behind a setting rather than as a default.
  Not decided. The `pgr_withPoints` derived inputs (edges of points, edges without points) share the
  property: they are built by a join and an anti-join whose output order DuckDB does not
  guarantee either.

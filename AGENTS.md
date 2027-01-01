# AGENTS.md

Guidance for coding agents (and humans) working on this repository.

## Overview

`pgr_duck` is a DuckDB extension (`LOAD pgr_duck`) that exposes pgRouting's graph
algorithms with pgRouting's own SQL API, function names included (`pgr_dijkstra`,
`pgr_bdDijkstra`). pgRouting's C++ code (`third_party/pgrouting`, a submodule pinned to a release
tag) is compiled **unmodified** and statically linked; only its PostgreSQL-specific layers are
replaced. License: GPL-2.0-or-later.

Current state: the extension registers `pgr_dijkstra`, `pgr_dijkstraCost`, `pgr_dijkstraCostMatrix`,
`pgr_dijkstraNear`, `pgr_dijkstraNearCost`, `pgr_dijkstraVia`, `pgr_withPoints`,
`pgr_withPointsCost`, `pgr_withPointsCostMatrix`, `pgr_withPointsVia`, `pgr_bdDijkstra`,
`pgr_bdDijkstraCost`, `pgr_bdDijkstraCostMatrix`, `pgr_aStar`, `pgr_aStarCost`,
`pgr_aStarCostMatrix`, `pgr_bdAstar`, `pgr_bdAstarCost`, `pgr_bdAstarCostMatrix`, `pgr_bellmanFord`,
`pgr_edwardMoore`, `pgr_dagShortestPath`, `pgr_binaryBreadthFirstSearch`, `pgr_drivingDistance`,
`pgr_withPointsDD`, `pgr_ksp`, `pgr_withPointsKSP`, `pgr_turnRestrictedPath`, `pgr_trsp`,
`pgr_trsp_withPoints`, `pgr_trspVia`, `pgr_trspVia_withPoints`, `pgr_TSP`, `pgr_TSPeuclidean`,
`pgr_kruskal`, `pgr_kruskalBFS`, `pgr_kruskalDFS`, `pgr_kruskalDD`, `pgr_prim`, `pgr_primBFS`,
`pgr_primDFS`, `pgr_primDD`, `pgr_breadthFirstSearch`, `pgr_depthFirstSearch`,
`pgr_connectedComponents`, `pgr_strongComponents`, `pgr_biconnectedComponents`,
`pgr_articulationPoints`, `pgr_bridges`, `pgr_makeConnected`, `pgr_sequentialVertexColoring`,
`pgr_bipartite`, `pgr_edgeColoring`, `pgr_cuthillMckeeOrdering`, `pgr_kingOrdering`,
`pgr_sloanOrdering`, `pgr_topologicalSort`, `pgr_johnson`, `pgr_floydWarshall`,
`pgr_betweennessCentrality`, `pgr_bandwidth`, `pgr_coreNumbers`, `pgr_isPlanar`,
`pgr_makeBiconnectedPlanar`, `pgr_planarFaces`, `pgr_lineGraph`, `pgr_lineGraphFull`,
`pgr_transitiveClosure`, `pgr_lengauerTarjanDominatorTree`, `pgr_hawickCircuits`,
`pgr_hawickUniqueCircuits`, `pgr_stoerWagner`, `pgr_maxFlow`, `pgr_pushRelabel`,
`pgr_boykovKolmogorov`, `pgr_edmondsKarp`, `pgr_maxFlowMinCost`, `pgr_maxFlowMinCost_Cost`,
`pgr_edgeDisjointPaths`, `pgr_maxCardinalityMatch`, `pgr_maxWeightedMatch`, `pgr_chinesePostman`,
`pgr_chinesePostmanCost`, `pgr_contraction`, `pgr_contractionDeadEnd`, `pgr_contractionLinear`,
`pgr_contractionHierarchies`, `pgr_extractVertices`, `pgr_findCloseEdges` and `pgr_degree` —
pgRouting's two hundred and forty corresponding signatures, each registered once per number of its
defaulted parameters passed positionally — and `pgr_version()`. Most of them run on one of
pgRouting's unified drivers, each serving several functions and told apart by upstream's `enum
Which` (`c_common/enums.h`): `do_shortestPath`, `do_shortestPathWithPoints`, `do_astar`,
`do_spanningTree`, `do_maxFlow`, `do_coloring`, `do_ordering`, `do_allpairs` and `do_metrics`. The
rest still have a per-family `pgr_do_*` driver of their own. All are called through one adapter on
the pg_compat side, where a `DriverKind` names the algorithm whichever driver serves it. With points
given, DuckDB also materializes the two edge queries upstream derives from the edge and points SQL.
The two A* families also read each edge's end-point coordinates (`x1`, `y1`, `x2`, `y2`), and
`pgr_withPointsDD` reads the same two derived edge queries as `pgr_withPoints`. So do
`pgr_withPointsKSP`, `pgr_withPointsVia`, `pgr_trsp_withPoints` and `pgr_trspVia_withPoints`. The
K-shortest-path families (`pgr_ksp`, `pgr_withPointsKSP`) number their paths with a `path_id` that
runs across the whole answer, and the Via families (`pgr_dijkstraVia`, `pgr_withPointsVia`) add
`route_agg_cost`, the cost along the whole route. The turn-restriction families (`pgr_trsp`,
`pgr_trsp_withPoints`, `pgr_trspVia`, `pgr_trspVia_withPoints`, `pgr_turnRestrictedPath`) also read
a restrictions query (`cost`, and `path` as a list of any integer type); they return the path, route
and K-shortest-path rows of the families above. The two TSP functions read no edge query: `pgr_TSP`
reads a cost-matrix query (`start_vid`, `end_vid`, `agg_cost`) and `pgr_TSPeuclidean` a coordinates
query (`id`, `x`, `y`); both return a tour (`seq, node, cost, agg_cost`). The root-based families
(driving distance, breadth- and depth-first search) take a `roots` list and return tree rows (`seq,
depth, start_vid, pred, node, edge, cost, agg_cost`); the spanning-tree families do too, except
`pgr_kruskal` and `pgr_prim` themselves, which take no roots and return a plain edge list (`edge,
cost`) instead. `pgr_connectedComponents` goes through the same adapter and exec function
(`_pgr_exec`), which returns its vertex/component pairs instead of path rows. So do the other
graph-analysis functions (components, coloring, ordering, all pairs, betweenness centrality): their
drivers fill three generic result shapes named after the upstream structs' fields (`IDS`,
`ID_VALUE`, `TRIPLES`), and each public overload renames the columns it returns with a fixed select
list (`Projection::COLUMNS`, `src/functions/function_spec.hpp`), as upstream's SQL wrapper selects
from its internal function. Upstream crashes, or undefined behaviour, on degenerate graphs are
answered with no rows by the adapter instead (`src/pg_compat/src/drivers_graph.cpp`,
`drivers_unified.cpp`). The structural functions (line graphs, transitive closure, dominator tree,
circuits, minimum cut, planarity) are called from `src/pg_compat/src/drivers_analysis.cpp` and
return their C entries' own columns; `pgr_transitiveClosure`'s rows own a `BIGINT[]` each. The
circuit rows are numbered by this extension (`path_id`, `depth`, `pred`), and a start vertex of 0
means no start vertex. `pgr_bandwidth` and `pgr_isPlanar` return one value: a one-row table
function, and a scalar macro of the same name over it (a spec row's `scalar_column`). The flow
functions are called from `src/pg_compat/src/drivers_flow.cpp`: max flow and minimum-cost flow fill
a `FLOW` shape (`Flow_t`), edge-disjoint paths reuse `KSP`, matching `IDS` and the Chinese Postman
`PATH`; `pgr_maxFlow`, `pgr_maxFlowMinCost_Cost` and `pgr_chinesePostmanCost` return one value like
`pgr_bandwidth`. The adapter answers a Chinese Postman start vertex that upstream crashes on with no
rows. The contraction functions are called from `src/pg_compat/src/drivers_contraction.cpp` and fill
two shapes whose rows own a `BIGINT[]` each (`CONTRACTED`, and `CONTRACTION_HIERARCHIES` with
`metric` and `vertex_order`); their defaulted `methods` and `forbidden` arrays travel in the input
row's id-list slots (a list-typed `OptionalParam`), and `pgr_contractionDeadEnd` /
`pgr_contractionLinear` fix `methods`. `pgr_extractVertices`, `pgr_findCloseEdges` and `pgr_degree`,
which upstream writes in PL/pgSQL, are reimplemented as bind_replace functions. Each binds the
caller's edge query, picks one of upstream's modes, and rewrites the call into a fixed DuckDB query
(`src/functions/sql_template.cpp`). The geometry work of the first two calls duckdb-spatial's `ST_*`
functions at run time. Every public function carries a catalog description and an example
(`duckdb_functions().description` / `.examples`), registered from `src/functions/function_docs.cpp`.

## Layout

- `duckdb/` — DuckDB submodule: the latest v2.0 release tag.
- `extension-ci-tools/` — DuckDB's extension build/CI tooling (submodule).
- `third_party/pgrouting/` — pgRouting submodule, pinned to a release tag.
- `cmake/pgrouting_sources.cmake` — explicit list of compiled upstream files; also reads the
  pgRouting version from upstream's `CMakeLists.txt`.
- `cmake/extension_version.cmake` — the version a tagged build reports, passed to DuckDB from
  `extension_config.cmake` because DuckDB v1.5's own derivation never matched a tag; DuckDB
  v2.0 derives the same version itself, and the file stays until a tagged v2.0 build confirms it.
- `src/pgr_duck_extension.cpp` — extension entry point (`LoadInternal`).
- `src/pg_compat/` — PostgreSQL stub headers and the replaced upstream definitions. Compiled
  only into pg_compat and pgRouting translation units: the stub `postgres.h` defines `ERROR` as
  a macro and DuckDB has an enumerator of that name, so the two must never meet in one
  translation unit. `src/include/pgrouting/input_access.hpp` is the seam between the two worlds
  and includes neither. `src/pg_compat/src/family_drivers.cpp` and the `drivers_*.cpp` files it
  dispatches to are the translation units that call pgRouting's drivers, some of whose headers
  include `postgres.h`; the DuckDB side reaches them through
  `src/include/pgrouting/family_drivers.hpp`, which, like `driver_request.hpp` and
  `driver_kind.hpp`, includes neither world.
- `src/exec/` — the internal in-out table function `_pgr_exec` (`exec_function.cpp`) and its three
  declarations: the input-row slots (`input_slots.cpp`), the request's named parameters
  (`request_params.cpp`) and the columns and emitter of each result shape (`result_emitters.cpp`);
  the input registry, driver invocation (`exec_common.cpp`), and the copy of upstream's withPoints
  derived-query key template (`withpoints_keys.cpp`).
- `src/functions/` — the declarative overload tables, one per upstream `sql/` directory
  (`*_specs.cpp`, declared in `function_spec.hpp`), the catalog descriptions and examples
  (`function_docs.cpp`), the public function registration (`spec_functions.cpp`), the three
  PL/pgSQL reimplementations (`extract_vertices.cpp`, `find_close_edges.cpp`, `degree.cpp`) and
  their shared template machinery (`sql_template.cpp`).
- `test/sql/` — sqllogictests. `test/sql/pgrouting/<category>/<name>.test` is generated from
  upstream's documentation queries and is never hand-edited.
- `test/data/sampledata/` — CSV fixtures rebuilt from upstream's committed sample data.
- `test/configs/skip_spatial.json` — unittest config that skips every test tagged `spatial`.
- `test/data/workshop-hiroshima/` — the pgRouting workshop's OpenStreetMap road network as
  Parquet (ODbL; see its `NOTICE.md`), rebuilt by `scripts/export_workshop_hiroshima.sh`
  (one-off, Docker).
- `test/pgrouting_skip.json`, `test/pgrouting_ties.json`, `test/pgrouting_not_ported.json` — the
  three control files the test tooling reads; see *Test tooling* for who owns each.
- `scripts/` — the Python test and release tooling and its `unittest` suite under
  `scripts/tests/`.
- `scripts/git-hooks/` — optional local commit guards (`make install-hooks`).
- `test/w2/` — W2, the browser smoke test of the Wasm build: a Node project of its own (pinned
  `@duckdb/duckdb-wasm`, Playwright, esbuild) with a standard-library static server.
- `site/` — the Playground published on GitHub Pages: an MIT-licensed Vanilla TypeScript + Vite
  project (Node 24, Biome, `node --test`) that runs the extension in DuckDB-Wasm and draws results
  with MapLibre. Each dataset is a folder `site/datasets/<id>/` (`sampledata`,
  `workshop-hiroshima`, `overture`) with a `dataset.json` (data files, table SQL, map mode) and a
  `presets.json`; in the browser each dataset lives in its own attached catalog. `overture` has no
  files or tables: its presets read Overture Maps' data from Overture's servers
  (`"network": true`), its map draws the tables they create (`dependsOn`, opening on `view` until
  then), and its map buttons (`inputs`) only rewrite the presets' `SET VARIABLE` lines.
  A network dataset loads httpfs (DuckDB-Wasm's own reads take a compressed STAC response's size
  as one byte: [duckdb/duckdb-wasm#2341](https://github.com/duckdb/duckdb-wasm/issues/2341)), and
  its DuckDB-Wasm build URI-encodes the `If-Match` header of every range read after the first, so
  S3 rejects them ([duckdb/duckdb-wasm#2306](https://github.com/duckdb/duckdb-wasm/issues/2306));
  `site/public/service-worker.js` decodes that header until a pinned DuckDB-Wasm has the fix, and
  is then replaced by a self-unregistering worker at the same URL, since installed workers persist.
  `npm run collect` copies those files, the data from `test/data/<id>/` and every published
  Release's Wasm builds into `site/public/` before a dev server or build.
  `scripts/tests/test_site_presets.py` runs every preset natively, in order and twice; a
  `"network": true` dataset only with `PGROUTING_NETWORK_TESTS=1` (a release step), though its
  presets after the network steps also run in Checks against made-up segments. Every
  `pgrouting_name`-tagged function needs at least one preset; the same file fails when one has
  none.
- `docs/images/` — the logo: README headers for light and dark mode (lettering outlined from the
  Outfit font, since GitHub loads no web fonts in an SVG) and the square icon. The elephant's inner
  lines are drawn in the background colour, so change both together. `site/public/favicon.svg` is
  the simplified version for small sizes. `social-preview.png` is the repository's social preview
  image: GitHub does not read it from here, so after changing it upload it by hand under Settings →
  General → Social preview.
- `docs/FUNCTIONS.md`, `docs/DIFFERENCES.md`, `docs/WASM.md`, `docs/LEGACY_RELEASES.md` — the user
  documentation. `README.md` stays a short entry page that links to them; the last one covers
  installing from a GitHub Release, which is deprecated in favour of the community repository.
- `docs/RELEASE.md` — how a release is cut; `docs/UPSTREAM_SYNC.md` — how pgRouting is bumped.

## Build and test

Prerequisites: CMake, Ninja, a C++17 compiler, Python 3.9 or newer, vcpkg (for Boost), and for
Wasm: Emscripten 6.0.9 (the version extension-ci-tools builds the distributed Wasm extensions
with, which the Wasm test workflow pins too: an extension is a side module and must match
DuckDB-Wasm's Emscripten) and Node 24 (the version CI pins for the Wasm test workflow; Node
22.22.0 is also known to run both Wasm unittest variants locally).

```bash
git submodule update --init --recursive
export VCPKG_TOOLCHAIN_PATH=<vcpkg>/scripts/buildsystems/vcpkg.cmake
GEN=ninja make debug           # or: make release / make relassert
make test_debug                # all sqllogictests
build/debug/test/unittest test/sql/pgr_duck.test   # a single test file
```

Wasm (requires `source <emsdk>/emsdk_env.sh`, and `VCPKG_TOOLCHAIN_PATH` exported as above):

```bash
GEN=ninja VCPKG_TARGET_TRIPLET=wasm32-emscripten make wasm_eh   # loadable extension
GEN=ninja make wasm_unittest W1_VARIANT=wasm_eh   # unittest compiled to Wasm (also wasm_threads)
make test_wasm_unittest W1_VARIANT=wasm_eh        # run test/* under Node
```

Do not pass `DUCKDB_PLATFORM=` to the Wasm targets: the inherited
`extension-ci-tools/makefiles/duckdb_extension.Makefile` appends its own
`-DDUCKDB_EXPLICIT_PLATFORM=<variant>` later on the same cmake command line, which wins.

sqllogictest `query` directives accept only the column-type characters `T` (text), `I` (integer)
and `R` (floating point). There is no `B` for boolean, so a boolean column is declared `T` and
asserted against `true` / `false`.

Tests that need duckdb-spatial start with `tags spatial` and run `INSTALL spatial;` and
`LOAD spatial;` as statements (network): spatial is not autoloadable, and `require spatial` only
finds statically linked extensions. `--test-config test/configs/skip_spatial.json` skips them; the
Wasm unittest always passes it.

## Release lines and releases

`main` is the only active line. It is built against the current DuckDB v2.0 release (DuckDB's
`v2.0-cyanoptera` patch line) and is what users install; every change lands there. The
`v1.5-variegata` branch holds the final DuckDB v1.5 state (`v0.4.1` plus its Wasm-pin docs) and is
frozen: it takes no commit other than a v1.5 fix. A branch push to it starts no workflow, but a
`v*` tag pushed on it still runs its distribution pipeline, which drafts a Release, and a pull
request into it runs that branch's own Checks, Wasm Tests and distribution workflows (and Pages,
for the paths its `Pages.yml` lists), all built against DuckDB v1.5. That branch's own `AGENTS.md`
and workflow comments predate the freeze and still describe it as `main`; this file governs it, and
the first fix pull request into the branch also corrects them. Should a fix ever be
needed, it lands on that branch by pull request and is then merged forward into `main` by a second
pull request, whose checks run the v2.0 jobs, the way duckdb-spatial carries a fix from an older
line to a newer one. `v1.5-variegata` is an ancestor of `main`, so the merge brings only the fix's
commits, but nothing adapts them to v2.0: a change to lines `main` has not touched since the freeze
applies without a conflict, so the merger reviews the whole merge diff, not only its conflicts, and
adapts or drops anything v1.5-specific (a v1.5-only API, v1.5 wording, a v1.5 pin) in the merge
commit. A conflict (in the DuckDB pins, or in the workflows and docs rewritten on `main` for v2.0)
is resolved by keeping `main`'s side and re-applying the fix there in v2.0 terms. Whether such a fix
also gets a v1.5 Release is decided then; `docs/RELEASE.md` says how to cut one. A second line is
opened only when DuckDB opens its next one and an API break forces it; no `#if` compatibility macros
go into the code.

Releases are tags on `main`, apart from such a v1.5 fix Release, or on a branch `main` then
fast-forwards to, when a Wasm pin move cannot land apart from build changes; see
`docs/RELEASE.md`. A pushed `v*` tag runs the distribution pipeline, and its `Draft GitHub
Release` job turns that run's seven artifacts into a draft Release: `scripts/release_assets.py`
names them
`pgr_duck.<duckdb version>.<platform>.duckdb_extension.gz` / `…<variant>.duckdb_extension.wasm`,
refuses a build whose reported version is not the tag, and writes `SHA256SUMS` and the notes. A
person publishes the draft. W2 (`test/w2/`, run through `W2.yml`) checks the Wasm build in a real
browser before and after tagging. The whole procedure is `docs/RELEASE.md`.

W2 locally (downloads Playwright's Chromium once):

```bash
cd test/w2 && npm ci && npx playwright install chromium
gh run download <run id> -p 'pgr_duck-*-extension-wasm_*' -D /tmp/w2-download
node prepare-extension.mjs /tmp/w2-download /tmp/w2-ext
W2_MODE=artifact W2_EXTENSION_DIR=/tmp/w2-ext npm test                     # base bundle (wasm_eh)
W2_MODE=artifact W2_EXTENSION_DIR=/tmp/w2-ext W2_BUNDLE=threads npm test   # threads (wasm_threads)
```

## Test tooling

`scripts/` holds three Python test tools and one release tool over two shared modules, plus
their `unittest` suite. The test tools read upstream's committed fixtures and drive the built
`duckdb` binary; none of them needs PostgreSQL, and none of them ever writes under
`third_party/pgrouting`.

- `scripts/pgparse.py` — upstream's two fixture formats only: the `/* -- <name> */` blocks of a
  `.pg` file, and the psql aligned-output tables, notices and errors of a `.result` file.
- `scripts/duckdbcli.py` — runs SQL through `build/release/duckdb` and returns typed rows. That
  binary already has the extension statically linked, so nothing is `LOAD`ed and no Python DuckDB
  package is involved; a pip-installed driver would exercise a different build than the one CI
  ships.
- `scripts/export_sampledata.py` — rebuilds `test/data/sampledata/*.csv` from upstream's
  `tools/testers/sampledata.pg` and `docqueries/src/sampledata.result`. `--check` fails when the
  committed fixtures no longer match what those upstream files say.
- `scripts/gen_docqueries_tests.py` — turns upstream's documentation queries into
  `test/sql/pgrouting/<category>/<name>.test`, executing every query so it can tell an equal-cost
  tie from a defect. `--check` regenerates and fails on any difference. Pages of a function tagged
  `pgrouting_requires = spatial` are generated with `tags spatial` and run with spatial loaded,
  unless `PGROUTING_NO_SPATIAL=1` (set by hand where spatial cannot be installed; no workflow
  sets it), which keeps them unchecked. Upstream's WKT cells are respelled as duckdb-spatial
  writes them (`POINT (1 2)`) and its integer-array cells as DuckDB lists (`[4, 7]`). A
  driving-distance tie is asserted as each
  root's reached vertices and their costs, since which predecessor reached one is not guaranteed. A
  `pgr_kruskal*`/`pgr_prim*` block is always asserted through a spanning-forest invariant instead of
  upstream's exact rows, because which minimum spanning forest `pgr_kruskal*` builds among
  equal-cost edges depends on the C++ standard library's `std::priority_queue` order (libstdc++ vs.
  libc++); `pgr_prim*` uses Boost's own heap instead, but its blocks are asserted the same way for
  uniformity. A `pgr_cuthillMckeeOrdering`/`pgr_kingOrdering`/`pgr_sloanOrdering` block is likewise
  always asserted through an ordering invariant (row count, distinct vertices, first and last
  `seq`), because Boost breaks their ties among equal-degree vertices with `std::sort`,
  `std::make_heap` or `std::priority_queue`. A
  `pgr_ksp`/`pgr_withPointsKSP`/`pgr_turnRestrictedPath` block never takes the equal-cost route-tie
  verdict, because which K of several equal-cost paths Yen's algorithm returns depends on its
  exploration order and the route invariant cannot see that choice; such a block that differs from
  upstream stays a failure for a human to decide. So does a `pgr_edgeDisjointPaths` block. A
  `pgr_pushRelabel`/`pgr_boykovKolmogorov`/`pgr_edmondsKarp`/`pgr_maxFlowMinCost` block whose rows
  differ is asserted through its flow's value (the net flow leaving the sources) and, for a
  minimum-cost flow, its total cost, when both equal upstream's: which edges carry a maximum flow
  depends on the edge order. A `pgr_contraction`/
  `pgr_contractionDeadEnd`/`pgr_contractionLinear` block is always asserted without shortcut ids and
  directions (each vertex's absorbed vertices and each shortcut's ends, cost and bypassed vertices),
  and a `pgr_contractionHierarchies` block through its structure only (the ranked vertices, a
  `vertex_order` permutation, well-formed shortcut rows): the contraction functions number vertices in
  the order the edges are read. No TSP block takes a tie verdict either (its rows
  carry no endpoints to compare); one whose tour depends on the row order is skip-listed by a human.
- `scripts/check_signatures.py` — compares upstream's `sql/sigs/pgrouting--<ver>.sig` against
  `duckdb_functions()` through the `pgrouting_name` tag, never by raw row count: one upstream
  signature is intentionally registered as several DuckDB variants, one per number of its
  defaulted parameters passed positionally. A scalar macro (`function_type = 'macro'`) is a second
  way to call a signature, not a variant, and is not counted.
- `scripts/release_assets.py` — turns one distribution run's artifacts into GitHub Release assets
  (see *Release lines and releases*); run by the release job, not by hand.
- `scripts/export_workshop_hiroshima.sh` — rebuilds `test/data/workshop-hiroshima/*.parquet` with
  Docker and osm2pgrouting. It is a data tool, not test tooling: the no-PostgreSQL rule does not
  cover it, and no test or CI job runs it.

The generators execute queries against the release binary, so build it first:

```bash
GEN=ninja make release && python3 scripts/gen_docqueries_tests.py
GEN=ninja make release && python3 scripts/export_sampledata.py
python3 -m unittest discover -s scripts/tests
```

Three JSON control files live under `test/`:

| file | owner | content |
|---|---|---|
| `test/pgrouting_skip.json` | human | documentation blocks skipped entirely, each with a reason |
| `test/pgrouting_ties.json` | the generator | blocks downgraded to tie-insensitive assertions, each with the observed difference — a spanning-forest, vertex-ordering or contraction entry has none, since it never depended on this build's answer; never hand-edited, regenerate instead |
| `test/pgrouting_not_ported.json` | human | upstream functions deliberately not ported, each with a reason |

CI has five workflows. `MainDistributionPipeline.yml` builds every DuckDB platform through
DuckDB's reusable extension workflow, and for a pushed `v*` tag drafts the GitHub Release.
`W2.yml` runs only by hand (`workflow_dispatch`), at release time. `WasmTests.yml` builds DuckDB's
`unittest` for both Wasm variants and runs the sqllogictests under Node. `Checks.yml` builds
release on linux_amd64 and runs the two generators in `--check` mode, the tooling's unit tests,
the signature comparison and `test/sql/collisions.test`; a `--check` failure means the committed
artifact is stale, an equal-cost tie has flipped, or something regressed, and all three want a
human. `Pages.yml` checks, tests and builds the Playground (`site/`) on pull requests, and
deploys it to GitHub Pages from `main` — on pushes and by hand after a Release is published.

## Architecture rules

- Never modify files under `third_party/pgrouting`. PostgreSQL-dependent upstream code is replaced
  only by include-order shadowing (a compatibility include directory placed before pgRouting's
  `include/`) or by link-time substitution (the replaced `.cpp` is not compiled; the extension
  defines the same symbols).
- Add upstream files to `cmake/pgrouting_sources.cmake` one by one; no globbing.
- Emscripten builds must keep C++ exception catching enabled: pgRouting's algorithms throw and
  catch internally.
- Upstream is written for GCC and Clang, and MSVC compiles it here for the first time. Where an
  upstream header uses a compiler extension MSVC lacks, supply the equivalent spelling as a
  compile definition from `CMakeLists.txt` rather than editing the header: `__PRETTY_FUNCTION__`
  is mapped to `__FUNCSIG__` that way, matching what upstream itself does for the same identifier
  in the headers where it did guard it.
- `src/pg_compat/include` must precede `third_party/pgrouting/include` on the include path; that
  ordering is what replaces upstream's PostgreSQL-dependent headers.
- PostgreSQL allows a parameter with a default to be passed positionally or by name; DuckDB never
  matches a named parameter positionally. An upstream signature with k defaulted parameters is
  therefore registered k + 1 times, passing the first 0..k of them positionally, and every
  variant accepts all k by name. The defaulted parameters are data (`OptionalParam` in
  `src/functions/function_spec.hpp`), in upstream's declaration order. A defaulted array
  (`INTEGER_LIST`, `BIGINT_LIST`) names an id-list slot of the input row instead of a request
  parameter.
- A pgRouting family is added as data: its upstream source files in
  `cmake/pgrouting_sources.cmake`, a `DRIVERS` row (`src/include/pgrouting/driver_kind.hpp`), a case
  in one `src/pg_compat/src/drivers_*.cpp` that calls its driver (for a unified driver, with the
  `Which` value and the constants its C entry and `*_process.cpp` file pass; a parameter check made in
  the process file becomes a `RequestCheck`), any new request field with its row in
  `src/exec/request_params.cpp`, and a `*_specs.cpp` table listed in `spec_functions.cpp`. A new
  `*_specs.cpp` file (and any new `drivers_*.cpp` file) also needs its own
  `DUCKDB_PGROUTING_SOURCES` entry in `CMakeLists.txt` and an `extern` declaration in
  `src/functions/function_spec.hpp`. A new
  upstream result struct adds a `ResultShape` value with its columns and emitter
  (`src/exec/result_emitters.cpp`) and, when its rows own arrays, a case in `DriverResult`'s
  release. A struct that already has a generic shape (`IDS` for `int64_t`, `ID_VALUE` for `II_t_rt`,
  `TRIPLES` for `IID_t_rt`) needs none: its spec rows select and rename that shape's columns with
  `ColumnsFlags`. An upstream function that returns one value sets its spec row's
  `scalar_column`, and is then also registered as a same-name scalar macro, one per argument count
  (DuckDB tells macros apart by count only, and the table function the macro calls picks the
  overload by type); its column list must select exactly that column, and its rows of one argument
  count must agree on their parameter names. Every public function the family adds also needs its row in
  `src/functions/function_docs.cpp`; registration throws without it. A new kind of input query adds
  a `KIND_*` constant (`input_access.hpp`), its `InputKind` specialization
  (`src/pg_compat/include/cpp_common/get_data.hpp`), an `INPUT_SLOTS` row
  (`src/exec/input_slots.cpp`), and its `*_sql` row in `REQUEST_PARAMETERS`
  (`src/exec/request_params.cpp`). A public function that takes it also needs an `ArgKind` value
  (`src/functions/function_spec.hpp`), with its `TypeOf` case and its case in `SpecBindReplace`
  that emits the input-row column (`src/functions/spec_functions.cpp`).
- The order in which an input query's rows reach pgRouting is not guaranteed stable: DuckDB's
  `list()` does not preserve scan order once the scan runs on several threads, and `ORDER BY` in
  the caller's own SQL does not change that. Boost breaks an equal-cost predecessor tie by
  adjacency-list insertion order and pgRouting inserts edges in fetch order, so on a large enough
  edge set the same query on the same data may return different equal-cost routes between runs.
  Every answer is still cost-optimal, and PostgreSQL's unordered scans give pgRouting the same
  property.
- Every public function has a row in `src/functions/function_docs.cpp`: a one-line description
  and one example, written in this project's own words (pgRouting's documentation is CC-BY-SA
  and is never copied). Registration throws when a row is missing, `test/sql/descriptions.test`
  asserts every `pgrouting_name`-tagged function has both, and
  `scripts/tests/test_catalog_examples.py` runs every example on the sample graph.
- Geometry comes from duckdb-spatial at run time only: never built, linked or vendored. spatial is
  not autoloadable, so a function that needs it calls `RequireSpatial`
  (`src/functions/sql_template.cpp`), which names `INSTALL spatial; LOAD spatial` when it is
  missing; with `autoload_known_extensions` on it loads spatial itself, and with
  `autoinstall_known_extensions` also on (the release-build default) it installs it first. Geometry
  data for the Playground is stored as WKB in a BLOB column, not GeoParquet, which DuckDB-Wasm
  cannot read yet.
- `pgr_extractVertices`, `pgr_findCloseEdges` and `pgr_degree` are translations of upstream's
  PL/pgSQL (`sql/utilities/*.sql`, `sql/metrics/degree.sql`), not calls into it;
  `docs/UPSTREAM_SYNC.md` has them re-diffed at every bump.

## Conventions

1. English only for everything committed or published: code, comments, Markdown, commit messages,
   Issues, PRs.
2. Committed content must be self-contained: never reference local, untracked planning documents
   (their paths or section numbers). State the rationale inline.
3. Upstream pgRouting files are never modified.
4. Commit messages: one-line conventional commits, imperative mood, under 72 characters, no
   trailing period.
5. The default branch is `main`.
6. Every new source file carries an SPDX header (`# SPDX-License-Identifier: GPL-2.0-or-later`
   for the `#`-comment class, `// SPDX-…` in JavaScript, `<!-- SPDX-… -->` in HTML). Deliberate
   exemptions: `vcpkg.json` and `test/w2/package.json` / `package-lock.json` (JSON has no comment
   syntax; `package.json` states the licence in its `license` field), the CSV test fixtures under
   `test/data/` (CSV has no comment syntax either, and a `#` line would be read as data), the
   Parquet data files under `test/data/` and `docs/images/social-preview.png` (binary),
   `test/data/workshop-hiroshima/NOTICE.md`
   (Markdown) and `test/configs/skip_spatial.json` (JSON), the Markdown documentation
   (`README.md`, `AGENTS.md`, `CLAUDE.md`, `docs/*.md`) and `LICENSE`, and
   `.gitignore` / `.gitmodules` (git metadata, not source).
   Under `site/` the identifier is `MIT` instead (`site/LICENSE`), in the same comment forms plus
   `/* … */` in CSS; `site/package.json`, `site/package-lock.json`, `site/tsconfig.json`,
   `site/.nvmrc`, `site/NOTICE.md` and the JSON files under `site/datasets/` are exempt like their
   counterparts above; `site/datasets/workshop-hiroshima/presets.json` is CC BY-SA 3.0, not MIT,
   and says so in its `license` field; `site/datasets/overture/presets.json` is MIT but adapted
   from Crunchy Data's MIT-licensed example code, whose notice `site/NOTICE.md` carries. In a
   sqllogictest the header goes *after* the `# name:` / `# description:` / `# group:` block,
   which is parsed positionally.
7. The `pgrouting_name` function tag marks every function that corresponds to an upstream
   pgRouting function and holds that function's upstream name, which is also its public name.
   The tooling reads the set of implemented functions back from `duckdb_functions()` through
   that tag and nowhere else; never keep a second list of them in a script.
   `pgrouting_requires = spatial` marks a function whose queries need duckdb-spatial; the tooling
   reads it the same way. The `ext` tag holds this extension's own name, `pgr_duck`
   (`PGR_DUCK_EXTENSION_NAME`, `src/include/pgrouting/extension_name.hpp`). The extension was
   named `pgrouting` until `v0.5.1`. Names that refer to upstream pgRouting keep that spelling:
   these two tags, `third_party/pgrouting`, `cmake/pgrouting_sources.cmake`, the `PGROUTING_*`
   CMake variables, `test/sql/pgrouting/` and `test/pgrouting_*.json`. Internal names that no
   user sees (`src/include/pgrouting/`, the `duckdb_pgrouting` namespace) were kept as they were.
8. The Python tooling under `scripts/` uses the standard library only. No `pip install` step exists
   in CI or in the developer prerequisites, and its tests use `unittest`, not `pytest`. A
   dependency that would need one is a reason to change the approach, not to add the dependency.
   `test/w2/` is outside this rule: it is a browser test and needs a pinned DuckDB-Wasm, Playwright
   and a bundler. Its own server and helpers still use Node's standard library only, and every
   package it has is pinned to an exact version.
   `site/` is outside it too: the Playground is a Vite + TypeScript project whose packages are
   pinned to exact versions, and its unit tests run with `node --test`.

`make install-hooks` installs commit-msg/pre-commit hooks that reject messages, paths or added
lines matching the extended regular expressions listed in the untracked file
`.git/info/forbidden-patterns`.

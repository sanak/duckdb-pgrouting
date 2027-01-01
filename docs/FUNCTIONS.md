# Functions

`pgr_duck` has ninety pgRouting functions, which cover two hundred and forty of pgRouting 4.1's
signatures, plus `pgr_version()`. Names, parameters and result columns are pgRouting's, so the
[pgRouting documentation](https://docs.pgrouting.org/4.1/en/) describes each one. What differs in
DuckDB is in [Differences from pgRouting](DIFFERENCES.md).

| Family | Functions |
|---|---|
| Dijkstra | `pgr_dijkstra`, `pgr_dijkstraCost`, `pgr_dijkstraCostMatrix`, `pgr_dijkstraNear`, `pgr_dijkstraNearCost` |
| With points | `pgr_withPoints`, `pgr_withPointsCost`, `pgr_withPointsCostMatrix` |
| Bidirectional Dijkstra | `pgr_bdDijkstra`, `pgr_bdDijkstraCost`, `pgr_bdDijkstraCostMatrix` |
| A* | `pgr_aStar`, `pgr_aStarCost`, `pgr_aStarCostMatrix`, `pgr_bdAstar`, `pgr_bdAstarCost`, `pgr_bdAstarCostMatrix` |
| Other shortest paths | `pgr_bellmanFord`, `pgr_edwardMoore`, `pgr_dagShortestPath`, `pgr_binaryBreadthFirstSearch` |
| K shortest paths | `pgr_ksp`, `pgr_withPointsKSP` |
| Via | `pgr_dijkstraVia`, `pgr_withPointsVia` |
| Turn restrictions | `pgr_trsp`, `pgr_trsp_withPoints`, `pgr_trspVia`, `pgr_trspVia_withPoints`, `pgr_turnRestrictedPath` |
| Traveling salesperson | `pgr_TSP`, `pgr_TSPeuclidean` |
| Components | `pgr_connectedComponents`, `pgr_strongComponents`, `pgr_biconnectedComponents`, `pgr_articulationPoints`, `pgr_bridges`, `pgr_makeConnected` |
| Driving distance | `pgr_drivingDistance`, `pgr_withPointsDD` |
| Spanning trees | `pgr_kruskal`, `pgr_kruskalBFS`, `pgr_kruskalDFS`, `pgr_kruskalDD`, `pgr_prim`, `pgr_primBFS`, `pgr_primDFS`, `pgr_primDD` |
| Traversal | `pgr_breadthFirstSearch`, `pgr_depthFirstSearch` |
| Coloring | `pgr_sequentialVertexColoring`, `pgr_bipartite`, `pgr_edgeColoring` |
| Ordering | `pgr_cuthillMckeeOrdering`, `pgr_kingOrdering`, `pgr_sloanOrdering`, `pgr_topologicalSort` |
| All pairs | `pgr_johnson`, `pgr_floydWarshall` |
| Metrics | `pgr_betweennessCentrality`, `pgr_bandwidth`, `pgr_coreNumbers`, `pgr_degree` |
| Graph structure | `pgr_isPlanar`, `pgr_makeBiconnectedPlanar`, `pgr_planarFaces`, `pgr_lineGraph`, `pgr_lineGraphFull`, `pgr_transitiveClosure`, `pgr_lengauerTarjanDominatorTree`, `pgr_hawickCircuits`, `pgr_hawickUniqueCircuits`, `pgr_stoerWagner` |
| Flow | `pgr_maxFlow`, `pgr_pushRelabel`, `pgr_boykovKolmogorov`, `pgr_edmondsKarp`, `pgr_maxFlowMinCost`, `pgr_maxFlowMinCost_Cost`, `pgr_edgeDisjointPaths`, `pgr_maxCardinalityMatch`, `pgr_maxWeightedMatch`, `pgr_chinesePostman`, `pgr_chinesePostmanCost` |
| Contraction | `pgr_contraction`, `pgr_contractionDeadEnd`, `pgr_contractionLinear`, `pgr_contractionHierarchies` |
| Utilities | `pgr_extractVertices`, `pgr_findCloseEdges` |

## Look up a function in DuckDB

Every function carries a one-line description and an example in DuckDB's catalog. To list them all:

```sql
SELECT DISTINCT function_name, description FROM duckdb_functions()
WHERE function_name LIKE 'pgr\_%' ESCAPE '\' ORDER BY ALL;
```

To see one function's example:

```sql
SELECT DISTINCT examples FROM duckdb_functions() WHERE function_name = 'pgr_dijkstra';
```

## Not ported

`pgr_full_version` is left out on purpose: it reports details of a PostgreSQL build. Use
`pgr_version()` for the bundled pgRouting version, and this query for the extension's own version:

```sql
SELECT extension_version FROM duckdb_extensions() WHERE extension_name = 'pgr_duck';
```

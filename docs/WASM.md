# DuckDB-Wasm

`pgr_duck` also runs in the browser, in [DuckDB-Wasm](https://github.com/duckdb/duckdb-wasm). To try
it without writing any code, open the [Playground](https://sanak.github.io/pgr_duck/).

## In your own page

Use a DuckDB-Wasm build that embeds DuckDB v2.0.1 (`SELECT version()` prints it), with its `wasm_eh`
bundle. Then install the extension as you would natively:

```sql
INSTALL pgr_duck FROM community;
LOAD pgr_duck;
```

## Memory

Memory is the limit in the browser. wasm32 caps the heap at 4 GB, and browsers usually allow 1–2 GB,
which is on the order of one to two million edges. Beyond that a query fails with an out-of-memory
error rather than crashing the page.

## `wasm_threads` does not load yet

Use `wasm_eh`. The `wasm_threads` build is published but cannot be loaded, for two reasons outside
this project:

- DuckDB's extension build tooling links every Wasm extension against non-shared memory, which
  DuckDB-Wasm's threads build cannot load
  ([duckdb/extension-ci-tools#453](https://github.com/duckdb/extension-ci-tools/issues/453)).
- DuckDB-Wasm loses the reason a threaded load fails
  ([duckdb/duckdb-wasm#2288](https://github.com/duckdb/duckdb-wasm/issues/2288)).

DuckDB's own `wasm_threads` extensions are affected the same way. A later Release rebuilds the asset
once both are fixed. It will also need a page served with cross-origin isolation (COOP/COEP headers).

## Host the extension file yourself

You need this only to pin a version or to avoid the community repository. DuckDB-Wasm cannot fetch
the file from a GitHub Release directly, because GitHub sends Release downloads without CORS headers.

1. Download `pgr_duck.<duckdb version>.<variant>.duckdb_extension.wasm` from a
   [Release](https://github.com/sanak/pgr_duck/releases).
2. Host it on your own origin under the name `pgr_duck.duckdb_extension.wasm`. DuckDB takes the
   extension's name from the file name.
3. Open the database with `allowUnsignedExtensions: true`, because DuckDB does not sign these
   files. Do that only if you trust this project.
4. Load it by URL:

   ```sql
   LOAD 'https://example.org/wasm/v2.0.1/wasm_eh/pgr_duck.duckdb_extension.wasm';
   ```

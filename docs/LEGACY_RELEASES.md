# Installing from a GitHub Release (deprecated)

> **Deprecated.** Install `pgr_duck` from DuckDB's community repository instead, as the
> [README](../README.md#install) shows. Those builds are signed and need no special setting.

A [GitHub Release](https://github.com/sanak/pgr_duck/releases) is still the only prebuilt option if
you:

- run an older DuckDB version than the community build supports,
- use an Intel Mac (`osx_amd64`), or
- need a particular version of the extension.

## Which Release to use

An extension loads only into the exact DuckDB version it was built for.

| DuckDB | Release | Extension name | Intel Mac build |
|---|---|---|---|
| v2.0.1 | `v0.6.0` | `pgr_duck` | yes (the last one) |
| v2.0.0 | `v0.5.0` | `pgrouting` | yes |
| v1.5.6 | `v0.4.1` | `pgrouting` | yes |
| v1.5.5 | `v0.4.0` | `pgrouting` | yes |

DuckDB v1.5 gets no new features here: its final state is kept on the `v1.5-variegata` branch. On an
Intel Mac, build versions after `v0.6.0` from source.

## Install

DuckDB does not sign these binaries, so it has to be started with unsigned extensions allowed. Do
that only if you trust this project.

```sql
-- Start the CLI with: duckdb -unsigned
-- (other clients: set allow_unsigned_extensions = true in the connection configuration)
SELECT version();   -- your DuckDB version, e.g. v2.0.1
PRAGMA platform;    -- your platform, e.g. osx_arm64

INSTALL 'https://github.com/sanak/pgr_duck/releases/download/<tag>/<extension name>.<duckdb version>.<platform>.duckdb_extension.gz';
LOAD pgr_duck;      -- up to v0.5.1: LOAD pgrouting
```

Each Release's notes list the ready-to-paste `INSTALL` line for every platform. To change to another
Release, run `FORCE INSTALL` with its URL. Do not use `releases/latest/download/`: the latest Release
may be built for a newer DuckDB version than yours.

## Switch to the community build

In DuckDB v2.0.1, if you installed `pgr_duck` from a Release:

```sql
FORCE INSTALL pgr_duck FROM community;
```

Then restart DuckDB without `-unsigned`.

## Move from `pgrouting` to `pgr_duck`

Until `v0.5.1` the extension was named `pgrouting`, and this repository `duckdb-pgrouting`. From
`v0.6.0` on both are named `pgr_duck`. To move, install `pgr_duck` and replace `LOAD pgrouting` with
`LOAD pgr_duck`. The `pgr_*` function names are unchanged, so your queries stay as they are.

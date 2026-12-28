// SPDX-License-Identifier: GPL-2.0-or-later
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { layout, variantOf } from '../prepare-extension.mjs';

test('a CI artifact directory gives the variant', () => {
  assert.equal(variantOf('pgr_duck-v1.5.5-extension-wasm_eh/pgr_duck.duckdb_extension.wasm'), 'wasm_eh');
});

test('a release asset gives the variant despite the dots in the DuckDB version', () => {
  assert.equal(variantOf('pgr_duck.v1.5.5.wasm_threads.duckdb_extension.wasm'), 'wasm_threads');
});

test('native files and unrelated files are ignored', () => {
  assert.equal(variantOf('pgr_duck.v1.5.5.linux_amd64.duckdb_extension.gz'), null);
  assert.equal(variantOf('pgr_duck-v1.5.5-extension-linux_amd64/pgr_duck.duckdb_extension'), null);
  assert.equal(variantOf('SHA256SUMS'), null);
});

test('layout maps each variant to its file', () => {
  const plan = layout([
    'pgr_duck.v1.5.5.wasm_eh.duckdb_extension.wasm',
    'pgr_duck.v1.5.5.wasm_mvp.duckdb_extension.wasm',
    'SHA256SUMS',
  ]);
  assert.deepEqual([...plan.entries()].sort(), [
    ['wasm_eh', 'pgr_duck.v1.5.5.wasm_eh.duckdb_extension.wasm'],
    ['wasm_mvp', 'pgr_duck.v1.5.5.wasm_mvp.duckdb_extension.wasm'],
  ]);
});

test('two files for one variant is an error', () => {
  assert.throws(
    () => layout(['pgr_duck.v1.5.5.wasm_eh.duckdb_extension.wasm', 'pgr_duck.v1.5.6.wasm_eh.duckdb_extension.wasm']),
    /wasm_eh/,
  );
});

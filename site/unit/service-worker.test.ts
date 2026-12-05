// SPDX-License-Identifier: MIT
// The service worker is a classic script with no exports; it is run in a fresh context whose `self`
// only records listeners, and its top-level function is read back from that context.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';
import { runInNewContext } from 'node:vm';

const source = readFileSync(new URL('../public/service-worker.js', import.meta.url), 'utf8');
const events: string[] = [];
const context: Record<string, unknown> = { self: { addEventListener: (type: string) => events.push(type) } };
runInNewContext(source, context);
const repairedIfMatch = context.repairedIfMatch as (value: string | null) => string | null;

test('the worker listens for install, activate and fetch', () => {
  assert.deepEqual(events, ['install', 'activate', 'fetch']);
});

test('an encoded ETag gets its quotes back', () => {
  assert.equal(repairedIfMatch('%22cf0941ab1f5b6268d2d0104eb7f13a0b-8%22'), '"cf0941ab1f5b6268d2d0104eb7f13a0b-8"');
  assert.equal(repairedIfMatch('W/%22abc%22'), 'W/"abc"');
});

test('requests DuckDB-Wasm did not encode are left alone', () => {
  assert.equal(repairedIfMatch(null), null);
  assert.equal(repairedIfMatch('"cf0941ab1f5b6268d2d0104eb7f13a0b-8"'), null);
  assert.equal(repairedIfMatch('*'), null);
});

test('a value that does not decode is left alone', () => {
  assert.equal(repairedIfMatch('%22abc%E0%A4%A%22'), null);
});

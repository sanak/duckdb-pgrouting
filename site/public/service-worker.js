// SPDX-License-Identifier: MIT
// Works around duckdb/duckdb-wasm#2306 until a pinned DuckDB-Wasm build has its fix. DuckDB-Wasm's
// httpfs, which the Playground loads for a network dataset, sends the ETag it saw when it opened a
// remote file in an If-Match header passed through encodeURI, so the quotes every ETag carries arrive as
// %22 and the server (Overture's S3 bucket) rejects each read after the first. This worker undoes
// that encoding and passes every other request through untouched. It is a classic script, not a
// module, and is served unbundled from public/ so that its URL never changes: a service worker
// stays installed in a visitor's browser, so retiring this one means serving a self-unregistering
// worker at the same URL.

// The If-Match value to send instead, or null when `value` is not one DuckDB-Wasm encoded.
function repairedIfMatch(value) {
  if (value === null || !value.includes('%22')) return null;
  try {
    return decodeURI(value);
  } catch {
    return null;
  }
}

self.addEventListener('install', () => self.skipWaiting());
// Takes over the page that registered it, so that the DuckDB-Wasm worker it starts next is covered.
self.addEventListener('activate', (event) => event.waitUntil(self.clients.claim()));

self.addEventListener('fetch', (event) => {
  const value = repairedIfMatch(event.request.headers.get('If-Match'));
  if (value === null) return;
  const headers = new Headers(event.request.headers);
  headers.set('If-Match', value);
  event.respondWith(fetch(new Request(event.request, { headers })));
});

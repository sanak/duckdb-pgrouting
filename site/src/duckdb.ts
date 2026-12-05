// SPDX-License-Identifier: MIT
// One DuckDB-Wasm database per page. It is opened with unsigned extensions allowed — a setting
// DuckDB accepts only at start-up — and loads this site's own build of pgrouting, which is
// unsigned because only DuckDB's core and community repositories are signed. Datasets are built
// separately (loader.ts).
// Remote files are read by HTTP range: without the filesystem option below, DuckDB-Wasm downloads
// a remote Parquet file whole (Overture's are about 500 MB each). Reading an https URL in SQL also
// autoloads httpfs from DuckDB's extension repository, and httpfs then reads remote files itself;
// public/service-worker.js repairs the one header it gets wrong. Files registered from buffers are
// not HTTP files and are unaffected.
import * as duckdb from '@duckdb/duckdb-wasm';
import baseModule from '@duckdb/duckdb-wasm/dist/duckdb-base.wasm?url';
import baseWorker from '@duckdb/duckdb-wasm/dist/duckdb-browser-base.worker.js?url';
import { extensionPath } from './paths.ts';
import { plainValue, platformOf, type ResultSet, type Shape } from './result.ts';

// apache-arrow's Type ids; the enum is not imported so that arrow stays an indirect dependency.
const ARROW_DECIMAL = 7;
const ARROW_BINARY = 4;
const ARROW_LIST = 12;
const ARROW_FIXED_SIZE_LIST = 16;

// The parts of an Arrow DataType that shapeOf reads.
interface ArrowType {
  typeId: number;
  scale?: number;
  children?: { type: ArrowType; metadata?: Map<string, string> }[];
}

// DECIMAL values arrive unscaled, also as list elements; the type carries the scale. A binary
// field is a geometry when its extension name says geoarrow.wkb.
function shapeOf(type: ArrowType, metadata?: Map<string, string>): Shape | undefined {
  if (type.typeId === ARROW_DECIMAL) return { scale: type.scale ?? 0 };
  if (type.typeId === ARROW_BINARY) {
    return { binary: metadata?.get('ARROW:extension:name') === 'geoarrow.wkb' ? 'geometry' : 'blob' };
  }
  const element = type.children?.[0];
  if ((type.typeId === ARROW_LIST || type.typeId === ARROW_FIXED_SIZE_LIST) && element) {
    const items = shapeOf(element.type, element.metadata);
    return items && { items };
  }
  return undefined;
}

// Only the base build: the threads build needs a cross-origin isolated page, and GitHub Pages
// cannot send the COOP/COEP headers that make one.
const BUNDLES: duckdb.DuckDBBundles = {
  base: { mainModule: baseModule, mainWorker: baseWorker },
};

export interface Session {
  duckdbVersion: string;
  variant: string;
  pgrVersion: string;
  query(sql: string): Promise<ResultSet>;
  // Makes bytes readable by SQL under `name` (read_csv, read_parquet), without a network request.
  registerFile(name: string, bytes: Uint8Array): Promise<void>;
}

export class ExtensionLoadError extends Error {
  duckdbVersion: string;
  variant: string;
  url: string;
  constructor(duckdbVersion: string, variant: string, url: string, cause: unknown) {
    super(`No usable pgrouting build for DuckDB ${duckdbVersion} (${variant}) at ${url}: ${String(cause)}`);
    this.duckdbVersion = duckdbVersion;
    this.variant = variant;
    this.url = url;
  }
}

function sqlString(text: string): string {
  return `'${text.replaceAll("'", "''")}'`;
}

function toResultSet(table: Awaited<ReturnType<duckdb.AsyncDuckDBConnection['query']>>): ResultSet {
  const fields = table.schema.fields;
  const columns = fields.map((f) => f.name);
  const shapes = fields.map((f) => shapeOf(f.type as unknown as ArrowType, f.metadata));
  const vectors = fields.map((_, i) => table.getChildAt(i));
  const rows = [];
  for (let r = 0; r < table.numRows; r++) rows.push(vectors.map((v, i) => plainValue(v?.get(r), shapes[i])));
  return { columns, rows };
}

// How long to wait for public/service-worker.js to take control of the page on a first visit.
const SERVICE_WORKER_WAIT_MS = 5000;

// Registers public/service-worker.js and waits until it controls the page, so that it also covers
// the DuckDB-Wasm worker started next. Without it (a browser without service workers, or a failed
// registration) every query still runs, but the Overture presets fail once they read from S3.
async function useServiceWorker(): Promise<void> {
  if (!('serviceWorker' in navigator)) return;
  const container = navigator.serviceWorker;
  try {
    await container.register(`${import.meta.env.BASE_URL}service-worker.js`, { scope: import.meta.env.BASE_URL });
    if (container.controller) return;
    await new Promise<void>((resolve) => {
      const timer = setTimeout(resolve, SERVICE_WORKER_WAIT_MS);
      container.addEventListener(
        'controllerchange',
        () => {
          clearTimeout(timer);
          resolve();
        },
        { once: true },
      );
    });
  } catch (error) {
    console.warn('The service worker is unavailable:', error);
  }
}

export async function startSession(): Promise<Session> {
  await useServiceWorker();
  const bundle = await duckdb.selectBundle(BUNDLES);
  if (!bundle.mainWorker) throw new Error('DuckDB-Wasm bundle has no worker');
  const db = new duckdb.AsyncDuckDB(new duckdb.VoidLogger(), new Worker(bundle.mainWorker));
  await db.instantiate(bundle.mainModule, bundle.pthreadWorker);
  await db.open({
    allowUnsignedExtensions: true,
    filesystem: { forceFullHTTPReads: false, reliableHeadRequests: true, allowFullHTTPReads: true },
  });
  const conn = await db.connect();
  const query = async (sql: string) => toResultSet(await conn.query(sql));
  const variant = platformOf(await query('PRAGMA platform'));

  const duckdbVersion = String((await query('SELECT version()')).rows[0]?.[0]);
  const url =
    (import.meta.env.DEV && import.meta.env.VITE_PGROUTING_EXTENSION_URL) ||
    new URL(`${import.meta.env.BASE_URL}${extensionPath(duckdbVersion, variant)}`, location.origin).href;
  try {
    await conn.query(`LOAD ${sqlString(url)}`);
  } catch (error) {
    throw new ExtensionLoadError(duckdbVersion, variant, url, error instanceof Error ? error.message : error);
  }

  const pgrVersion = String((await query('SELECT pgr_version()')).rows[0]?.[0]);
  const registerFile = (name: string, bytes: Uint8Array) => db.registerFileBuffer(name, bytes);
  return { duckdbVersion, variant, pgrVersion, query, registerFile };
}

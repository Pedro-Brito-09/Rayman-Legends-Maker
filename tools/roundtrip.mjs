// Reads every scene (.isc) and actor (.act) in the given archives/folders, writes it back in
// memory and compares bytes. Nothing on disk is changed.
// Usage: node tools/roundtrip.mjs <archive.ipk | folder> ... [--errors N]
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import { Worker, isMainThread, parentPort, workerData } from 'node:worker_threads';
import { fileURLToPath } from 'node:url';
import { Codec } from '../src/scene/codec.mjs';
import { Ipk } from '../src/scene/ipk.mjs';
import { ROOTS } from '../src/scene/index.mjs';

const kind = (p) => p.match(/\.(isc|act)\.ckd$/i)?.[1].toLowerCase();

export function listFiles(sources) {
  const jobs = [];
  for (const src of sources) {
    if (fs.statSync(src).isDirectory()) {
      for (const f of fs.readdirSync(src, { recursive: true, withFileTypes: true }))
        if (f.isFile() && kind(f.name)) { const p = path.join(f.parentPath, f.name); jobs.push({ src: null, path: p, size: fs.statSync(p).size }); }
    } else { const k = new Ipk(src); for (const e of k.entries) if (kind(e.path)) jobs.push({ src, ...e }); k.close(); }
  }
  return jobs.sort((a, b) => b.size - a.size);
}

export async function roundTripAll(sources, threads = Math.max(1, Math.min(4, os.cpus().length - 2))) {
  const jobs = listFiles(sources), results = []; let next = 0;
  await Promise.all(Array.from({ length: Math.min(threads, jobs.length) }, () => new Promise((res, rej) => {
    const w = new Worker(fileURLToPath(import.meta.url), { workerData: 'roundtrip' });
    const feed = () => { if (next < jobs.length) w.postMessage(jobs[next++]); else w.terminate().then(res); };
    w.on('message', (m) => { if (m.path) results.push(m); feed(); }); w.on('error', rej);
  })));
  return results;
}

if (!isMainThread && workerData === 'roundtrip') {
  const codec = new Codec(JSON.parse(fs.readFileSync(new URL('../src/scene/schema.json', import.meta.url)))), open = new Map();
  parentPort.on('message', (j) => {
    const k = kind(j.path); let error = null;
    try {
      if (j.src && !open.has(j.src)) open.set(j.src, new Ipk(j.src));
      const buf = j.src ? open.get(j.src).read(j) : fs.readFileSync(j.path);
      const out = codec.write(codec.read(buf, ROOTS[k]), ROOTS[k]);
      if (Buffer.compare(buf, out)) { let i = 0; while (buf[i] === out[i]) i++; error = `bytes differ from 0x${i.toString(16)} in output`; }
    } catch (e) { error = e.message; }
    parentPort.postMessage({ path: j.path, kind: k, size: j.size, error });
  });
  parentPort.postMessage({});
} else if (isMainThread && process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2), i = args.indexOf('--errors'), max = i < 0 ? 20 : Number(args.splice(i, 2)[1]);
  const t = Date.now(), all = await roundTripAll(args);
  for (const k of ['isc', 'act']) { const l = all.filter((r) => r.kind === k); console.log(`${k}: ${l.filter((r) => !r.error).length}/${l.length} byte-identical (${(l.reduce((a, r) => a + r.size, 0) / 1e6).toFixed(1)} MB)`); }
  console.log(`${((Date.now() - t) / 1000).toFixed(1)} s`);
  const groups = new Map();
  for (const r of all) if (r.error) { const g = r.error.replace(/ at 0x\S+ in .*?((?: > [^>]+){0,2})$/, ' in$1').replace(/> \d+/g, '> N').replace(/0x[0-9a-f]+/g, '0x..'); if (!groups.has(g)) groups.set(g, []); groups.get(g).push(r); }
  for (const [, l] of [...groups].sort((a, b) => b[1].length - a[1].length).slice(0, max)) { const r = l.reduce((a, b) => (a.size < b.size ? a : b)); console.log(`${l.length}x ${r.path} | ${r.error}`); }
  process.exitCode = all.some((r) => r.error) ? 1 : 0;
}

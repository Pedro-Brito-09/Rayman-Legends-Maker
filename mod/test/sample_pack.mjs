// Assets for tests, made here of the game's own files under other names. It never leaves this PC.
import path from 'node:path'; import { Ipk } from '../../src/scene/ipk.mjs'; import { readScene, writeScene, stringId } from '../../src/scene/index.mjs'; import { build, COOKED } from '../../assets/tool/pack.mjs';
/** A zip without packing. */
export function zip(files) {
  const parts = [], list = []; let at = 0; for (const [n, b] of files) { const name = Buffer.from(n), h = Buffer.alloc(30), c = Buffer.alloc(46); h.writeUInt32LE(0x04034b50, 0); c.writeUInt32LE(0x02014b50, 0); for (const [x, p] of [[h, 18], [c, 20]]) { x.writeUInt32LE(b.length, p); x.writeUInt32LE(b.length, p + 4); x.writeUInt16LE(name.length, p + 8); } c.writeUInt32LE(at, 42); parts.push(h, name, b); list.push(c, name); at += 30 + name.length + b.length; }
  const d = Buffer.concat(list), e = Buffer.alloc(22); e.writeUInt32LE(0x06054b50, 0); e.writeUInt16LE(files.length, 8); e.writeUInt16LE(files.length, 10); e.writeUInt32LE(d.length, 12); e.writeUInt32LE(at, 16); return Buffer.concat([...parts, d, e]);
}
/** Replaces a path in a cooked file: folder, name, their lengths and the hash. */
export function rename(b, from, to) {
  const cut = (p) => [p.slice(0, p.lastIndexOf('/') + 1), p.slice(p.lastIndexOf('/') + 1)], u = (v) => { const x = Buffer.alloc(4); x.writeUInt32BE(v >>> 0); return x; }, cooked = (p) => { const [d, f] = cut(p); return Buffer.concat([u(d.length), Buffer.from(d), u(f.length), Buffer.from(f), u(stringId(p))]); }, a = cooked(from), c = cooked(to), out = []; let at = 0, n = 0;
  for (let k; (k = b.indexOf(a, at)) >= 0; at = k + a.length) { out.push(b.subarray(at, k), c); n++; } return n ? Buffer.concat([...out, b.subarray(at)]) : b;
}
/** Of the three things it can copy those in `only`. With a tag it is another asset with the same pictures. */
export function sample(game, only = [0, 1, 2], tag = '', name = 'Sample') {
  const a = new Ipk(path.join(game, 'Bundle_PC.ipk')), by = new Map(a.entries.map((e) => [e.path, e])), get = (n) => a.read(by.get(`${COOKED}${n}.ckd`)), has = (n) => by.has(`${COOKED}${n}.ckd`), files = new Map(), IN = 'world/sample/', last = new Map(); for (const e of a.entries) if (/\.(tga|png)\.ckd$/.test(e.path)) { const p = e.path.slice(COOKED.length, -4), f = p.slice(p.lastIndexOf('/') + 1); last.set(f, [...(last.get(f) ?? []), p]); }
  const room = readScene(get('world/jungle/level/ju_rl_1b_scooby/page/subscene/ld/ju_rl_1b_scooby_page3_ld.isc')), scene = { ...room, ACTORS: [], FRISE: [] }; const full = (v) => (v?.dir ?? '') + (v?.file ?? '');
  const paths = (v, out = new Set()) => { if (v && typeof v === 'object') { if (typeof v.dir === 'string' && typeof v.file === 'string') out.add(full(v)); else for (const x of Object.values(v)) paths(x, out); } return out; }; const move = (v, from, to) => { if (v && typeof v === 'object') { if (typeof v.dir === 'string' && typeof v.file === 'string') { if (full(v) === from) { v.dir = to.slice(0, to.lastIndexOf('/') + 1); v.file = to.slice(to.lastIndexOf('/') + 1); delete v.hash; } } else for (const x of Object.values(v)) move(x, from, to); } };
  // A platform, a wall and a floor of its own: copies with new names and new pictures.
  const want = [['ACTORS', (x) => full(x.LUA).startsWith('world/') && !x.SCENE], ['FRISE', (x) => x.PointsList?.Loop], ['FRISE', (x) => !x.PointsList?.Loop && x.PointsList?.LocalPoints?.length === 2]];
  for (const [n, [kind, fits]] of want.entries()) { if (!only.includes(n)) continue; const x = structuredClone((room[kind] ?? []).find((q) => fits(q) && [...paths(q)].some((p) => /\.(tpl|fcg)$/.test(p) && has(p)))); if (!x) throw new Error(`no ${kind} to copy`); const main = [...paths(x)].find((p) => /\.(tpl|fcg)$/.test(p) && has(p)), to = `${IN}${kind.toLowerCase()}${n}${tag}.${main.split('.').pop()}`; let b = get(main);
    for (const m of new Set(b.toString('latin1').match(/[\w\-. ]+\.(tga|png)/g) ?? [])) { const from = (last.get(m) ?? []).find((p) => b.includes(p.slice(0, p.lastIndexOf('/') + 1))); if (!from) continue; const pic = `${IN}${kind.toLowerCase()}${n}_${m}`, now = rename(b, from, pic); if (now !== b) { b = now; files.set(pic, get(from)); } }
    files.set(to, b); move(x, main, to); x.USERFRIENDLY = `sample_${kind.toLowerCase()}`; scene[kind].push(x); }
  files.set(`${IN}things${tag}.isc`, writeScene(scene)); const list = [...files].map(([n, b]) => [`${COOKED}${n}.ckd`, b]); list.push([`${COOKED}atlascontainer.ckd`, get('atlascontainer')]); a.close(); const z = zip(list); return { zip: z, ...build(z, { id: 'sample', name }, undefined, only.length) };
}

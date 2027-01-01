// Checks files somebody uploaded, and makes an asset pack of them. Everything that comes in here is from strangers: nothing in it is trusted, run or unpacked to the disk.
import crypto from 'node:crypto'; import fs from 'node:fs'; import zlib from 'node:zlib';
import { readScene, writeScene } from '../../src/scene/index.mjs'; import { stringId } from '../../src/scene/stringid.mjs'; import { paths } from './draw.mjs'; import { goodName, makeScenes, plainName, renamed } from './fix.mjs';

export class Refused extends Error {}
const no = (text) => { throw new Refused(text); };
export const COOKED = 'cache/itf_cooked/pc/', LIMITS = { zip: 100 << 20, files: 4000, bytes: 512 << 20, things: 500, file: 256 << 20, bulk: 50, work: 1.5 * 2 ** 30 }; // the same as in mod/src/pack.h
const KINDS = new Set('tga png tpl wav isc tsc act anm skl pbk fcg a3d gmt msh m3d s3d asc isg sgs tfn'.split(' ')), PACKED = new Set(['tga', 'png', 'isc', 'asc', 'isg', 'm3d']); // the game never packs the others
export const goodId = (s) => /^[a-z0-9][a-z0-9-]{2,31}$/.test(s) && !s.startsWith('my-');
export function goodFile(n) { // the same as in mod/src/pack.cpp
  if (n.length < 8 || n.length > 200 || !/^(world|sound)\/[a-z0-9_\-./ ]+$/.test(n) || n.includes('..') || n.includes('//') || n.startsWith('world/leveleditor/') || n.startsWith('world/sounds/') || /\/(painting_deadland|dlcadventure)\.isc$/.test(n)) return false;
  const kind = n.slice(n.lastIndexOf('.') + 1); return KINDS.has(kind) && !((kind === 'isc' || kind === 'tsc') && n.includes(' '));
}
/** The files of the game itself, by the hashes of their names. */
export const gameFiles = () => { const b = fs.readFileSync(new URL('./game-files.bin', import.meta.url)), s = new Set(); for (let p = 0; p < b.length; p += 4) s.add(b.readUInt32LE(p)); return s; };

const inflate = (raw, size, how) => { try { const b = how(raw, { maxOutputLength: Math.max(size, 1) }); if (b.length === size) return b; } catch { /* damaged, or larger than it says */ } return null; };
/** name -> function that gives the content */
export function readZip(z) {
  let end = z.length - 22; while (end >= 0 && z.readUInt32LE(end) !== 0x06054b50) end--; if (end < 0 || z.length - end > 70000) no('The upload is not a .zip file.');
  const files = new Map(); let at = z.readUInt32LE(end + 16), n = z.readUInt16LE(end + 10); if (n > LIMITS.files + 200) no(`The zip holds more than ${LIMITS.files} files.`);
  for (; n; n--) {
    if (at + 46 > z.length || z.readUInt32LE(at) !== 0x02014b50) no('The zip is damaged.'); const flags = z.readUInt16LE(at + 8), how = z.readUInt16LE(at + 10), packed = z.readUInt32LE(at + 20), size = z.readUInt32LE(at + 24), l = z.readUInt16LE(at + 28), from = z.readUInt32LE(at + 42), name = z.toString('utf8', at + 46, at + 46 + l).replaceAll('\\', '/');
    at += 46 + l + z.readUInt16LE(at + 30) + z.readUInt16LE(at + 32); if (name.endsWith('/')) continue; if (flags & 1) no('The zip has a password.'); if (size > LIMITS.file || packed > z.length) no(`${name} is too large.`); if (files.has(name)) no(`The zip holds ${name} twice.`);
    files.set(name, () => { if (from + 30 > z.length || z.readUInt32LE(from) !== 0x04034b50) no('The zip is damaged.'); const s = from + 30 + z.readUInt16LE(from + 26) + z.readUInt16LE(from + 28), raw = z.subarray(s, s + packed); const b = how === 0 && packed === size && raw.length === size ? raw : how === 8 ? inflate(raw, size, zlib.inflateRawSync) : null; return b ?? no(`${name} in the zip is damaged.`); });
  } return files;
}
export function readIpk(b) {
  if (b.length < 0x30 || b.readUInt32BE(0) !== 0x50ec12ba) no('The .ipk is not an archive of Rayman Legends for PC.'); const base = b.readUInt32BE(12), files = new Map(); let p = 0x30; if (base > b.length) no('The .ipk is damaged.');
  const need = (n) => { if (p + n > base) no('The .ipk is damaged.'); }, u = () => { need(4); p += 4; return b.readUInt32BE(p - 4); }, s = () => { const n = u(); need(n); p += n; return b.toString('latin1', p - n, p); };
  const count = b.readUInt32BE(16); if (count > LIMITS.files) no(`The .ipk holds more than ${LIMITS.files} files.`);
  for (let i = count; i; i--) { const n = u(), size = u(), packed = u(); u(); u(); let at = 0; if (!n || n > 16) no('The .ipk is damaged.'); for (let k = 0; k < n; k++) { const hi = u(), lo = u(); if (!k) at = hi * 2 ** 32 + lo; } const name = s() + s(); u(); u(); const from = base + at, raw = () => b.subarray(from, from + (packed || size)); if (from + (packed || size) > b.length || size > LIMITS.file) no('The .ipk is cut short.'); files.set(name, () => (packed ? inflate(raw(), size, zlib.inflateSync) ?? inflate(raw(), size, zlib.inflateRawSync) ?? no(`${name} in the .ipk is damaged.`) : raw())); }
  return files;
}
export function writeIpk(files) { // [path, content]
  const u = (...v) => { const b = Buffer.alloc(4 * v.length); v.forEach((x, k) => b.writeUInt32BE(x >>> 0, 4 * k)); return b; }, s = (t) => Buffer.concat([u(t.length), Buffer.from(t, 'latin1')]), rows = [], data = []; let at = 0;
  for (const [path, b] of [...files].sort((a, c) => (a[0] < c[0] ? -1 : 1))) { const kind = path.replace(/\.ckd$/, '').split('.').pop(); let d = b, packed = 0; if (PACKED.has(kind)) { const z = zlib.deflateSync(b, { level: 9 }); if (z.length < b.length * .95) { d = z; packed = z.length; } } const cut = path.lastIndexOf('/') + 1; rows.push(u(1, b.length, packed, 0x01da2064, 0x1c21e9fa, Math.floor(at / 2 ** 32), at % 2 ** 32), s(path.slice(0, cut)), s(path.slice(cut)), u(stringId(path), 2)); data.push(d); at += d.length; }
  const table = Buffer.concat(rows); return Buffer.concat([u(0x50ec12ba, 5, 0, 0x30 + table.length, files.length, 0, 1, 1, 0, 0x4bfc7c03, 0, files.length), table, ...data]);
}
/** Of a list of picture outlines those of the pictures in `mine`. */
export function someOutlines(b, mine) {
  const keys = new Set([...mine].map(stringId)), kept = []; let p = 0; const need = (n) => { if (p + n > b.length) no('atlascontainer.ckd is damaged.'); }, u = () => { need(4); p += 4; return b.readUInt32BE(p - 4); }, skip = (n) => { need(n); p += n; };
  u(); for (let n = u(); n; n--) { const from = p, key = u(); if (u() !== 12) no('atlascontainer.ckd is of another version.'); for (let k = u(); k; k--) { u(); const c = u(); skip(8 * c); } for (let k = u(); k; k--) { skip(8); const l = u(); skip(l); const c = u(); skip(8 * c); const t = u(); for (let q = 0; q < t * 3; q++) if (u() >= c && keys.has(key)) no('atlascontainer.ckd is damaged.'); } if (keys.has(key)) kept.push(b.subarray(from, p)); }
  if (p !== b.length) no('atlascontainer.ckd is damaged.'); if (!kept.length) return null; const head = Buffer.alloc(8); head.writeUInt32BE(kept.length, 4); return Buffer.concat([head, ...kept]);
}
const words = (s) => { s = s.replaceAll('_', ' ').trimEnd().slice(0, 40); return s && s[0].toUpperCase() + s.slice(1); };
/** What can be placed: the same as things() in mod/src/pack.cpp finds. */
export function things(scene, at, mine, game, seen = new Set(), out = [], depth = 0) {
  const file = (v) => (v?.dir ?? '') + (v?.file ?? ''), uses = (v, to = new Set(), deep = 0) => { if (deep > 40 || !v || typeof v !== 'object') return to; if (typeof v.dir === 'string' && typeof v.file === 'string') { if (mine.has(file(v))) to.add(file(v)); return to; } for (const [k, x] of Object.entries(v)) if (k !== 'SCENE') uses(x, to, deep + 1); return to; };
  const add = (v, ref, f, kind) => {
    if (out.length >= LIMITS.things || !f || !(mine.has(f) || game.has(stringId(COOKED + f + '.ckd')))) return; const u = [...uses(v)].sort(); if (!u.length) return; const key = [f, ...u].join('|') + (kind === 'S' ? '#' + (v.AtlasIndex ?? 0) : ''); if (seen.has(key)) return; seen.add(key);
    const plain = words(v.USERFRIENDLY ?? '') || 'Object'; let name = plain; for (let n = 2; out.some((t) => t.name === name); n++) name = `${plain} ${n}`; out.push({ ref, name, file: f, kind });
  };
  (scene.ACTORS ?? []).forEach((a, k) => { add(a, at + k, file(a.LUA), 'O'); if (a.SCENE && typeof a.SCENE === 'object' && depth < 4) things(a.SCENE, `${at}${k}/`, mine, game, seen, out, depth + 1); });
  (scene.FRISE ?? []).forEach((f, k) => { const l = f.PointsList, n = l?.LocalPoints?.length ?? 0; if (n < 2) return; const c = Object.values(f).find((x) => x && typeof x.file === 'string' && x.file.endsWith('.fcg')); add(f, `${at}f${k}`, file(c), l.Loop ? 'G' : n > 2 ? 'L' : 'S'); }); return out;
}
export const sha = (b) => crypto.createHash('sha256').update(b).digest('hex'), full = (v) => (v?.dir ?? '') + (v?.file ?? ''), sceneOf = (ref) => ref.slice(0, ref.indexOf('#'));
/** What an upload brings: its own files, their outlines and every object in its scenes. */
function gather(zip, game) {
  if (zip.length > LIMITS.zip) no(`The zip is larger than ${LIMITS.zip >> 20} MB.`); const top = readZip(zip), ipks = [...top.keys()].filter((n) => /\.ipk$/i.test(n)); if (ipks.length > LIMITS.bulk) no(`The zip holds more than ${LIMITS.bulk} .ipk files.`);
  const mine = new Map(), scenes = new Map(), notes = { replaced: [], left: [], broken: [], missing: [], unused: [], fixed: [], made: [], failed: [] }, outlines = [], names = new Map(); let bytes = 0, odd = false;
  for (const files of ipks.length ? ipks.map((n) => readIpk(top.get(n)())) : [top]) for (const [path, get] of files) {
    if (path === 'pack.json' || (/\.(mp3|ogg|flac|wav)$/i.test(path) && files === top)) continue; if (/(^|\/)atlascontainer\.ckd$/i.test(path)) { outlines.push(get); continue; } const short = goodName(path), name = `${COOKED}${short}.ckd`, was = plainName(path); if (!goodFile(short)) { notes.left.push(path); continue; } if (game.has(stringId(name))) { notes.replaced.push(short); continue; }
    const b = get(); if (!b.length) no(`${short} is empty.`); if (mine.has(short)) { if (mine.get(short).equals(b)) continue; no(ipks.length > 1 ? `Two of the .ipk files hold ${short}, and it is not the same file.` : `${short} is in the zip twice.`); } if ((bytes += b.length) > LIMITS.bytes) no(`The upload is larger than ${LIMITS.bytes >> 20} MB unpacked.`); mine.set(short, b); if (was !== short) { odd = true; if (was.toLowerCase() !== short) names.set(was.toLowerCase(), short); notes.fixed.push(`${was} is now ${short}`); }
  }
  if (!mine.size) no(notes.replaced.length ? 'Everything in it replaces files of the game. An asset can only add new files, under names the game does not use.' : notes.left.some((n) => /\.(tpl|act|isc|tsc|fcg|gmt|msh)$/i.test(n)) ? 'The files in it are not cooked. Put their folder into the game (Assets, Choose a file, Use this folder) and press Share there: it cooks them and makes the right .zip.' : 'There are no files in it that an asset can bring. They have to be cooked for PC, under `cache/itf_cooked/pc/world/…`.');
  if (odd || names.size) for (const [f, b] of mine) if (!/\.(tga|png|wav)$/.test(f)) mine.set(f, renamed(b, names, mine));
  const set = new Set(mine.keys()), all = [], seen = new Set(), missing = new Set();
  const scan = (f) => { let v; try { v = readScene(mine.get(f)); } catch (e) { notes.broken.push(`${f}: ${e.message}`); return; } scenes.set(f, v); things(v, `${f}#`, set, game, seen, all); const look = (x, d = 0) => { if (!x || typeof x !== 'object' || d > 60) return; if (typeof x.dir === 'string' && typeof x.file === 'string' && x.file) { const p = x.dir + x.file; if (!set.has(p) && !game.has(stringId(`${COOKED}${p}.ckd`))) missing.add(p); return; } for (const y of Object.values(x)) look(y, d + 1); }; look(v); }; for (const f of [...set].sort()) if (/\.(isc|tsc)$/.test(f)) scan(f);
  if (!all.length) for (const [f, b, from] of makeScenes(mine, notes.failed, (n) => game.has(stringId(`${COOKED}${n}.ckd`)))) { mine.set(f, b); set.add(f); scan(f); notes.made.push(`${f}, from ${from.slice(from.lastIndexOf('/') + 1)}`); }
  if (!all.length) no(`There is no object in it to place, and no scene could be made from its files. Put the object into a scene (.isc) of the asset.${notes.failed.length ? ` No scene can be made from ${notes.failed.slice(0, 5).join(', ')}.` : ''}${notes.broken.length ? ` These scenes cannot be read: ${notes.broken.slice(0, 5).join('; ')}` : ''}`); notes.missing = [...missing]; return { mine, scenes, notes, outlines, all };
}
/** One pack of these files. */
export function finish(files, outlines, info, list, notes) {
  const set = new Set(files.keys()), rows = [...files].map(([n, b]) => [`${COOKED}${n}.ckd`, b]), cuts = outlines.map((g) => someOutlines(g(), set)).filter(Boolean); if (cuts.length) { const head = Buffer.alloc(8); head.writeUInt32BE(cuts.reduce((n, b) => n + b.readUInt32BE(4), 0), 4); rows.push([COOKED + 'atlascontainer.ckd', Buffer.concat([head, ...cuts.map((b) => b.subarray(8))])]); } rows.push(['pack.json', Buffer.from(JSON.stringify({ id: info.id, name: info.name, ...(info.film ? { film: info.film } : {}), ...(info.moves ? { moves: info.moves } : {}), ...(info.does ? { does: info.does } : {}) }))]);
  const ipk = writeIpk(rows), bytes = [...files.values()].reduce((n, b) => n + b.length, 0); return { ipk, hashes: Object.fromEntries([...files].sort((x, y) => (x[0] < y[0] ? -1 : 1)).map(([n, b]) => [n, sha(b).slice(0, 16)])), sha256: sha(ipk), files: [...set].sort(), things: list, scenes: [...new Set(list.map((t) => sceneOf(t.ref)))], bytes, notes };
}
/** From the uploaded zip to { ipk, sha256, files, things, scenes, notes }: everything in one pack. */
export function build(zip, info, game = gameFiles(), most = 1) {
  const { mine, notes, outlines, all } = gather(zip, game); if (all.length > most) no(`There are ${all.length} objects in it.`); if (most === 1) all[0].name = info.name ?? all[0].name; return finish(mine, outlines, info, all, notes);
}
/** The files something needs, out of those in `mine`. Files name each other as folder and name, a few as one text. */
function needs(start, mine) {
  const got = new Set(), next = [...start]; while (next.length) { const f = next.pop(); if (got.has(f) || !mine.has(f)) continue; got.add(f); const b = mine.get(f); if (/\.(tga|png|wav)$/.test(f)) continue; for (const p of paths(b)) next.push(p.path); for (const m of b.toString('latin1').matchAll(/(?:world|sound)\/[a-z0-9_\-./ ]{1,190}/g)) next.push(m[0]); } return got;
}
const namedIn = (v, out = [], deep = 0) => { if (!v || typeof v !== 'object' || deep > 60) return out; if (typeof v.dir === 'string' && typeof v.file === 'string') out.push(full(v)); else for (const x of Object.values(v)) namedIn(x, out, deep + 1); return out; };
/** The scene a single object of a larger one gets, so that every asset has one of its own. */
export const ownScene = (folder, id) => `${folder}asset_${id}.isc`;
const itemAt = (scene, ref) => { let s = scene, item; for (const [n, w] of ref.slice(ref.indexOf('#') + 1).split('/').entries()) { if (n) s = item.SCENE; item = w[0] === 'f' ? s.FRISE[+w.slice(1)] : s.ACTORS[+w]; } return item; };
/** `among`: the zip has sounds too, so nothing is called just like the upload. */
/** From the uploaded zip to a list of assets, one for each object. With one object it is `info.id` and `info.name`; with several each has its own name, and an id that begins with `info.id`. refOf(id) says where levels look for an asset that is in the marketplace already. */
export function buildAll(zip, info, game = gameFiles(), refOf = () => undefined, among = false) {
  const { mine, scenes, notes, outlines, all } = gather(zip, game), many = among || all.length > 1, taken = new Set(), used = new Set(), out = []; if (all.length > LIMITS.bulk) no(`There are ${all.length} objects in it. Up to ${LIMITS.bulk} can come in one zip.`); let work = 0;
  for (const t of all) {
    let id = info.id, name = info.name ?? t.name; if (many) { name = t.name.replace(/[^\x20-\x7e]+/g, ' ').replace(/\s+/g, ' ').trim() || 'Object'; const slug = name.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-+|-+$/g, '') || 'object', make = (end) => `${info.id.slice(0, 15)}-${slug.slice(0, 32 - 16 - end.length).replace(/-+$/, '')}${end}`; id = make(''); for (let n = 2; taken.has(id); n++) id = make(`-${n}`); taken.add(id); }
    const from = sceneOf(t.ref), own = ownScene(from.slice(0, from.lastIndexOf('/') + 1), id), last = t.ref.slice(t.ref.lastIndexOf('/', t.ref.length) + 1).split('#').pop(), ground = last[0] === 'f', ownRef = `${own}#${ground ? 'f0' : '0'}`, files = new Map(); let thing = { ...t, name };
    if (refOf(id) === ownRef || (many && all.filter((o) => sceneOf(o.ref) === from).length > 1)) { // cut out of a scene with others
      const item = itemAt(scenes.get(from), t.ref); for (const f of needs(namedIn(item), mine)) files.set(f, mine.get(f)); files.set(own, writeScene({ ...scenes.get(from), ACTORS: ground ? [] : [item], FRISE: ground ? [item] : [], METAFRIEZE: [], friezeConnections: [] })); used.add(from); thing.ref = ownRef;
    } else for (const f of many ? needs([from], mine) : mine.keys()) files.set(f, mine.get(f));
    for (const f of files.keys()) used.add(f); if ((work += [...files.values()].reduce((n, b) => n + b.length, 0)) > LIMITS.work) no('Too many of the objects are too large for one zip. Send them in several.'); out.push({ id, name, ...finish(files, outlines, { id, name }, [thing], notes) });
  }
  notes.unused = many ? [...mine.keys()].filter((f) => !used.has(f)) : []; return out;
}

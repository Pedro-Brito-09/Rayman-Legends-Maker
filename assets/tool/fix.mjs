// Repairs what people often get wrong in an upload: names with capital letters, spaces or accents, folders around `world/`, and no scene with the object in it.
import fs from 'node:fs';
import { Codec } from '../../src/scene/codec.mjs'; import { readActor, writeScene } from '../../src/scene/index.mjs'; import { stringId } from '../../src/scene/stringid.mjs'; import { paths } from './draw.mjs';

const COOKED = 'cache/itf_cooked/pc/', read = (f) => JSON.parse(fs.readFileSync(new URL(f, import.meta.url)));
/** The name a file should have: the one it is found under in the game, in small letters, without signs the game's own names do not have. Empty if it is not a cooked file of an asset. */
export function goodName(path) {
  const low = path.toLowerCase().replaceAll('\\', '/'), at = low.indexOf(COOKED), m = at >= 0 ? null : /(?:^|\/)((?:world|sound)\/.+)$/.exec(low), cooked = at >= 0 ? low.slice(at + COOKED.length) : m?.[1] ?? '';
  if (!/^(world|sound)\//.test(cooked) || !cooked.endsWith('.ckd')) return ''; let n = cooked.slice(0, -4).normalize('NFD').replace(/[\u0300-\u036f]/g, '').replace(/[^a-z0-9_\-./ ]/g, '_');
  if (/\.(isc|tsc)$/.test(n)) n = n.replaceAll(' ', '_'); return n;
}
/** The name as it was, without the folders around it. */
export const plainName = (path) => { const p = path.replaceAll('\\', '/'), at = p.toLowerCase().indexOf(COOKED), m = at >= 0 ? null : /(?:^|\/)((?:world|sound)\/.+)$/i.exec(p), c = at >= 0 ? p.slice(at + COOKED.length) : m?.[1] ?? p; return c.replace(/\.ckd$/i, ''); };
const u32 = (v) => { const b = Buffer.alloc(4); b.writeUInt32BE(v >>> 0); return b; };
/** The same file with the new names of other files in it. `names`: old name in small letters -> new name. Files name each other as folder, file and a hash of both. */
export function renamed(b, names, mine) {
  const out = []; let done = 0;
  for (let k = 0; k + 16 < b.length; k++) {
    if (b[k] || b[k + 1] || b[k + 2] || b[k + 3] < 6 || b[k + 3] > 200) continue; const l = b[k + 3]; if (k + 12 + l > b.length || b[k + 3 + l] !== 47) continue; const m = b.readUInt32BE(k + 4 + l), end = k + 8 + l + m; if (m < 4 || m > 200 || end + 4 > b.length) continue;
    const was = b.toString('latin1', k + 4, k + 4 + l) + b.toString('latin1', k + 8 + l, end), hash = b.readUInt32BE(end); if (hash !== stringId(was) && hash !== 0xffffffff) continue; const low = was.toLowerCase(), now = names.get(low) ?? (mine.has(low) ? low : was);
    if (now !== was) { const cut = now.lastIndexOf('/') + 1; out.push(b.subarray(done, k), u32(cut), Buffer.from(now.slice(0, cut), 'latin1'), u32(now.length - cut), Buffer.from(now.slice(cut), 'latin1'), u32(hash === 0xffffffff ? hash : stringId(now))); done = end + 4; } k = end + 3;
  }
  return out.length ? Buffer.concat([...out, b.subarray(done)]) : b;
}

let know; const table = () => (know ??= (() => { const t = read('./parts.json'); return { ...t, of: new Map(t.parts.map(([id, size, part]) => [parseInt(id, 16), { size, part }])), strange: new Set(t.unsure.map((x) => parseInt(x, 16))) }; })());
const split = (f) => { const cut = f.lastIndexOf('/') + 1; return { dir: f.slice(0, cut), file: f.slice(cut) }; };
/** An object as the game's scenes would hold it, from its template alone: every part of a template has one in the scene, in the same order. */
export function fromTemplate(b, file) {
  const t = table(), parts = []; if (b.length < 16 || b.readUInt32BE(0) !== 1 || b.readUInt32BE(8) !== 0x1b857bce) return null;
  for (let k = 8; k + 8 <= b.length; k++) { const id = b.readUInt32BE(k); if (t.strange.has(id)) return null; const p = t.of.get(id); if (p && p.size === b.readUInt32BE(k + 4)) parts.push(structuredClone(p.part)); if (parts.length > 200) return null; }
  return { ...structuredClone(t.actor), LUA: split(file), COMPONENTS: parts };
}
class Sized extends Codec { object(r, fn, v) { if (r.reading) r.u32(); return super.object(r, fn, v); } } // templates say in front of each part how large it is
let sized; export const readStyle = (b) => { if (b.length < 20 || b.readUInt32BE(8) !== 0xfeefd98d) return null; return (sized ??= new Sized(read('../../src/scene/schema.json'))).read(Buffer.concat([b.subarray(0, 4), b.subarray(12)]), 'feefd98d'); };
/** Ground or a strip of scenery, from its .fcg alone. What has a picture for its inside is ground, which is right for nearly all of the game's own. */
export function fromStyle(b, file) {
  let s = null; try { s = readStyle(b); } catch { /* damaged */ } if (!s?.textureConfigs?.length) return null; const f = structuredClone(table().ground), closed = s.fill.tex !== 0xffffffff, size = (v, d) => (v > .05 && v < 100 ? v : d), w = closed ? 8 : size(s.width, 4), h = closed ? 4.5 : size(s.height, 2), at = closed ? Math.max(0, s.textureConfigs.findIndex((t) => t.friendly === s.fill.tex)) : 0, n = closed ? 2 : 1;
  const corners = closed ? [[0, 0], [0, h], [w, h], [w, 0]] : [[0, 0], [w, 0]], sample = f.PointsList.LocalPoints[0]; let all = 0;
  f.PointsList.LocalPoints = corners.map((p, k) => { const q = corners[k + 1] ?? p, v = [q[0] - p[0], q[1] - p[1]], l = Math.hypot(...v); all += l; return { ...sample, POS: p, HoleMode: 0, Vector: v, NormalizedVector: l ? [v[0] / l, v[1] / l] : [0, 0], Length: l }; }); Object.assign(f.PointsList, { Loop: closed ? 1 : 0, Length: all });
  f.MeshBuildData.StaticIndexList = [{ List: [0, 1, 2, 0, 2, 3], IdTexConfig: at }]; f.MeshBuildData.StaticVertexList = [[0, 0, 0, n], [w, 0, n * (closed ? w / h : 1), n], [w, h, n * (closed ? w / h : 1), 0], [0, h, 0, 0]].map(([x, y, u, v]) => ({ pos: [x, y, 0], color: 0xffffffff, uv: [u, v] })); f.ConfigName = split(file); return f;
}
/** Scenes for an upload without an object in any: one for each file that stands for an object and that no other file uses. Returns [name, content, made from]. */
export function makeScenes(mine, failed = [], game = () => false) {
  const used = new Set(), kinds = /\.(act|tpl|fcg)$/, out = [], took = new Set(), { scene, actor } = table();
  for (const [f, b] of mine) if (!/\.(tga|png|wav|anm|skl|pbk|isc|tsc)$/.test(f)) for (const p of paths(b)) { const q = p.path.toLowerCase(); if (q !== f) used.add(q); } const all = [...mine.keys()].filter((f) => kinds.test(f)), tops = all.filter((f) => !used.has(f));
  for (const f of (tops.length ? tops : all.filter((x) => /\.(tpl|fcg)$/.test(x))).sort()) {
    let a = null, g = null; if (f.endsWith('.act')) { try { a = { ...readActor(mine.get(f)), $class: actor.$class }; } catch { /* of another kind, or damaged */ } } else if (f.endsWith('.tpl')) a = fromTemplate(mine.get(f), f); else g = fromStyle(mine.get(f), f); if (!a && !g) { failed.push(f); continue; }
    const stem = f.replace(kinds, '').replaceAll(' ', '_'); let name = `${stem}.isc`; for (let n = 2; mine.has(name) || took.has(name) || game(name); n++) name = `${stem}_${n}.isc`; took.add(name); (a ?? g).USERFRIENDLY = stem.slice(stem.lastIndexOf('/') + 1); out.push([name, writeScene({ ...scene, ACTORS: a ? [a] : [], FRISE: g ? [g] : [] }), f]); if (out.length >= 51) break;
  } return out;
}

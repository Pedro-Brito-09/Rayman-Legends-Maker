// node mod/find.mjs [untouched Steam exe]   writes mod/src/find.inc: clues for finding the places the mod uses in an exe that was linked anew, such as Ubisoft Connect's.
// There every function is the same but lies up to a few thousand bytes away. A clue is a checksum of code near a place, or of code that names it. Run by known.mjs.
import fs from 'node:fs'; import { used, beside, file as steam } from './known.mjs';
const BASE = 0x400000, REACH = 0x8000, CODE = 0, DATA = 1, CALL = 2, NEXT = 3, ONLY = 4; // NEXT: code past the function's own end, which counts only when the others cannot say
export function open(b) {
  const pe = b.readUInt32LE(60), first = pe + 24 + b.readUInt16LE(pe + 20), base = b.readUInt32LE(pe + 52);
  const sections = Array.from({ length: b.readUInt16LE(pe + 6) }, (_, i) => { const s = first + i * 40; return { name: b.toString('latin1', s, s + 8).replace(/\0+$/, ''), size: b.readUInt32LE(s + 8), rva: b.readUInt32LE(s + 12), raw: b.readUInt32LE(s + 16), at: b.readUInt32LE(s + 20) }; });
  const image = Buffer.alloc(b.readUInt32LE(pe + 80)); for (const s of sections) b.copy(image, s.rva, s.at, s.at + Math.min(s.raw, s.size)); b.copy(image, 0, 0, 0x400);
  const fix = new Set(), refs = new Map(); for (let p = b.readUInt32LE(pe + 160), stop = p + b.readUInt32LE(pe + 164); p < stop;) { const page = image.readUInt32LE(p), n = image.readUInt32LE(p + 4); if (!n) break; for (let k = 8; k < n; k += 2) { const e = image.readUInt16LE(p + k); if (e >> 12 !== 3) continue; const at = page + (e & 4095), to = image.readUInt32LE(at) - base; fix.add(at); if (!refs.has(to)) refs.set(to, []); refs.get(to).push(at); } p += n; }
  return { image, base, sections, fix, refs, text: sections[0] };
}
const inText = (x, r) => r >= x.text.rva && r < x.text.rva + x.text.size;
/** Where the four bytes of a jump or call to another place begin: they differ in every build. */
export const jump = (x, p) => { const c = x.image[p], n = c === 0x0f && (x.image[p + 1] & 0xf0) === 0x80 ? 2 : c === 0xe8 || c === 0xe9 ? 1 : 0; return n && inText(x, p + n + 4 + x.image.readInt32LE(p + n)) ? p + n : 0; };
const calls = (x) => { const m = new Map(); for (let p = x.text.rva; p < x.text.rva + x.text.size - 6; p++) { const j = jump(x, p); if (j) { const t = j + 4 + x.image.readInt32LE(j); if (!m.has(t)) m.set(t, []); m.get(t).push(j); } } return m; };
/** Whether a function begins here, also right after another one's return, without padding. */
const begins = (x, callers, p) => (p & 15) === 0 && ((x.image[p - 1] === 0xcc && x.image[p - 2] === 0xcc) || ((x.image[p - 1] === 0xcc || x.image[p - 1] === 0xc3 || x.image[p - 3] === 0xc2) && (callers.has(p) || x.refs.has(p))));
function clue(x, at, len) { // one that fits nowhere else in reach, or null
  let wild = 0n; const any = (p) => { for (let k = Math.max(at, p); k < Math.min(at + len, p + 4); k++) wild |= 1n << BigInt(k - at); }; for (let p = at - 6; p < at + len; p++) { if (x.fix.has(p)) any(p); const j = jump(x, p); if (j) any(j); }
  const is = []; for (let k = 0; k < len; k++) if (!(wild >> BigInt(k) & 1n)) is.push(k); if (is.length < 14 || new Set(is.map((k) => x.image[at + k])).size < 8) return null;
  for (let p = Math.max(x.text.rva, at - REACH); p < Math.min(x.text.rva + x.text.size - len, at + REACH); p++) if (p !== at) { let k = 0; while (k < is.length && x.image[p + is[k]] === x.image[at + is[k]]) k++; if (k === is.length) return null; }
  let sum = 0xcbf29ce484222325n, head = 0; for (const k of is) sum = (sum ^ BigInt(x.image[at + k])) * 0x100000001b3n & 0xffffffffffffffffn; for (const k of is.slice(0, 4)) head = head * 31 + x.image[at + k] & 0xffff;
  return { at, len, wild, sum, head };
}
const LENGTHS = [32, 48, 64];
function clues(x, r, callers) {
  const out = [], take = (at, len, more) => { const c = clue(x, at, len); if (c) out.push({ ...c, ...more }); return !!c; }, gap = (p) => x.image[p] === 0xcc && x.image[p - 1] === 0xcc;
  if (inText(x, r)) { // not past the function's own ends: its neighbours may be elsewhere in the other one
    let lo = r, hi = r + 1; while (r - lo < 0x600 && !gap(lo - 1) && !begins(x, callers, lo)) lo--; while (hi - r < 0x600 && !gap(hi + 1) && !begins(x, callers, hi)) hi++;
    for (let step = 0; step < 24 && out.length < 4; step++) { const at = r + (step & 1 ? -1 : 1) * Math.ceil(step / 2) * 0x28; for (const n of LENGTHS) if (at >= lo && at + n <= hi && take(at, n, { kind: CODE, off: r - at })) break; }
    const own = out.length;
    let first = r, last = r + 1; while (r - first < 0x600 && !gap(first - 1)) first--; while (last - r < 0x600 && !gap(last + 1)) last++;
    for (let step = 0, n = 0; step < 24 && n < 4; step++) { const at = r + (step & 1 ? -1 : 1) * Math.ceil(step / 2) * 0x28; if (out.some((c) => c.at === at)) { n++; continue; } for (const len of LENGTHS) if (at >= first && at + len <= last && take(at, len, { kind: NEXT, off: r - at })) { n++; break; } }
    const most = out.length + 5; const from = callers.get(r) ?? []; for (let k = 0; k < from.length && k < 40 && out.length < most; k++) for (const n of LENGTHS) if (take(from[k] - (n >> 1), n, { kind: CALL, off: n >> 1 })) break;
  } else { const data = x.sections[1], to = x.fix.has(r) ? x.image.readUInt32LE(r) - x.base : 0, at = (x.refs.get(to) ?? []).filter((s) => s >= data.rva && s < data.rva + data.size); // a pointer to a function the mod knows, with no other like it
    if (to && at.length === 1 && inText(x, to) && used().includes(to + BASE)) out.push({ at: to, kind: ONLY, len: 0, off: 0, head: 0, wild: 0n, sum: 0n }); const extra = out.length;
    for (let d = 0; d <= (out.length > extra ? 0x40 : 0x600) && out.length < 3 + extra; d += 4) { const all = (x.refs.get(r - d) ?? []).filter((s) => inText(x, s)); for (let k = 0; k < all.length && k < 60 && out.length < 5 + extra; k++) for (const n of LENGTHS) if (take(all[k] - (n >> 1), n, { kind: DATA, off: n >> 1, add: d })) break; } }
  return out;
}
/** As another build might be: functions pushed about by padding, or missing. Gives the image as Windows loads it, and where a place went. */
export function shuffled(file, seed) {
  const x = open(fs.readFileSync(file)), T = x.text, cuts = [T.rva], callers = calls(x); for (let p = T.rva + 16; p < T.rva + T.size; p += 16) if (begins(x, callers, p)) cuts.push(p); const next = () => (seed = Math.imul(seed, 1103515245) + 12345 & 0x7fffffff) >> 12;
  const keep = new Set(); for (const a of used()) { let lo = 0, hi = cuts.length - 1; while (lo < hi) { const m = lo + hi + 1 >> 1; if (cuts[m] <= a - BASE) lo = m; else hi = m - 1; } for (let k = -3; k < 4; k++) keep.add(lo + k); }
  let add = 0; const lost = new Set(), moved = cuts.map((c, k) => { const n = next(), size = (cuts[k + 1] ?? c) - c; const m = add; if (k && !(n % 40) && add < 0x1c00) { add += 16 * (1 + (n >> 6 & 7)); return add; } if (!keep.has(k) && size <= 0x100 && !(n % 23) && add > -0x1c00) { lost.add(k); add -= size; } return m; });
  const more = 0x3000, map = (r) => { if (r < T.rva) return r; if (r >= T.rva + T.size) return r + more; let lo = 0, hi = cuts.length - 1; while (lo < hi) { const m = lo + hi + 1 >> 1; if (cuts[m] <= r) lo = m; else hi = m - 1; } return r + moved[lo]; };
  const image = Buffer.alloc(x.image.length + more, 0xcc), end = T.rva + T.size; x.image.copy(image, 0, 0, T.rva); cuts.forEach((c, k) => { if (!lost.has(k)) x.image.copy(image, c + moved[k], c, cuts[k + 1] ?? end); }); x.image.copy(image, end + more, end);
  const gone = (r) => { if (!inText(x, r)) return false; let lo = 0, hi = cuts.length - 1; while (lo < hi) { const m = lo + hi + 1 >> 1; if (cuts[m] <= r) lo = m; else hi = m - 1; } return lost.has(lo); };
  for (let p = T.rva; p < end - 6; p++) { const j = jump(x, p); if (j && !gone(p)) image.writeInt32LE(map(j + 4 + x.image.readInt32LE(j)) - map(j) - 4, map(j)); }
  const names = []; for (const p of x.fix) if (!gone(p)) { image.writeUInt32LE(map(x.image.readUInt32LE(p) - x.base) + x.base >>> 0, map(p)); names.push(map(p)); }
  const pe = image.readUInt32LE(60), s = pe + 24 + image.readUInt16LE(pe + 20); image.writeUInt32LE(image.length, pe + 80); image.writeUInt32LE(T.size + more, s + 8); for (let k = 1; k < x.sections.length; k++) image.writeUInt32LE(x.sections[k].rva + more, s + k * 40 + 12);
  return { image, names, map: (a) => map(a - BASE) + BASE, range: [Math.min(...moved), Math.max(...moved)] };
}
export function write() {
  const x = open(fs.readFileSync(steam)), callers = calls(x), rows = []; let few = 0;
  for (const a of used()) { const all = clues(x, a - BASE, callers); if (all.length < 2) { few++; console.log(`${all.length} clues for ${a.toString(16)}`); } for (const c of all) rows.push(`  {0x${a.toString(16)}, 0x${c.at.toString(16)}, ${c.kind}, ${c.len}, ${c.off}, ${c.add ?? 0}, 0x${c.head.toString(16)}, 0x${c.wild.toString(16)}ull, 0x${c.sum.toString(16)}ull},`); }
  fs.writeFileSync(beside('find.inc'), `// Made by mod/find.mjs.\n${rows.join('\n')}\n`); console.log(`${rows.length} clues, ${few} places with fewer than 2`);
}
if (process.argv[1]?.endsWith('find.mjs')) write();

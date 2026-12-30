// node mod/known.mjs [exe]   writes mod/src/known.inc: how the mod recognises the places in the game it uses, also in an exe that other mods have patched.
// Run it on an untouched Steam exe whenever bridge.cpp uses another address. Only hashes are kept, none of the game's code.
import fs from 'node:fs'; import path from 'node:path'; import { createHash } from 'node:crypto'; import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), main = process.argv[1]?.endsWith('known.mjs'), file = (main && process.argv[2]) || 'C:/Program Files (x86)/Steam/steamapps/common/Rayman Legends/Rayman Legends.exe', b = fs.readFileSync(file), BASE = 0x400000, SIZE = 32;
if (createHash('sha256').update(b).digest('hex') !== '06e22bc46cde3af82ce0715018d63be8aa19b349a9125fce4f3c8cd149d1a9a2') throw new Error('this exe is not the untouched one');
const pe = b.readUInt32LE(60), first = pe + 24 + b.readUInt16LE(pe + 20), sections = Array.from({ length: b.readUInt16LE(pe + 6) }, (_, i) => { const s = first + i * 40; return { name: b.toString('latin1', s, s + 8).replace(/\0+$/, ''), rva: b.readUInt32LE(s + 12), raw: b.readUInt32LE(s + 16), at: b.readUInt32LE(s + 20), size: b.readUInt32LE(s + 8) }; });
const image = Buffer.alloc(b.readUInt32LE(pe + 80)); for (const s of sections) b.copy(image, s.rva, s.at, s.at + Math.min(s.raw, s.size));
const fix = new Set(), refs = new Map(), end = b.readUInt32LE(pe + 164); for (let p = b.readUInt32LE(pe + 160), stop = p + end; p < stop;) { const page = image.readUInt32LE(p), n = image.readUInt32LE(p + 4); if (!n) break; for (let k = 8; k < n; k += 2) { const e = image.readUInt16LE(p + k); if (e >> 12 === 3) { const at = page + (e & 0xfff), to = image.readUInt32LE(at); fix.add(at); if (!refs.has(to)) refs.set(to, []); refs.get(to).push(at); } } p += n; }
const text = sections.find((s) => s.name === '.text'), inText = (rva) => rva >= text.rva && rva < text.rva + text.size;
export const source = process.env.PLACES_OF ?? path.join(here, 'src/bridge.cpp'), beside = (f) => path.join(path.dirname(source), f); // the modding API has its own source and lists: see api/places.mjs
/** The addresses in the source, and how some of them are made there. */
export const used = () => { const src = fs.readFileSync(source, 'utf8').replace(/DATA(_END)? = 0x\w+/g, '').replace('0xe13b38 - 0xd97490', '0xe13b5c 0xe13b60'), all = new Set(); for (const [t] of src.matchAll(/\b0x[0-9a-f]{6}\b/g)) { const n = +t; if (n >= 0x401000 && n < 0xf0a000) all.add(n); } return [...all].sort((x, y) => x - y); };
function sample(rva) { // the same sum as in known.cpp
  let mask = 0n, h = 0xcbf29ce484222325n; for (let k = 0; k < SIZE + 3; k++) if (fix.has(rva - 3 + k)) mask |= 1n << BigInt(k);
  const w = image.subarray(rva, rva + SIZE); if (new Set(w).size < 8) return null; // filler says nothing
  for (const c of w) h = (h ^ BigInt(c)) * 0x100000001b3n & 0xffffffffffffffffn; return [rva, mask, h];
}
const out = []; for (const a of used()) {
  const rva = a - BASE, w = []; const add = (r) => { if (w.length < 8 && !w.some((x) => Math.abs(x[0] - r) < SIZE)) { const s = sample(r); if (s) w.push(s); } };
  if (inText(rva)) for (const d of [0, 0x40, -0x40, 0x100, -0x100, 0x400, -0x400, 0x1000, -0x1000, 0x80, -0x80]) add(rva + d);
  else { const r = (refs.get(a) ?? []).filter((x) => inText(x)); for (let k = 0; k < Math.min(6, r.length); k++) add(r[Math.floor(k * r.length / Math.min(6, r.length))] - 14); if (sections[1].rva <= rva && rva < sections[1].rva + sections[1].size) for (const d of [4, -SIZE, 0x40, -0x60, 0x80, -0xa0]) add(rva + d); }
  if ((main || process.env.PLACES_OF) && w.length < 3) console.log(`only ${w.length} for ${a.toString(16)}`); out.push(`  {0x${a.toString(16)}, {${w.map(([r, m, h]) => `{0x${r.toString(16)}, 0x${m.toString(16)}ull, 0x${h.toString(16)}ull}`).join(', ')}}},`);
}
export const known = () => { fs.writeFileSync(beside('known.inc'), `// Made by mod/known.mjs.\n${out.join('\n')}\n`); console.log(`${out.length} places`); }; if (main) known();
export { file }; if (main) import('./find.mjs').then((m) => m.write());

// node mod/where.mjs log.txt [--add]   finds the places that the mod missed in somebody's version of the game, from their LevelEditor\log.txt alone.
// The log has a few bytes of their game around where each lost place should be. They are compared with the same code in the untouched Steam exe. --add writes what was found to mod/src/builds.inc, then build the mod again.
import fs from 'node:fs'; import path from 'node:path'; import { fileURLToPath } from 'node:url'; import { open, jump } from './find.mjs'; import { file as steam } from './known.mjs';
const here = path.dirname(fileURLToPath(import.meta.url)), BASE = 0x400000, BEFORE = 24, AFTER = 56; let game;
/** Where the code around a place of the Steam version is in some bytes, and how much of it is the same. */
function fit(x, rva, bytes) {
  const from = rva - BEFORE, n = BEFORE + AFTER, wild = new Set(); for (let p = from - 6; p < rva + AFTER; p++) { const at = x.fix.has(p) ? p : jump(x, p); if (at) for (let k = 0; k < 4; k++) wild.add(at + k); }
  const is = []; for (let k = 0; k < n; k++) if (!wild.has(from + k)) is.push(k); let best = { same: -1 }, next = -1;
  for (let p = -BEFORE; p + n <= bytes.length + AFTER / 2; p++) { let same = 0, of = 0; for (const k of is) if (p + k >= 0 && p + k < bytes.length) { of++; same += bytes[p + k] === x.image[from + k]; } if (of < is.length / 2) continue; same /= of; if (same > best.same) { next = best.same; best = { same, at: p + BEFORE }; } else if (same > next) next = same; }
  let twin = 0; for (let d = -512; d <= 512; d++) { if (Math.abs(d) < 8) continue; let same = 0; for (const k of is) same += x.image[from + d + k] === x.image[from + k]; twin = Math.max(twin, same / is.length); } // code beside it that looks the same: the log may show that one and not the right one
  return { ...best, next, twin };
}
/** `places`: our address and theirs, where the clues agree. `notes`: every clue, for reading. */
export function solve(log) {
  const x = game ??= open(fs.readFileSync(steam)), votes = new Map(), notes = [], [, built, size] = log.match(/this exe was built at ([0-9a-f]+), size ([0-9a-f]+)/) ?? [];
  for (const m of log.matchAll(/look ([0-9a-f]+) (\d) ([0-9a-f]+) (-?\d+) ([0-9a-f]+) ([0-9a-f]+):([0-9a-f]+)/g)) {
    const [address, kind, spot, add, base, from] = [1, 2, 3, 4, 5, 6].map((k) => parseInt(m[k], k === 2 || k === 4 ? 10 : 16)), bytes = Buffer.from(m[7], 'hex'), f = fit(x, spot - BASE, bytes), sure = f.same >= .9 && f.same - f.next >= .15 && f.same > f.twin + .02; let there = 0;
    if (f.at >= 0 && f.at + 4 <= bytes.length) there = kind === 0 ? from + f.at : kind === 1 ? (bytes.readUInt32LE(f.at) - base + BASE + add) >>> 0 : (from + f.at + 4 + bytes.readInt32LE(f.at)) >>> 0;
    const end = BASE + (parseInt(size, 16) || x.image.length + 0x8000), before = f.at > 1 ? [bytes[f.at - 1], bytes[f.at - 2]] : [0, 0]; if (there < BASE + 0x1000 || there >= end || (kind === 2 && before[0] !== 0xe8 && before[0] !== 0xe9 && before[1] !== 0x0f)) there = 0; // no such place
    notes.push(`${address.toString(16)}  ${['its own code', 'code that names it', 'a call to it'][kind]}: ${Math.round(f.same * 100)}% alike (next best ${Math.round(Math.max(0, f.next) * 100)}%)${there ? `, so at ${there.toString(16)}` : ''}${sure ? '' : ', not sure'}`);
    if (!votes.has(address)) votes.set(address, []); if (there && (sure || f.same >= .9)) votes.get(address).push(sure ? there : -there); // one that is nearly sure can only object
  }
  const places = new Map(), open_ = []; for (const [a, v] of votes) if (v.some((t) => t > 0) && v.every((t) => Math.abs(t) === Math.abs(v[0]))) places.set(a, Math.abs(v[0])); else open_.push(a);
  return { places, open: open_, notes, built: parseInt(built, 16) || 0, size: parseInt(size, 16) || 0 };
}
if (process.argv[1]?.endsWith('where.mjs')) {
  const s = solve(fs.readFileSync(process.argv[2], 'utf8')); for (const n of s.notes) console.log(n); if (!s.notes.length) console.log('This log names no lost places.');
  for (const [a, t] of s.places) console.log(`FOUND ${a.toString(16)} at ${t.toString(16)}`); for (const a of s.open) console.log(`OPEN  ${a.toString(16)}: look at the lines above`);
  if (process.argv.includes('--add') && s.places.size) { if (!s.built || !s.size) throw new Error('the log does not say which build this is'); const file = path.join(here, 'src/builds.inc'), rows = [...s.places].map(([a, t]) => `  {0x${s.built.toString(16)}, 0x${s.size.toString(16)}, 0x${a.toString(16)}, 0x${t.toString(16)}},`), old = fs.readFileSync(file, 'utf8'), more = rows.filter((r) => !old.includes(r)); fs.writeFileSync(file, old.replace(/\n*$/, '\n') + more.map((r) => r + '\n').join('')); console.log(`${more.length} added to mod/src/builds.inc. Build the mod again.`); }
}

// Makes relay/looks.tsv: how big everything in the main palette is, and the colours of ground, for the small level pictures.
//   node tools/make_looks.mjs <log.txt of a test build after "pictures"> <pictures.png> <pictures.txt>
// Only adds things that are not there yet, at the end, and changes no other line: stored pictures name things by line.
import fs from 'node:fs';
import zlib from 'node:zlib';
const [log, png, list] = process.argv.slice(2), b = fs.readFileSync(png); let p = 8, w, h, type; const parts = [];
while (p < b.length) { const n = b.readUInt32BE(p), t = b.toString('latin1', p + 4, p + 8), d = b.subarray(p + 8, p + 8 + n); if (t === 'IHDR') { w = d.readUInt32BE(0); h = d.readUInt32BE(4); type = d[9]; } else if (t === 'IDAT') parts.push(d); p += n + 12; }
const raw = zlib.inflateSync(Buffer.concat(parts)), c = type === 6 ? 4 : 3, px = Buffer.alloc(w * h * c);
for (let y = 0, q = 0; y < h; y++) { const f = raw[q++]; for (let x = 0; x < w * c; x++, q++) { const o = y * w * c + x, l = x >= c ? px[o - c] : 0, u = y ? px[o - w * c] : 0, ul = x >= c && y ? px[o - w * c - c] : 0, e = l + u - ul; px[o] = raw[q] + (f === 1 ? l : f === 2 ? u : f === 3 ? (l + u) >> 1 : f === 4 ? (Math.abs(e - l) <= Math.abs(e - u) && Math.abs(e - l) <= Math.abs(e - ul) ? l : Math.abs(e - u) <= Math.abs(e - ul) ? u : ul) : 0); } }
const PAPER = [0xff, 0xd5, 0x96], at = (n, x, y) => { const o = ((Math.floor(n / 16) * 96 + y) * w + n % 16 * 96 + x) * c; return [...px.subarray(o, o + 3)]; }, bare = (v) => v.reduce((s, k, i) => s + Math.abs(k - PAPER[i]), 0) < 45;
const mean = (a) => a.length ? a.reduce((s, v) => s.map((k, i) => k + v[i]), [0, 0, 0]).map((k) => Math.round(k / a.length).toString(16).padStart(2, '0')).join('') : '';
const cell = new Map(fs.readFileSync(list, 'utf8').trim().split('\n').map((l) => l.trim().split(/ (.*)/)).map(([n, r]) => [r, Number(n)])), sizes = new Map([...fs.readFileSync(log, 'utf8').matchAll(/LOOK\t(.*)/g)].map((m) => { const [r, ...v] = m[1].trim().split('\t'); return [r, v.map(Number)]; }));
const file = new URL('../relay/looks.tsv', import.meta.url), was = fs.existsSync(file) ? fs.readFileSync(file, 'utf8').trimEnd().split('\n') : [], known = new Set(was.map((l) => l.split('\t')[0]));
const lines = fs.readFileSync(new URL('../mod/catalog.tsv', import.meta.url), 'utf8').split('\n').map((l) => l.split('\t')).filter((r) => r[1] && !known.has(r[3])).map(([kind, group, name, ref]) => {
  const n = cell.get(ref), s = sizes.get(ref); if (n === undefined || !s || group === 'Light and fog' || /Invisible|Deadly/.test(name)) return [ref, '-'].join('\t');
  if (kind !== 'G' && kind !== 'L') return [ref, 'o', ...s].join('\t');
  const middle = [], rim = [], all = []; for (let x = 20; x < 76; x++) { for (let y = 40; y < 58; y++) { const v = at(n, x, y); if (!bare(v)) middle.push(v); } for (let y = 0, k = 0; y < 96; y++) { const v = at(n, x, y); if (bare(v)) continue; all.push(v); if (k++ > 1 && k < 6) rim.push(v); } }
  return [ref, 'g', ...s, middle.length > 500 ? mean(middle) : '', mean(middle.length > 500 ? rim : all)].join('\t');
});
fs.writeFileSync(file, [...was, ...lines].join('\n') + '\n');
console.log(was.length, 'things were there already,', lines.length, 'added at the end,', lines.filter((l) => l.endsWith('\t-')).length, 'without a picture');

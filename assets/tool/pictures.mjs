// Scenery for the marketplace from a plain .png: a texture of the game's kind, and the files that make it a piece of scenery. mod/src/picture.cpp does the same on a player's own PC.
import fs from 'node:fs'; import zlib from 'node:zlib';
import { finish, gameFiles, LIMITS, readZip, Refused, things } from './pack.mjs'; import { callIt, isSound } from './sounds.mjs'; import { readScene } from '../../src/scene/index.mjs'; import { stringId } from '../../src/scene/stringid.mjs';
const no = (t) => { throw new Refused(t); };
export const SIDE = 2048, SMALL = 64, WORK = 80e6; // longest and shortest side of a texture; how many of its points one upload may have
export const isPicture = (n) => /\.png$/i.test(n) && !/(^|\/)(__MACOSX\/|\.)/.test(n);
/** Where the scenery of an asset is. Levels look for it there, so this can never change. */
export const pictureFiles = (id) => ({ tga: `world/pictures/${id}.tga`, fcg: `world/pictures/${id}.fcg`, isc: `world/pictures/${id}.isc` });

/** { w, h, px }: red, green, blue and alpha, 8 bits each. Null if it is no .png or damaged. */
export function readPng(b) {
  if (b.length < 33 || b.toString('latin1', 0, 8) !== '\x89PNG\r\n\x1a\n' || b.toString('latin1', 12, 16) !== 'IHDR') return null; const w = b.readUInt32BE(16), h = b.readUInt32BE(20), depth = b[24], type = b[25], laced = b[28], parts = { 0: 1, 2: 3, 3: 1, 4: 2, 6: 4 }[type];
  if (!parts || b[26] || b[27] || laced > 1 || ![1, 2, 4, 8, 16].includes(depth) || (depth < 8 && type !== 0 && type !== 3) || (depth === 16 && type === 3) || !w || !h) return null; if (w > 8192 || h > 8192 || w * h > 4e7) return { w, h, px: null };
  const data = []; let table = null, clear = null; for (let p = 8; p + 12 <= b.length;) { const n = b.readUInt32BE(p), kind = b.toString('latin1', p + 4, p + 8), d = b.subarray(p + 8, p + 8 + n); if (p + 12 + n > b.length) return null; if (kind === 'IDAT') data.push(d); else if (kind === 'PLTE') table = d; else if (kind === 'tRNS') clear = d; else if (kind === 'IEND') break; p += 12 + n; } if (type === 3 && !table) return null;
  const bits = depth * parts, step = Math.max(1, bits >> 3), row = (n) => Math.ceil((n * bits) / 8), passes = (laced ? [[0, 0, 8, 8], [4, 0, 8, 8], [0, 4, 4, 8], [2, 0, 4, 4], [0, 2, 2, 4], [1, 0, 2, 2], [0, 1, 1, 2]] : [[0, 0, 1, 1]]).map(([x, y, dx, dy]) => ({ x, y, dx, dy, w: Math.ceil((w - x) / dx), h: Math.ceil((h - y) / dy) })).filter((p) => p.w > 0 && p.h > 0), all = passes.reduce((n, p) => n + (row(p.w) + 1) * p.h, 0);
  let raw; try { raw = zlib.inflateSync(Buffer.concat(data), { maxOutputLength: all + 65536 }); } catch { return null; } if (raw.length < all) return null; const px = Buffer.alloc(w * h * 4), top = (1 << depth) - 1, key = clear && type !== 3 && clear.length >= 2 * parts && type < 4 ? Array.from({ length: parts }, (_, k) => clear.readUInt16BE(2 * k)) : null; let at = 0;
  for (const p of passes) {
    const n = row(p.w); let up = Buffer.alloc(n); for (let y = 0; y < p.h; y++) {
      const how = raw[at++], l = raw.subarray(at, at + n); at += n; if (how > 4) return null;
      for (let k = 0; k < n; k++) { const a = k >= step ? l[k - step] : 0, u = up[k], c = k >= step ? up[k - step] : 0; let add = 0; if (how === 1) add = a; else if (how === 2) add = u; else if (how === 3) add = (a + u) >> 1; else if (how === 4) { const q = a + u - c, i = Math.abs(q - a), j = Math.abs(q - u), m = Math.abs(q - c); add = i <= j && i <= m ? a : j <= m ? u : c; } l[k] = l[k] + add; } up = l;
      for (let x = 0; x < p.w; x++) {
        const o = ((p.y + y * p.dy) * w + p.x + x * p.dx) * 4, v = (k) => (depth === 8 ? l[x * parts + k] : depth === 16 ? l.readUInt16BE((x * parts + k) * 2) : (l[(x * depth) >> 3] >> (8 - depth - ((x * depth) & 7))) & top), to8 = (q) => (depth === 8 ? q : depth === 16 ? Math.round(q / 257) : Math.round((q * 255) / top));
        if (type === 3) { const c = v(0); if (c * 3 + 2 >= table.length) return null; px[o] = table[c * 3]; px[o + 1] = table[c * 3 + 1]; px[o + 2] = table[c * 3 + 2]; px[o + 3] = clear && c < clear.length ? clear[c] : 255; continue; }
        const grey = parts < 3, r = v(0), g = grey ? r : v(1), c = grey ? r : v(2); px[o] = to8(r); px[o + 1] = to8(g); px[o + 2] = to8(c); px[o + 3] = type >= 4 ? to8(v(parts - 1)) : key && r === key[0] && (grey || (g === key[1] && c === key[2])) ? 0 : 255;
      }
    }
  } return { w, h, px };
}
/** A side of the texture for so many points: textures have sides of 64, 128, 256... */
export const side = (n) => Math.min(SIDE, Math.max(SMALL, 2 ** Math.ceil(Math.log2(n) - .25)));
/** How large it stands in a level: 100 points are one unit, which makes it as sharp as the game's own, but never tiny or huge. */
export const units = (w, h) => { const most = Math.max(w, h) / 100, k = Math.min(8, Math.max(1, most)) / most / 100; return [w * k, h * k]; };
/** Colours times alpha, 0 to 1, at another size. */
function sized({ w, h, px }, W, H) {
  const weigh = (from, to) => { const k = from / to, r = Math.max(1, k); return Array.from({ length: to }, (_, n) => { const c = (n + .5) * k - .5, l = []; let all = 0; for (let q = Math.ceil(c - r); q <= Math.floor(c + r); q++) { const v = 1 - Math.abs(q - c) / r; if (v > 0) { l.push([Math.min(from - 1, Math.max(0, q)), v]); all += v; } } for (const e of l) e[1] /= all; return l; }); };
  const across = weigh(w, W), down = weigh(h, H), mid = new Float32Array(W * h * 4), out = new Float32Array(W * H * 4);
  for (let y = 0; y < h; y++) for (let x = 0; x < W; x++) { let r = 0, g = 0, b = 0, a = 0; for (const [q, v] of across[x]) { const o = (y * w + q) * 4, t = (px[o + 3] / 255) * v; r += (px[o] / 255) * t; g += (px[o + 1] / 255) * t; b += (px[o + 2] / 255) * t; a += t; } const o = (y * W + x) * 4; mid[o] = r; mid[o + 1] = g; mid[o + 2] = b; mid[o + 3] = a; }
  for (let y = 0; y < H; y++) for (const [q, v] of down[y]) { let i = q * W * 4, o = y * W * 4; for (const end = o + W * 4; o < end; o++, i++) out[o] += mid[i] * v; } return out;
}
const into565 = (r, g, b) => { const q = (v, n) => Math.floor(Math.min(1, Math.max(0, v)) * n + .5); return (q(r, 31) << 11) | (q(g, 63) << 5) | q(b, 31); }, apart = (r, g, b) => r * r * .9 + g * g * 1.6 + b * b * .5;
/** One 4x4 block of DXT5, like block() in mod/src/canvas.cpp. */
function block(c, out, o) {
  let low = 1, high = 0; for (let i = 3; i < 64; i += 4) { low = Math.min(low, c[i]); high = Math.max(high, c[i]); } const a0 = Math.floor(high * 255 + .5), a1 = Math.floor(low * 255 + .5); out[o] = a0; out[o + 1] = a1;
  if (a0 > a1) { const s = []; for (let i = 0; i < 16; i++) { const k = Math.min(7, Math.max(0, Math.floor(((a0 - c[4 * i + 3] * 255) * 7) / (a0 - a1) + .5))); s.push(k === 0 ? 0 : k === 7 ? 1 : k + 1); } for (let n = 0; n < 2; n++) { let v = 0; for (let i = 0; i < 8; i++) v |= s[8 * n + i] << (3 * i); out[o + 2 + 3 * n] = v; out[o + 3 + 3 * n] = v >> 8; out[o + 4 + 3 * n] = v >> 16; } }
  let a = 0, b = 0, most = -1; for (let i = 4; i < 64; i += 4) for (let j = 0; j < i; j += 4) { const d = apart(c[i] - c[j], c[i + 1] - c[j + 1], c[i + 2] - c[j + 2]) * Math.min(c[i + 3] + .1, c[j + 3] + .1); if (d > most) { most = d; a = i; b = j; } }
  const mix = (i, j) => into565(c[i] + (c[j] - c[i]) * .04, c[i + 1] + (c[j + 1] - c[i + 1]) * .04, c[i + 2] + (c[j + 2] - c[i + 2]) * .04); let p = mix(a, b), q = mix(b, a); if (p < q) [p, q] = [q, p]; let pick = 0;
  if (p !== q) { const of = (v) => [(v >> 11) / 31, ((v >> 5) & 63) / 63, (v & 31) / 31], u = of(p), v = of(q), four = [u, v, u.map((x, k) => x + (v[k] - x) / 3), u.map((x, k) => x + ((v[k] - x) * 2) / 3)]; for (let i = 0; i < 16; i++) { let best = 0, near = 9; for (let k = 0; k < 4; k++) { const d = apart(c[4 * i] - four[k][0], c[4 * i + 1] - four[k][1], c[4 * i + 2] - four[k][2]); if (d < near) { near = d; best = k; } } pick |= best << (2 * i); } }
  out.writeUInt16LE(p, o + 8); out.writeUInt16LE(q, o + 10); out.writeUInt32LE(pick >>> 0, o + 12);
}
/** The colours without their alpha. See-through places take the colour next to them, or edges get a dark rim when the game smooths them. */
function flatten(c, w, h) {
  const n = w * h, f = new Float32Array(n * 4), known = new Uint8Array(n), edge = []; for (let i = 0; i < n; i++) { const o = 4 * i, a = c[o + 3]; f[o + 3] = a; if (a > .02) { f[o] = c[o] / a; f[o + 1] = c[o + 1] / a; f[o + 2] = c[o + 2] / a; known[i] = 1; } }
  const around = (i, go) => { const x = i % w, y = (i - x) / w; for (let j = Math.max(0, y - 1); j <= Math.min(h - 1, y + 1); j++) for (let k = Math.max(0, x - 1); k <= Math.min(w - 1, x + 1); k++) go(j * w + k); }; const asked = new Uint8Array(n); for (let i = 0; i < n; i++) if (!known[i]) { let by = 0; around(i, (q) => { by |= known[q]; }); if (by) { edge.push(i); asked[i] = 1; } }
  for (let pass = 0, now = edge; pass < 8 && now.length; pass++) { const next = [], got = new Float32Array(now.length * 3); now.forEach((i, e) => { let r = 0, g = 0, b = 0, m = 0; around(i, (q) => { if (known[q]) { r += f[4 * q]; g += f[4 * q + 1]; b += f[4 * q + 2]; m++; } }); got[3 * e] = r / m; got[3 * e + 1] = g / m; got[3 * e + 2] = b / m; }); now.forEach((i, e) => { f[4 * i] = got[3 * e]; f[4 * i + 1] = got[3 * e + 1]; f[4 * i + 2] = got[3 * e + 2]; known[i] = 1; }); for (const i of now) around(i, (q) => { if (!known[q] && !asked[q]) { asked[q] = 1; next.push(q); } }); now = next; } return f;
}
/** The texture as the game loads it, like Canvas::cook() in the mod: DXT5 with smaller copies. */
export function cookPicture(p) {
  const W = side(p.w), H = side(p.h); let c = sized(p, W, H), w = W, h = H; const parts = []; for (;;) {
    const f = flatten(c, w, h), d = Buffer.alloc(Math.max(1, w >> 2) * Math.max(1, h >> 2) * 16), s = new Float32Array(64); let at = 0; for (let y = 0; y < h; y += 4) for (let x = 0; x < w; x += 4) { for (let i = 0; i < 16; i++) { const o = (Math.min(h - 1, y + (i >> 2)) * w + Math.min(w - 1, x + (i & 3))) * 4; for (let k = 0; k < 4; k++) s[4 * i + k] = f[o + k]; } block(s, d, at); at += 16; } parts.push(d); if (w === 1 && h === 1) break;
    const hw = Math.max(1, w >> 1), hh = Math.max(1, h >> 1), sx = w / hw, sy = h / hh, half = new Float32Array(hw * hh * 4); for (let y = 0; y < hh; y++) for (let x = 0; x < hw; x++) for (let k = 0; k < 4; k++) { let v = 0; for (let j = 0; j < sy; j++) for (let i = 0; i < sx; i++) v += c[((y * sy + j) * w + x * sx + i) * 4 + k]; half[(y * hw + x) * 4 + k] = v / (sx * sy); } c = half; w = hw; h = hh;
  }
  const dds = Buffer.alloc(128), head = Buffer.alloc(0x34); dds.write('DDS '); [124, 0xa1007, H, W, W * H, 1, parts.length].forEach((v, k) => dds.writeUInt32LE(v, 4 + 4 * k)); dds.writeUInt32LE(32, 76); dds.writeUInt32LE(4, 80); dds.write('DXT5', 84); dds.writeUInt32LE(0x401008, 108); const n = 128 + parts.reduce((a, d) => a + d.length, 0);
  head.writeUInt32BE(13, 0); head.write('TEX', 4); head.writeUInt32BE(0x34, 8); head.writeUInt32BE(n, 12); head.writeUInt16BE(W, 16); head.writeUInt16BE(H, 18); head.writeUInt16BE(1, 20); head[22] = 0x18; head[23] = 1; head.writeUInt32BE(n, 24); head.writeUInt32BE(0x10000, 32); head.writeUInt32BE(0xcccc, 44); head.writeUInt32BE(0x10203, 48); return Buffer.concat([head, dds, ...parts]);
}
const u32 = (v) => { const b = Buffer.alloc(4); b.writeUInt32BE(v >>> 0); return b; }, real = (v) => { const b = Buffer.alloc(4); b.writeFloatBE(v); return b; }, called = (p) => { const c = p.lastIndexOf('/') + 1; return Buffer.concat([u32(c), Buffer.from(p.slice(0, c)), u32(p.length - c), Buffer.from(p.slice(c)), u32(stringId(p))]); };
/** Fills the gaps of picture.json. */
function filled(text, gaps) { const out = []; for (let p = 0; p < text.length;) { const g = gaps[text[p]]; if (g) { out.push(g); p++; } else if (text[p] === 'z') { out.push(Buffer.alloc(parseInt(text.slice(p + 1, p + 3), 16))); p += 3; } else { out.push(Buffer.from(text.slice(p, p + 2), 'hex')); p += 2; } } return Buffer.concat(out); }
let form; /** The files that make a texture a piece of scenery of this size. */
export function sceneryOf(id, [w, h]) { form ??= JSON.parse(fs.readFileSync(new URL('./picture.json', import.meta.url))); const f = pictureFiles(id), gaps = { T: called(f.tga), F: called(f.fcg), W: real(w), H: real(h), R: real(w / 2), U: real(h / 2), L: real(-w / 2), D: real(-h / 2), K: u32(stringId(f.tga)) }; return { style: filled(form.style, gaps), scene: filled(form.scene, gaps), outline: filled(form.outline, gaps) }; }

/** The pictures of an upload, each an asset of its own, in the same shape as buildAll() of pack.mjs gives. With cooked files in the zip they are only what those were made from, or show what they look like. */
export function picturesOf(zip, info, taken = new Set(), game = gameFiles()) {
  const top = readZip(zip), names = [...top.keys()], cooked = names.some((n) => /\.(ckd|ipk)$/i.test(n)), all = cooked ? [] : names.filter(isPicture).sort(); if (all.length > LIMITS.bulk) no(`There are ${all.length} pictures in it. Up to ${LIMITS.bulk} can come in one zip.`); const many = all.length > 1 || names.some(isSound); let work = 0;
  return all.map((path) => {
    const { id, name } = many ? callIt(path, info, taken, 'Picture') : info, p = readPng(top.get(path)()); if (!p) no(`"${name}" cannot be read. Save it again as .png.`); if (!p.px) no(`"${name}" is too large: ${p.w} x ${p.h}. ${SIDE} x ${SIDE} is the most that is used.`); let seen = false; for (let k = 3; k < p.px.length && !seen; k += 4) seen = p.px[k] > 5; if (!seen) no(`"${name}" is see-through everywhere.`);
    if ((work += side(p.w) * side(p.h)) > WORK) no('These are too many large pictures for one zip. Send them in several.'); const f = pictureFiles(id), s = sceneryOf(id, units(p.w, p.h)), files = new Map([[f.tga, cookPicture(p)], [f.fcg, s.style], [f.isc, s.scene]]), list = things(readScene(s.scene), `${f.isc}#`, new Set(files.keys()), game); list[0].name = name;
    return { id, name, ...finish(files, [() => s.outline], { id, name }, list, { replaced: [], left: [], broken: [], missing: [], unused: [] }) };
  });
}

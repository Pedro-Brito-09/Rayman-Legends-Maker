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
export function cookPicture(p, alone = false) {
  const part = (c, i, j) => { if (Math.min(c[i * 4 + 3], c[j * 4 + 3]) < .5) { c.fill(0, i * 4, i * 4 + 4); c.fill(0, j * 4, j * 4 + 4); } }; // alone: it is not repeated, so nothing of one side may show at the other
  const W = p.ready?.W ?? side(p.w), H = p.ready?.H ?? side(p.h); let c = p.ready?.c ?? sized(p, W, H), w = W, h = H; const parts = []; for (;;) {
    if (alone && w >= 8 && h >= 8) { for (let y = 0; y < h; y++) part(c, y * w, y * w + w - 1); for (let x = 0; x < w; x++) part(c, x, (h - 1) * w + x); }
    const f = flatten(c, w, h), d = Buffer.alloc(Math.max(1, w >> 2) * Math.max(1, h >> 2) * 16), s = new Float32Array(64); let at = 0; for (let y = 0; y < h; y += 4) for (let x = 0; x < w; x += 4) { for (let i = 0; i < 16; i++) { const o = (Math.min(h - 1, y + (i >> 2)) * w + Math.min(w - 1, x + (i & 3))) * 4; for (let k = 0; k < 4; k++) s[4 * i + k] = f[o + k]; } block(s, d, at); at += 16; } parts.push(d); if (w === 1 && h === 1) break;
    const hw = Math.max(1, w >> 1), hh = Math.max(1, h >> 1), sx = w / hw, sy = h / hh, half = new Float32Array(hw * hh * 4); for (let y = 0; y < hh; y++) for (let x = 0; x < hw; x++) for (let k = 0; k < 4; k++) { let v = 0; for (let j = 0; j < sy; j++) for (let i = 0; i < sx; i++) v += c[((y * sy + j) * w + x * sx + i) * 4 + k]; half[(y * hw + x) * 4 + k] = v / (sx * sy); } c = half; w = hw; h = hh;
  }
  const dds = Buffer.alloc(128), head = Buffer.alloc(0x34); dds.write('DDS '); [124, 0xa1007, H, W, W * H, 1, parts.length].forEach((v, k) => dds.writeUInt32LE(v, 4 + 4 * k)); dds.writeUInt32LE(32, 76); dds.writeUInt32LE(4, 80); dds.write('DXT5', 84); dds.writeUInt32LE(0x401008, 108); const n = 128 + parts.reduce((a, d) => a + d.length, 0);
  head.writeUInt32BE(13, 0); head.write('TEX', 4); head.writeUInt32BE(0x34, 8); head.writeUInt32BE(n, 12); head.writeUInt16BE(W, 16); head.writeUInt16BE(H, 18); head.writeUInt16BE(1, 20); head[22] = 0x18; head[23] = 1; head.writeUInt32BE(n, 24); head.writeUInt32BE(0x10000, 32); head.writeUInt32BE(0xcccc, 44); head.writeUInt32BE(0x10203, 48); return Buffer.concat([head, dds, ...parts]);
}
const u32 = (v) => { const b = Buffer.alloc(4); b.writeUInt32BE(v >>> 0); return b; }, real = (v) => { const b = Buffer.alloc(4); b.writeFloatBE(v); return b; }, called = (p) => { const c = p.lastIndexOf('/') + 1; return Buffer.concat([u32(c), Buffer.from(p.slice(0, c)), u32(p.length - c), Buffer.from(p.slice(c)), u32(stringId(p))]); };
/** Fills the gaps of picture.json. */
function filled(text, gaps) { const out = []; for (let p = 0; p < text.length;) { const g = gaps[text[p]]; if (g) { out.push(g); p++; } else if (text[p] === 'z') { out.push(Buffer.alloc(parseInt(text.slice(p + 1, p + 3), 16))); p += 3; } else { out.push(Buffer.from(text.slice(p, p + 2), 'hex')); p += 2; } } return Buffer.concat(out); }
/** What a picture can become. The same as KINDS in mod/src/picture.h. */
export const PICTURE_KINDS = { scenery: 'S', ground: 'G', solid: 'O', platform: 'P', deadly: 'D', bouncy: 'B' };
/** Leaves out corners close to a line between others, like fewer() in mod/src/picture.cpp. */
function fewer(p, a, b, far2, keep) {
  if (b < a + 2) return; const e = p[b % p.length], dx = e[0] - p[a][0], dy = e[1] - p[a][1], l = dx * dx + dy * dy; let most = -1, at = a;
  for (let k = a + 1; k < b; k++) { const x = p[k][0] - p[a][0], y = p[k][1] - p[a][1], c = x * dy - y * dx, d = l > 0 ? (c * c) / l : x * x + y * y; if (d > most) { most = d; at = k; } } if (most * 100 <= far2) return; keep[at] = 1; fewer(p, a, at, far2, keep); fewer(p, at, b, far2, keep);
}
/** The corners of what can be seen, clockwise, from -0.5 to 0.5: the same as picture::shape() in the mod. */
export function shapeOf({ w, h, px }) {
  const top = Math.max(w, h), gw = Math.max(8, Math.trunc((w * 96 + (top >> 1)) / top)), gh = Math.max(8, Math.trunc((h * 96 + (top >> 1)) / top)), full = new Uint8Array(gw * gh), area = new Int32Array(gw * gh), BOX = [[-.5, -.5], [-.5, .5], [.5, .5], [.5, -.5]];
  for (let y = 0; y < gh; y++) for (let x = 0; x < gw; x++) { const x0 = Math.trunc((x * w) / gw), y0 = Math.trunc((y * h) / gh), x1 = Math.max(x0 + 1, Math.trunc(((x + 1) * w) / gw)), y1 = Math.max(y0 + 1, Math.trunc(((y + 1) * h) / gh)); let seen = 0; for (let j = y0; j < y1; j++) for (let i = x0; i < x1; i++) seen += px[(j * w + i) * 4 + 3] > 127; full[y * gw + x] = seen * 2 >= (x1 - x0) * (y1 - y0); }
  let best = 0, most = 0, n = 0; for (let y = 0; y < gh; y++) for (let x = 0; x < gw; x++) if (full[y * gw + x] && !area[y * gw + x]) { let size = 0; n++; const todo = [[x, y]]; area[y * gw + x] = n; while (todo.length) { const [i, j] = todo.pop(); size++; for (const [a, b] of [[i + 1, j], [i - 1, j], [i, j + 1], [i, j - 1]]) if (a >= 0 && b >= 0 && a < gw && b < gh && full[b * gw + a] && !area[b * gw + a]) { area[b * gw + a] = n; todo.push([a, b]); } } if (size > most) { most = size; best = n; } }
  if (most < 6) return BOX; const inn = (x, y) => x >= 0 && y >= 0 && x < gw && y < gh && area[y * gw + x] === best; let x = 0, y = 0; while (!inn(x, y)) if (++x === gw) { x = 0; y++; } const sx = x, sy = y, p = []; let d = 0;
  do { const a = p.at(-2), b = p.at(-1); if (!a || (b[0] - a[0]) * (y - b[1]) !== (b[1] - a[1]) * (x - b[0])) p.push([x, y]); else p[p.length - 1] = [x, y]; x += [1, 0, -1, 0][d]; y += [0, 1, 0, -1][d]; const lx = x - (d < 2 ? 0 : 1), ly = y - (d === 1 || d === 2 ? 0 : 1), rx = x - (d === 0 || d === 3 ? 0 : 1), ry = y - (d < 2 ? 0 : 1); if (!inn(rx, ry)) d = (d + 1) % 4; else if (inn(lx, ly)) d = (d + 3) % 4; } while (x !== sx || y !== sy);
  let other = 0, away = -1; for (let k = 1; k < p.length; k++) { const q = (p[k][0] - p[0][0]) ** 2 + (p[k][1] - p[0][1]) ** 2; if (q > away) { away = q; other = k; } } let keep; for (let far2 = 100; ; far2 *= 2) { keep = new Uint8Array(p.length); keep[0] = keep[other] = 1; fewer(p, 0, other, far2, keep); fewer(p, other, p.length, far2, keep); if (keep.reduce((m, v) => m + v, 0) <= 28) break; }
  const out = p.filter((_, k) => keep[k]).map(([i, j]) => [Math.fround(i / gw - .5), Math.fround(.5 - j / gh)]); return out.length < 3 ? BOX : out;
}
/** A hitbox drawn by hand: corners in thousandths of the picture from its top left, "0,0 1000,0 500,1000". Null if it is none. */
export const cornersOf = (t) => (/^\d{1,4},\d{1,4}( \d{1,4},\d{1,4})*$/.test(t) ? ((p) => (p.flat().every((v) => v <= 1000) ? p : null))(t.split(' ').map((q) => q.split(',').map(Number))) : null);
export const CORNERS = 40;
/** Why this can be no hitbox, or nothing. Like picture::wrong() in the mod. */
export function wrongBox(p) {
  const n = p.length; if (n < 3) return 'A hitbox needs at least three points.'; if (n > CORNERS) return `A hitbox can have up to ${CORNERS} points.`; const side = (a, b, c) => Math.sign((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])), within = (a, b, c) => [0, 1].every((k) => Math.min(a[k], b[k]) <= c[k] && c[k] <= Math.max(a[k], b[k])), crossing = 'The lines of a hitbox cannot cross or touch each other.';
  for (let i = 0; i < n; i++) { const a = p[i], b = p[(i + 1) % n], c = p[(i + 2) % n]; if ((a[0] === b[0] && a[1] === b[1]) || (side(a, b, c) === 0 && (a[0] - b[0]) * (c[0] - b[0]) + (a[1] - b[1]) * (c[1] - b[1]) > 0)) return crossing; for (let j = i + 2; j < n; j++) { if (i === 0 && j === n - 1) continue; const q = p[j], r = p[(j + 1) % n], s = side(a, b, q), t = side(a, b, r), u = side(q, r, a), v = side(q, r, b); if ((s !== t && u !== v && s * t <= 0 && u * v <= 0) || (!s && within(a, b, q)) || (!t && within(a, b, r)) || (!u && within(q, r, a)) || (!v && within(q, r, b))) return crossing; } } return '';
}
function placed(p) { let turn = 0; p.forEach((a, i) => { const b = p[(i + 1) % p.length]; turn += a[0] * b[1] - b[0] * a[1]; }); const out = p.map(([x, y]) => [Math.fround(x / 1000 - .5), Math.fround(.5 - y / 1000)]); return turn < 0 ? out.reverse() : out; }
/** The top of a shape, from its left end to its right one. */
function topOf(p) { let a = 0, b = 0; for (let i = 1; i < p.length; i++) { if (p[i][0] < p[a][0] || (p[i][0] === p[a][0] && p[i][1] > p[a][1])) a = i; if (p[i][0] > p[b][0] || (p[i][0] === p[b][0] && p[i][1] > p[b][1])) b = i; } const out = []; for (let i = a; ; i = (i + 1) % p.length) { out.push(p[i]); if (i === b) return out; } }
/** The files that make a picture what it should be: [[name, content]], and its outline if it needs one. */
export function filesOf(id, p, kind = 'S', hitbox = '', runs = false, moves = false) {
  const [w, h] = units(p.w, p.h), f = pictureFiles(id), tpl = `world/pictures/${id}.tpl`; if (kind === 'S' && !runs && !moves) { const s = sceneryOf(id, [w, h]); return { files: [[f.fcg, s.style], [f.isc, s.scene]], outline: s.outline }; } form ??= JSON.parse(fs.readFileSync(new URL('./picture.json', import.meta.url)));
  const gaps = { T: called(f.tga), F: called(f.fcg), O: called(tpl), W: real(w), H: real(h), I: real(-w), J: real(-h), M: real(2 * w), N: real(2 * h), P: real(-2 * w), Q: real(-2 * h), S: real(2 * w + 4 * h), Y: u32(runs ? 0 : 0xffffffff), X: u32(0xd98) }; if (kind === 'S') return { files: [[tpl, filled(form.plainTemplate, gaps)], [f.isc, filled(form.plainScene, gaps)]] }; if (kind === 'G') return { files: [[f.fcg, filled(form.groundStyle, gaps)], [f.isc, filled(form.groundScene, gaps)]] };
  let c = hitbox ? placed(cornersOf(hitbox)) : shapeOf(p); c = kind === 'P' ? topOf(c) : [...c, c[0]]; gaps.V = Buffer.concat([u32(c.length), ...c.flat().map(real)]); gaps.X = u32(0xee4 + 8 * (c.length - 9)); gaps.G = called(`gamematerial/${{ D: 'danger_spike', B: 'ground_bounce', P: 'basicground_nosolid' }[kind] ?? 'basicground'}.gmt`); return { files: [[tpl, filled(form.objectTemplate, gaps)], [f.isc, filled(form.objectScene, gaps)]] };
}
/** Several pictures on one sheet, as the game writes it: "8 4x2 12" or "8 4x2 12 back". Null if it is no such text. Like Film in mod/src/film.h. */
export const filmIn = (t) => { const m = /^(\d{1,2}) (\d{1,2})x(\d{1,2}) (\d{1,2})( back)?$/.exec(t); if (!m) return null; const [count, across, down, rate] = m.slice(1, 5).map(Number), f = { count, across, down, rate, back: !!m[5] }; return count >= 2 && count <= 64 && across >= 1 && across <= 16 && down >= 1 && down <= 16 && count <= across * down && rate >= 1 && rate <= 30 && `${count} ${across}x${down} ${rate}${m[5] ?? ''}` === t ? f : null; };
/** How an object moves by itself: "line 4,0 2", "circle 3 4", "spin 3" or "swing 20 2". Like Moving in film.h. */
export const movesIn = (t) => { const m = /^(line) (-?\d{1,2}(?:\.[1-9])?),(-?\d{1,2}(?:\.[1-9])?) (\d{1,2}(?:\.[1-9])?)$|^(circle|swing) (\d{1,2}(?:\.[1-9])?) (\d{1,2}(?:\.[1-9])?)$|^(spin) (\d{1,2}(?:\.[1-9])?)$/.exec(t); if (!m) return false; const s = +(m[4] ?? m[7] ?? m[9]), x = +(m[2] ?? m[6] ?? 1), y = +(m[3] ?? 0); return s >= .1 && s <= 60 && Math.abs(x) <= 50 && Math.abs(y) <= 50 && (x !== 0 || y !== 0) && !/(^|[ ,-])0\d|-0(?![.])/.test(t); };
/** What players do to an object: "break 3 lums 5 effect 5 sound 48", "collect lums 1" or "hit shake". Like Deed in film.h. */
export const deedIn = (t) => { const m = /^(?:break [1-9]|collect|(hit) (?:shake|hop|grow|spin))(?: lums ([1-9]\d{0,2}))?(?: effect [1-9]\d{0,2})?(?: sound [1-9]\d{0,2})?$/.exec(t); return !!m && t.length <= 48 && !(m[1] && m[2]) && +(m[2] ?? 0) <= 100; };
/** Ground with edges on one sheet, like "512x256 1.5 900 50". Null if it is no such text. Like Edge in film.h, where it says what is where. */
export const edgesIn = (t) => { const m = /^(\d{2,4})x(\d{2,3}) (\d(?:\.[1-9])?) (\d{1,4}) (\d{1,3})$/.exec(t); if (!m) return null; const [w, h, tall, fill, feet] = m.slice(1).map(Number), e = { w, h, tall, fill, feet, left: Math.max(w, 2 * h) }; return w >= 16 && w <= 2048 && h >= 16 && h <= 512 && tall >= .2 && tall <= 8 && fill >= 1 && fill <= 8192 && feet <= 100 && `${w}x${h} ${m[3]} ${fill} ${feet}` === t ? e : null; };
const fitsIn = (p, e) => p.w > e.left && p.h >= Math.max(8 * e.h, e.fill), cropped = (p, x, y, w, h) => { const px = Buffer.alloc(w * h * 4); for (let j = 0; j < h && y + j < p.h; j++) Buffer.from(p.px.buffer, p.px.byteOffset, p.px.length).copy(px, j * w * 4, ((y + j) * p.w + x) * 4, ((y + j) * p.w + Math.min(p.w, x + w)) * 4); return { w, h, px }; };
/** The texture with the strips and corners. Like edges() in mod/src/picture.cpp. */
function edgesOf(p, e) { const W = side(e.w), H = side(8 * e.h), c = new Float32Array(W * H * 4); c.set(sized(cropped(p, 0, 0, e.w, 4 * e.h), W, H / 2), 0); c.set(sized(cropped(p, 0, 4 * e.h, 2 * e.h, 4 * e.h), W, H / 2), W * H * 2); return cookPicture({ ready: { c, W, H } }); }
const partOf = (p, f, n) => { const w = Math.max(1, Math.trunc(p.w / f.across)), h = Math.max(1, Math.trunc(p.h / f.down)), x = (n % f.across) * w, y = Math.trunc(n / f.across) * h, px = Buffer.alloc(w * h * 4); for (let j = 0; j < h && y + j < p.h; j++) Buffer.from(p.px.buffer, p.px.byteOffset, p.px.length).copy(px, j * w * 4, ((y + j) * p.w + x) * 4, ((y + j) * p.w + Math.min(p.w, x + w)) * 4); return { w, h, px }; };
/** The pictures of a film as one texture, each in a field of its own with room around it. Like film() in mod/src/picture.cpp. */
function filmOf(p, f, tga) {
  const one = partOf(p, f, 0); let cw = side(one.w), ch = side(one.h), gx = 1, gy = 1; while (gx * gy < f.count) if (gx * cw <= gy * ch) gx *= 2; else gy *= 2; while (gx * cw > SIDE) cw /= 2; while (gy * ch > SIDE) ch /= 2; const px = Math.max(1, cw >> 5), py = Math.max(1, ch >> 5), W = gx * cw, H = gy * ch, c = new Float32Array(W * H * 4), out = [u32(0), u32(1), u32(stringId(tga)), u32(12), u32(f.count)];
  for (let n = 0; n < f.count; n++) { const w = cw - 2 * px, h = ch - 2 * py, s = sized(partOf(p, f, n), w, h), x = (n % gx) * cw + px, y = Math.trunc(n / gx) * ch + py; for (let j = 0; j < h; j++) c.set(s.subarray(j * w * 4, (j + 1) * w * 4), ((y + j) * W + x) * 4); out.push(u32(n), u32(2), ...[x / W, y / H, (x + w) / W, (y + h) / H].map(real)); } out.push(u32(0)); return { first: one, tga: cookPicture({ ready: { c, W, H } }, true), outline: Buffer.concat(out) };
}
/** Everything a picture becomes: its files, and its outline if it needs one. */
export function madeOf(id, p, kind = 'S', hitbox = '', film = null, moves = '', edges = null) {
  if (edges && kind === 'G') { const inside = cropped(p, edges.left, 0, p.w - edges.left, edges.fill), [w, h] = units(inside.w, inside.h), g = pictureFiles(id), tga = `world/pictures/${id}_edge.tga`, [, scene] = filesOf(id, inside, 'G').files; const gaps = { T: called(g.tga), E: called(tga), W: real(w), H: real(h), A: real(edges.tall), B: real((edges.tall * edges.w) / edges.h), C: real(edges.feet / 100) }; return { files: [[g.tga, cookPicture(inside)], [tga, edgesOf(p, edges)], [g.fcg, filled(form.edgeStyle, gaps)], scene] }; }
  const f = pictureFiles(id), run = film && kind !== 'G' ? filmOf(p, film, f.tga) : null, s = filesOf(id, run?.first ?? p, kind, hitbox, !!run, !!moves); return { files: [[f.tga, run?.tga ?? cookPicture(p, kind !== 'G')], ...s.files], outline: run?.outline ?? s.outline };
}
/** What the file is called without what it should be: "lamp.deadly" is a lamp that hurts. */
export const kindIn = (path) => { const m = /^(.*)\.(scenery|ground|solid|platform|deadly|bouncy)(\.png)?$/i.exec(path); return m ? { path: m[1] + (m[3] ?? ''), kind: PICTURE_KINDS[m[2].toLowerCase()] } : { path, kind: '' }; };
let form; /** The files that make a texture a piece of scenery of this size. */
export function sceneryOf(id, [w, h]) { form ??= JSON.parse(fs.readFileSync(new URL('./picture.json', import.meta.url))); const f = pictureFiles(id), gaps = { T: called(f.tga), F: called(f.fcg), W: real(w), H: real(h), R: real(w / 2), U: real(h / 2), L: real(-w / 2), D: real(-h / 2), K: u32(stringId(f.tga)) }; return { style: filled(form.style, gaps), scene: filled(form.scene, gaps), outline: filled(form.outline, gaps) }; }

/** The pictures of an upload, each an asset of its own, in the same shape as buildAll() of pack.mjs gives. With cooked files in the zip they are only what those were made from, or show what they look like. */
export function picturesOf(zip, info, taken = new Set(), game = gameFiles()) {
  const top = readZip(zip), names = [...top.keys()], cooked = names.some((n) => /\.(ckd|ipk)$/i.test(n)), all = cooked ? [] : names.filter(isPicture).sort(); if (all.length > LIMITS.bulk) no(`There are ${all.length} pictures in it. Up to ${LIMITS.bulk} can come in one zip.`); const many = all.length > 1 || names.some(isSound); if (info.hitbox && all.length !== 1) no('"Hitbox" is for one picture on its own.'); if ((info.film || info.moves || info.does || info.edges) && all.length !== 1) no('"Animation", "Movement", "Behaviour" and "Edges" are for one picture on its own.'); let work = 0;
  return all.map((path) => {
    const own = kindIn(path), kind = own.kind || info.picture || 'S', { id, name } = many ? callIt(own.path, info, taken, 'Picture') : info, p = readPng(top.get(path)()); if (!p) no(`"${name}" cannot be read. Save it again as .png.`); if (!p.px) no(`"${name}" is too large: ${p.w} x ${p.h}. ${SIDE} x ${SIDE} is the most that is used.`); let seen = false; for (let k = 3; k < p.px.length && !seen; k += 4) seen = p.px[k] > 5; if (!seen) no(`"${name}" is see-through everywhere.`);
    if ((work += side(p.w) * side(p.h)) > WORK) no('These are too many large pictures for one zip. Send them in several.'); const f = pictureFiles(id), film = kind === 'G' ? '' : info.film ?? '', moves = info.moves ?? '', does = kind === 'G' ? '' : info.does ?? '', edges = kind === 'G' ? edgesIn(info.edges ?? '') : null; if (edges && !fitsIn(p, edges)) no(`The sheet of "${name}" has another size than "Edges" says. Press Share in the game again.`); const s = madeOf(id, p, kind, info.hitbox, filmIn(film), moves || does, edges), files = new Map(s.files), list = things(readScene(files.get(f.isc)), `${f.isc}#`, new Set(files.keys()), game); list[0].name = name;
    return { id, name, ...finish(files, s.outline ? [() => s.outline] : [], { id, name, film, moves, does }, list, { replaced: [], left: [], broken: [], missing: [], unused: [] }) };
  });
}

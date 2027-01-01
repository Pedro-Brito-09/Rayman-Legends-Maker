// Draws the picture of an asset from its own files, for the marketplace. The files are from strangers: every count is checked, and the work has a limit.
import zlib from 'node:zlib'; import { readScene } from '../../src/scene/index.mjs';
import { stringId } from '../../src/scene/stringid.mjs'; import { readStyle } from './fix.mjs';

export const WIDE = 480, TALL = 270; const FINE = 2; // drawn twice as large, then made smaller
const bad = (t) => { throw new Error(t); };
class Reader { // big-endian, never past the end
  constructor(b) { this.b = b; this.p = 0; }
  at(n) { const p = this.p; if (p + n > this.b.length) bad('cut short'); this.p += n; return p; }
  u() { return this.b.readUInt32BE(this.at(4)); } f() { const v = this.b.readFloatBE(this.at(4)); return Number.isFinite(v) ? v : bad('no number'); } c() { return this.b[this.at(1)]; } h() { return this.b.readUInt16BE(this.at(2)); } s() { return this.b.readInt16BE(this.at(2)); }
  n(n, f) { if (n > this.b.length) bad('bad count'); const o = []; for (let k = 0; k < n; k++) o.push(f()); return o; }
  keys() { const k = this.n(this.u(), () => this.u()), v = this.n(this.u(), () => this.u()); return new Map(k.map((x, i) => [x, v[i]])); }
  text() { const n = this.u(); if (n > 400) bad('bad text'); const p = this.at(n); return this.b.toString('latin1', p, p + n); }
}
const bone = (r) => ({ link: r.u(), tag: r.u(), flag: r.c(), pts: r.n(r.u(), () => r.u()), parent: r.u() }), rest = (r) => r.n(10, () => r.f()); // rest: 3 unused, x, y, angle, depth, length, 2 scales
/** The parts of a picture sheet: which points hang on which bone. */
export function readBank(b) {
  const r = new Reader(b); r.u(); const o = { id: r.u() }; r.f(); o.keys = r.keys();
  o.sets = r.n(r.u(), () => { r.keys(); const t = { bones: r.n(r.u(), () => bone(r)) }; t.rest = r.n(r.u(), () => rest(r)); t.pts = r.n(r.u(), () => { const p = { link: r.u(), k: r.u(), uv: [r.f(), r.f()], n: [r.f(), r.f()], bone: r.u(), at: [r.f(), r.f()], out: [r.f(), r.f()] }; return p; }); t.parts = r.n(r.u(), () => { r.u(); r.u(); return r.n(r.c(), () => r.u()); }); return t; }); return o;
}
export function readBones(b) { const r = new Reader(b); r.u(); r.keys(); r.keys(); r.keys(); return { bones: r.n(r.u(), () => bone(r)), rest: r.n(r.u(), () => rest(r)) }; }
export function readMoves(b) {
  const r = new Reader(b); r.u(); const o = { length: r.f() }; o.shown = r.n(r.u(), () => ({ from: r.f(), sets: r.n(r.u(), () => [r.u(), r.u()]) })); o.moves = r.n(r.u(), () => [r.h(), r.s(), r.s(), r.s(), r.s(), r.s()]); o.depths = r.n(r.u(), () => r.n(4, () => r.s())); o.most = [r.f(), r.f(), r.f()]; r.n(r.u(), () => { r.f(); r.n(r.u(), () => r.u()); }); o.bones = r.n(r.u(), () => r.n(4, () => r.h())); return o;
}
/** Every path a cooked file names, with the number before it. */
export function paths(d) {
  const out = [], plain = (a, n) => { if (a + n > d.length) return false; for (let k = a; k < a + n; k++) if (d[k] < 32 || d[k] > 126) return false; return true; };
  for (let k = 0; k + 12 < d.length; k++) { const l = d.readUInt32BE(k); if (l < 6 || l > 200 || k + 8 + l > d.length || d[k + 3 + l] !== 47 || !plain(k + 4, l)) continue; const m = d.readUInt32BE(k + 4 + l); if (m < 4 || m > 120 || !plain(k + 8 + l, m)) continue; out.push({ path: d.toString('latin1', k + 4, k + 4 + l) + d.toString('latin1', k + 8 + l, k + 8 + l + m), id: k >= 4 ? d.readUInt32BE(k - 4) : 0, at: k }); k += l + m + 11; } return out;
}
/** A cooked picture to { w, h, o: RGBA }. */
export function readPicture(c) {
  const from = c.readUInt32BE(8), b = c.subarray(from); if (b.length < 128 || b.toString('latin1', 0, 4) !== 'DDS ') bad('no picture'); const h = b.readUInt32LE(12), w = b.readUInt32LE(16), kind = b.toString('latin1', 84, 88), W = (w + 3) >> 2, H = (h + 3) >> 2; if (!w || !h || w > 4096 || h > 4096) bad('odd size');
  const o = new Uint8Array(w * h * 4); if (!kind.startsWith('DXT')) { const n = b.readUInt32LE(88) / 8, red = b.readUInt32LE(92) === 0xff ? 0 : 2; if (![1, 3, 4].includes(n) || b.length < 128 + w * h * n) bad('odd picture'); for (let k = 0; k < w * h; k++) { const p = 128 + k * n; for (let c = 0; c < 3; c++) o[k * 4 + c] = n === 1 ? 255 : b[p + (c === 1 ? 1 : c === 0 ? red : 2 - red)]; o[k * 4 + 3] = n === 1 ? b[p] : n === 4 ? b[p + 3] : 255; } return { w, h, o }; }
  const step = kind === 'DXT1' ? 8 : 16; if (b.length < 128 + W * H * step) bad('picture cut short'); const pal = new Uint8Array(16), al = new Uint8Array(8); let p = 128;
  for (let y = 0; y < h; y += 4) for (let x = 0; x < w; x += 4, p += step) {
    const q = p + step - 8, c0 = b.readUInt16LE(q), c1 = b.readUInt16LE(q + 2), bits = b.readUInt32LE(q + 4), four = step === 16 || c0 > c1; for (const [k, v] of [[0, c0], [4, c1]]) { pal[k] = (v >> 11) * 255 / 31; pal[k + 1] = (v >> 5 & 63) * 255 / 63; pal[k + 2] = (v & 31) * 255 / 31; pal[k + 3] = 255; } for (let k = 0; k < 3; k++) { pal[8 + k] = four ? (2 * pal[k] + pal[4 + k]) / 3 : (pal[k] + pal[4 + k]) / 2; pal[12 + k] = four ? (pal[k] + 2 * pal[4 + k]) / 3 : 0; } pal[11] = 255; pal[15] = four ? 255 : 0;
    let lo = 0, hi = 0; if (kind === 'DXT5') { const a = b[p], z = b[p + 1]; al[0] = a; al[1] = z; for (let k = 1; k < 7; k++) al[k + 1] = a > z ? ((7 - k) * a + k * z) / 7 : k < 5 ? ((5 - k) * a + k * z) / 5 : k === 5 ? 0 : 255; lo = b.readUIntLE(p + 2, 3); hi = b.readUIntLE(p + 5, 3); }
    for (let k = 0; k < 16; k++) { const X = x + (k & 3), Y = y + (k >> 2); if (X >= w || Y >= h) continue; const i = (Y * w + X) * 4, s = (bits >>> (2 * k) & 3) * 4; o[i] = pal[s]; o[i + 1] = pal[s + 1]; o[i + 2] = pal[s + 2]; o[i + 3] = kind === 'DXT5' ? al[k < 8 ? lo >> (3 * k) & 7 : hi >> (3 * (k - 8)) & 7] : kind === 'DXT3' ? (b[p + (k >> 1)] >> (k & 1 ? 4 : 0) & 15) * 17 : pal[s + 3]; }
  } return { w, h, o };
}
const smaller = (t) => { const w = Math.max(1, t.w >> 1), h = Math.max(1, t.h >> 1), o = new Uint8Array(w * h * 4); for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { let a = 0, c = [0, 0, 0]; for (let k = 0; k < 4; k++) { const i = (Math.min(t.h - 1, 2 * y + (k >> 1)) * t.w + Math.min(t.w - 1, 2 * x + (k & 1))) * 4, q = t.o[i + 3]; a += q; for (let j = 0; j < 3; j++) c[j] += t.o[i + j] * q; } const i = (y * w + x) * 4; for (let j = 0; j < 3; j++) o[i + j] = a ? c[j] / a : 0; o[i + 3] = a / 4; } return { w, h, o }; };

class Canvas {
  constructor(w, h) { this.w = w; this.h = h; this.c = new Float32Array(w * h * 4); this.left = 1.5e8; } // left: how many more pixels may be painted
  /** Corners are [x, y, u, v]; `wrap` repeats the picture. */
  corner3(sizes, a, b, c, wrap, tint) {
    const D = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]); if (!(Math.abs(D) > 1e-6)) return; const all = [a, b, c], lo = (k, m) => Math.max(0, Math.floor(Math.min(...all.map((q) => q[k])))), hi = (k, m) => Math.min(m - 1, Math.ceil(Math.max(...all.map((q) => q[k])))), x0 = lo(0), x1 = hi(0, this.w), y0 = lo(1), y1 = hi(1, this.h); if (x1 < x0 || y1 < y0) return; if ((this.left -= (x1 - x0 + 1) * (y1 - y0 + 1)) < 0) bad('too much to draw');
    const T = sizes[0], E = Math.abs((b[2] - a[2]) * (c[3] - a[3]) - (c[2] - a[2]) * (b[3] - a[3])) * T.w * T.h; let n = Math.max(0, Math.round(Math.log2(E / Math.abs(D)) / 2)); if (!Number.isFinite(n)) n = 0; n = Math.min(n, 10); while (sizes.length <= n) sizes.push(smaller(sizes.at(-1))); const t = sizes[n];
    for (let y = y0; y <= y1; y++) for (let x = x0; x <= x1; x++) { const X = x + .5 - a[0], Y = y + .5 - a[1], u = (X * (c[1] - a[1]) - (c[0] - a[0]) * Y) / D, v = ((b[0] - a[0]) * Y - X * (b[1] - a[1])) / D; if (u < 0 || v < 0 || u + v > 1) continue; this.dot(x, y, t, a[2] + (b[2] - a[2]) * u + (c[2] - a[2]) * v, a[3] + (b[3] - a[3]) * u + (c[3] - a[3]) * v, wrap, tint); }
  }
  dot(x, y, t, U, V, wrap, tint) {
    const s = U * t.w - .5, r = V * t.h - .5, X = Math.floor(s), Y = Math.floor(r), fx = s - X, fy = r - Y; let R = 0, G = 0, B = 0, A = 0;
    for (let k = 0; k < 4; k++) { let i = X + (k & 1), j = Y + (k >> 1); const f = (k & 1 ? fx : 1 - fx) * (k >> 1 ? fy : 1 - fy); if (wrap) { i = ((i % t.w) + t.w) % t.w; j = ((j % t.h) + t.h) % t.h; } else { i = Math.min(t.w - 1, Math.max(0, i)); j = Math.min(t.h - 1, Math.max(0, j)); } const q = (j * t.w + i) * 4, a = t.o[q + 3] / 255 * f; R += t.o[q] * a; G += t.o[q + 1] * a; B += t.o[q + 2] * a; A += a; }
    const q = (y * this.w + x) * 4, c = this.c, a = tint[3], n = 1 - A * a; c[q] = c[q] * n + R * a * tint[0]; c[q + 1] = c[q + 1] * n + G * a * tint[1]; c[q + 2] = c[q + 2] * n + B * a * tint[2]; c[q + 3] = c[q + 3] * n + A * a;
  }
  small(n) { const o = new Canvas(this.w / n, this.h / n); for (let y = 0; y < o.h; y++) for (let x = 0; x < o.w; x++) for (let k = 0; k < 4; k++) { let s = 0; for (let j = 0; j < n; j++) for (let i = 0; i < n; i++) s += this.c[((y * n + j) * this.w + x * n + i) * 4 + k]; o.c[(y * o.w + x) * 4 + k] = s / (n * n); } return o; }
  seen() { let n = 0; for (let k = 3; k < this.c.length; k += 4) if (this.c[k] > .1) n++; return n / (this.w * this.h); }
  /** On a plain background that is a little lighter in the middle. */
  png() {
    const raw = Buffer.alloc(this.h * (this.w * 3 + 1)); let p = 0; for (let y = 0; y < this.h; y++) { raw[p++] = 0; for (let x = 0; x < this.w; x++) { const q = (y * this.w + x) * 4, d = Math.min(1, Math.hypot(x / this.w - .5, (y / this.h - .5) * .8) * 1.6); for (let k = 0; k < 3; k++) raw[p++] = Math.max(0, Math.min(255, this.c[q + k] + ([124, 168, 190][k] * (1 - d) + [58, 92, 116][k] * d) * (1 - this.c[q + 3]))); } }
    const part = (t, d) => { const b = Buffer.alloc(12 + d.length); b.writeUInt32BE(d.length); b.write(t, 4, 'latin1'); d.copy(b, 8); b.writeUInt32BE(zlib.crc32(b.subarray(4, 8 + d.length)), 8 + d.length); return b; }, head = Buffer.alloc(13); head.writeUInt32BE(this.w); head.writeUInt32BE(this.h, 4); head[8] = 8; head[9] = 2; return Buffer.concat([Buffer.from('89504e470d0a1a0a', 'hex'), part('IHDR', head), part('IDAT', zlib.deflateSync(raw, { level: 9 })), part('IEND', Buffer.alloc(0))]);
  }
}
const depth = (s) => { const b = Buffer.alloc(4); b.writeInt16BE(s); return b.readFloatBE(0); }; // the upper half of a number
/** A piece between four points, as the game bends it: its two long sides are curves that leave each point at a right angle to the direction the point looks in, on the object and on the sheet. */
function bent(q, put) {
  const STEPS = 8, curve = (p, s, m, n) => { // from p to s, with the directions m and n at the ends
    const d = [s[0] - p[0], s[1] - p[1]], third = Math.hypot(...d) / 3, turn = (x) => { const l = Math.hypot(...x); return l > 1e-6 ? [-x[1] / l, x[0] / l] : [0, 0]; }, a = turn(m), b = turn(n), way = (a[0] + b[0]) * d[0] + (a[1] + b[1]) * d[1] < 0 ? -third : third;
    const c = [0, 1].map((h) => [p[h], p[h] + (a[h] ? a[h] * way : a[1 - h] ? 0 : d[h] / 3), s[h] - (b[h] ? b[h] * way : b[1 - h] ? 0 : d[h] / 3), s[h]]); return (t) => { const i = 1 - t, w = [i * i * i, 3 * i * i * t, 3 * i * t * t, t * t * t]; return c.map((k) => k[0] * w[0] + k[1] * w[1] + k[2] * w[2] + k[3] * w[3]); };
  }, side = (a, b) => { const at = curve([a.x, a.y], [b.x, b.y], a.out, b.out), uv = curve([a.u, a.v], [b.u, b.v], a.n, b.n); return (t) => { const [x, y] = at(t), [u, v] = uv(t); return { x, y, u, v }; }; };
  const l = side(q[0], q[2]), r = side(q[1], q[3]); let was = [l(0), r(0)]; for (let k = 1; k <= STEPS; k++) { const now = [l(k / STEPS), r(k / STEPS)]; put([was[0], was[1], now[0]]); put([was[1], now[0], now[1]]); was = now; }
}
/** The parts of an animated object as they stand in the first frame. */
function posed(get, banks, moves, skeleton) {
  const a = readMoves(get(moves)), k = readBones(get(skeleton)), [turn, shift, grow] = a.most, link = new Map(k.bones.map((b, i) => [b.link, i])), tag = new Map(k.bones.map((b, i) => [b.tag, i])), done = [], out = [];
  const place = (i, deep = 0) => {
    if (done[i]) return done[i]; if (deep > 200) bad('bones in a ring'); const q = k.rest[i], [m, mn, z, zn] = a.bones[i] ?? [0, 0, 0, 0], f = mn ? a.moves[m] : null, d = zn ? a.depths[z] : null, v = (j, most) => (f ? f[j] / 32767 * most : 0), sx = f ? v(4, grow) : q[8], sy = f ? v(5, grow) : q[9], up = link.get(k.bones[i].parent), P = up === undefined ? { x: 0, y: 0, turn: 0, long: 1, sy: 1 } : place(up, deep + 1);
    const C = Math.cos(P.turn), S = Math.sin(P.turn), X = (q[3] + v(2, shift)) * P.long, Y = -(q[4] + v(3, shift)) * P.sy; return done[i] = { x: P.x + X * C - Y * S, y: P.y + X * S + Y * C, turn: P.turn + q[5] + v(1, turn), long: q[7] * sx, length: q[7], sy, z: d ? depth(d[1]) : q[6], seen: d ? 1 + Math.max(-255, Math.min(0, d[3])) / 255 : 1 };
  };
  for (const [id, set] of a.shown[0]?.sets ?? []) {
    const B = banks.get(id); if (!B) continue; B.read ??= readBank(get(B.bank)); const t = B.read.sets[B.read.keys.get(set)]; if (!t) continue; const at = new Map(t.bones.map((b, i) => [b.link, i])), pt = new Map(t.pts.map((p) => [p.link, p]));
    for (const part of t.parts) { let z = 0, seen = 1; const v = part.map((l, n) => { const p = pt.get(l), i = at.get(p?.bone), own = tag.get(t.bones[i]?.tag); if (own === undefined) bad('part without a bone'); const b = place(own), K = b.length / t.rest[i][7], x = p.at[0] * b.long, y = p.at[1] * K * b.sy; if (!n) { z = b.z; seen = b.seen; } return { x: b.x + x * Math.cos(b.turn) - y * Math.sin(b.turn), y: b.y + x * Math.sin(b.turn) + y * Math.cos(b.turn), u: p.uv[0], v: p.uv[1], n: p.n, out: [p.out[0] * Math.cos(b.turn) - p.out[1] * Math.sin(b.turn), p.out[0] * Math.sin(b.turn) + p.out[1] * Math.cos(b.turn)] }; }); if (seen > .02) if (v.length === 4) bent(v, (c) => out.push({ v: c, z, file: B.sheet, tint: [1, 1, 1, seen], square: true })); else for (let n = 0; n + 2 < v.length; n++) out.push({ v: [v[n], v[n + 1], v[n + 2]], z, file: B.sheet, tint: [1, 1, 1, seen], square: true }); }
  } return out;
}
const full = (v) => (v?.dir ?? '') + (v?.file ?? ''), PIC = /\.(tga|png)$/;
function named(v, out = [], deep = 0) { if (!v || typeof v !== 'object' || deep > 40) return out; if (typeof v.dir === 'string' && typeof v.file === 'string') out.push(full(v)); else for (const [k, x] of Object.entries(v)) if (k !== 'SCENE') named(x, out, deep + 1); return out; }
const tintOf = (v) => { const c = v?.PrimitiveParameters?.colorFactor; return Array.isArray(c) && c.length === 4 && c.every((x) => x >= 0 && x <= 4) && c[3] > .05 && !v.UseTemplatePrimitiveParams ? [c[0], c[1], c[2], Math.min(1, c[3])] : [1, 1, 1, 1]; };
/** Ground, lines and scenery: their scene holds the finished shape. */
function shaped(get, item, look) {
  const d = get(look), start = []; for (let k = -1; (k = d.indexOf(Buffer.from('000006e4000005f40000040c', 'hex'), k + 1)) >= 0;) start.push(k); const all = paths(d), files = start.map((s, n) => all.find((p) => p.at > s && p.at < (start[n + 1] ?? d.length) && PIC.test(p.path))?.path), m = item.MeshBuildData ?? {}, tint = tintOf(item), out = [];
  for (const [list, corners] of [[m.StaticIndexList, m.StaticVertexList], [m.AnimIndexList, m.AnimVertexList]]) for (const { IdTexConfig: c, List: l } of list ?? []) if (files[c]) for (let k = 0; k + 2 < l.length; k += 3) { const v = [0, 1, 2].map((n) => corners[l[k + n]]); if (v.some((q) => !q)) continue; out.push({ v: v.map((q) => ({ x: q.pos[0], y: q.pos[1], u: (q.uv ?? q.uv1)[0], v: (q.uv ?? q.uv1)[1] })), z: v[0].pos[2] ?? 0, file: files[c], tint, wrap: true }); }
  const s = item.SCALE ?? [1, 1], a = item.ANGLE ?? 0, f = item.xFLIPPED ? -1 : 1; for (const t of out) for (const q of t.v) { const x = q.x * s[0] * f, y = q.y * s[1]; q.x = x * Math.cos(a) - y * Math.sin(a); q.y = x * Math.sin(a) + y * Math.cos(a); } return out;
}
function paint(get, parts, crop) {
  const cache = new Map(), sheet = (f) => { if (!cache.has(f)) { let t = null; try { t = [readPicture(get(f))]; } catch { /* of the game, or damaged */ } cache.set(f, t); } return cache.get(f); }, there = parts.filter((t) => sheet(t.file)); if (!there.length || there.length > 60000) return null; let x0 = Infinity, x1 = -x0, y0 = x0, y1 = -x0; for (const t of there) for (const q of t.v) { x0 = Math.min(x0, q.x); x1 = Math.max(x1, q.x); y0 = Math.min(y0, q.y); y1 = Math.max(y1, q.y); } if (!(x1 - x0 < 1e6 && y1 - y0 < 1e6)) return null;
  const W = WIDE * FINE, H = TALL * FINE, across = (W - 32) / Math.max(x1 - x0, 1e-6), up = (H - 32) / Math.max(y1 - y0, 1e-6), k = Math.min(up, crop ? Math.max(across, up * .4) : across), o = new Canvas(W, H), cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
  for (const t of there.map((t, n) => [t, n]).sort((a, b) => a[0].z - b[0].z || a[1] - b[1]).map((q) => q[0])) { const s = sheet(t.file), v = t.v.map((q) => [W / 2 + (q.x - cx) * k, H / 2 - (q.y - cy) * k, q.u, t.square ? q.v * s[0].w / s[0].h : q.v]); o.corner3(s, v[0], v[1], v[2], t.wrap, t.tint); } return o.small(FINE);
}
/** The part of a sheet with the first of its pictures, as the outlines say: two corners. All of it if they say nothing. */
function firstOn(get, file) {
  try { const r = new Reader(get('atlascontainer')), id = stringId(file); r.u(); for (let n = Math.min(r.u(), 1000); n > 0; n--) { const own = r.u() === id; r.u(); let first = null; for (let k = Math.min(r.u(), 4096); k > 0; k--) { const at = r.u(), c = r.n(r.u(), () => [r.f(), r.f()]); if (at === 0 && c.length === 2) first = c; } for (let k = Math.min(r.u(), 4096); k > 0; k--) { r.u(); r.n(r.u(), () => [r.f(), r.f()]); } if (own) return first ?? [[0, 0], [1, 1]]; } } catch { /* it has none */ } return [[0, 0], [1, 1]];
}
const flat = (get, file, size) => { const t = readPicture(get(file)), [[a, b], [c, d]] = firstOn(get, file), [w, h] = size ?? [t.w * (c - a), t.h * (d - b)], p = [[0, 0], [1, 0], [1, 1], [0, 1]].map(([x, y]) => ({ x: x * w, y: -y * h, u: a + (c - a) * x, v: b + (d - b) * y })); return paint(get, [[0, 1, 2], [0, 2, 3]].map((l) => ({ v: l.map((n) => p[n]), z: 0, file, tint: [1, 1, 1, 1] })), false); };
/** Ground with edges made of a player's pictures: a block with a step, as the page in the game shows it. Its strips and corners are where pictures.mjs puts them. */
function edged(get, look) {
  const s = readStyle(get(look)), c = s.textureConfigs, edge = full(c[1]?.material.textureSet.diffuse); if (!look.startsWith('world/pictures/') || s.methode !== 11 || c.length !== 2 || !edge.endsWith('_edge.tga')) bad('no edges'); const inner = full(c[0].material.textureSet.diffuse), t = s.height, [W, H] = s.fill.scale, long = s.width / t, nc = Math.min(40, Math.max(7, Math.round(13 / t))), nr = Math.min(24, Math.max(4, Math.round(7 / t))), mid = nc >> 1, parts = [];
  const quad = (file, x, y, u, z) => { const p = x.map((v, k) => ({ x: v, y: y[k], u: u[k][0], v: u[k][1] })); for (const l of [[0, 1, 2], [0, 2, 3]]) parts.push({ v: l.map((k) => p[k]), z, file, tint: [1, 1, 1, 1] }); }, block = (a, b, d, e) => { for (let y = Math.floor((b * t) / H); y * H < e * t; y++) for (let x = Math.floor((a * t) / W); x * W < d * t; x++) { const x0 = Math.max(a * t, x * W), x1 = Math.min(d * t, (x + 1) * W), y0 = Math.max(b * t, y * H), y1 = Math.min(e * t, (y + 1) * H); if (x1 > x0 && y1 > y0) quad(inner, [x0, x1, x1, x0], [-y0, -y0, -y1, -y1], [[x0 / W - x, y0 / H - y], [x1 / W - x, y0 / H - y], [x1 / W - x, y1 / H - y], [x0 / W - x, y1 / H - y]], 0); } };
  block(1, 2, nc - 1, nr - 1); block(mid, 1, nc - 1, 2); const way = [[1, 2, 4, 0], [mid, 2, 5, 0], [mid, 1, 4, 0], [nc - 1, 1, 4, 1], [nc - 1, nr - 1, 7, 1], [1, nr - 1, 7, 0]];
  way.forEach(([x, y, row, col], k) => {
    const [bx, by] = way[(k + 1) % way.length], dx = Math.sign(bx - x), dy = Math.sign(by - y), zone = dx > 0 ? 0 : dy > 0 ? 1 : dy < 0 ? 2 : 3, all = Math.abs(bx - x) + Math.abs(by - y) - 1, v0 = zone / 8, v1 = (zone + 1) / 8, [o, i] = zone === 3 ? [v1, v0] : [v0, v1]; // o: the outer side, which is left of the way
    for (let at = 0; at < all - .001;) { const n = Math.min(long, all - at), p = (m, out) => [(x + m * dx + out * dy) * t, -(y + m * dy - out * dx) * t], q = [p(.5 + at, .5), p(.5 + at + n, .5), p(.5 + at + n, -.5), p(.5 + at, -.5)], u = (m) => (zone === 3 ? 1 - m / long : m / long); quad(edge, q.map((v) => v[0]), q.map((v) => v[1]), [[u(0), o], [u(n), o], [u(n), i], [u(0), i]], 1); at += n; }
    quad(edge, [x - .5, x + .5, x + .5, x - .5].map((v) => v * t), [y - .5, y - .5, y + .5, y + .5].map((v) => -v * t), [[col / 2, row / 8], [(col + 1) / 2, row / 8], [(col + 1) / 2, (row + 1) / 8], [col / 2, (row + 1) / 8]], 1);
  }); return parts;
}
/** Which of its movements shows an object best. */
const calm = (l) => { const rank = (p) => { const n = p.slice(p.lastIndexOf('/') + 1); return /^stand\.anm$/.test(n) ? 0 : /^(idle|stand_?0?1?)\.anm$/.test(n) ? 1 : /stand|idle/.test(n) ? 2 : 3; }; return [...new Set(l)].map((p, k) => [rank(p), k, p]).sort((a, b) => a[0] - b[0] || a[1] - b[1]).slice(0, 12).map((x) => x[2]); };

/** The object at `ref` ("scene#3/1" or "scene#f2") as a PNG, or null if its files are not enough. get(path) gives a cooked file, or throws. */
export function draw(get, ref) {
  try {
    const cut = ref.indexOf('#'), way = ref.slice(cut + 1).split('/'); let s = readScene(get(ref.slice(0, cut))), item; for (const [n, w] of way.entries()) { if (n) s = item.SCENE; item = w[0] === 'f' ? s.FRISE[+w.slice(1)] : s.ACTORS[+w]; } const good = (c) => c && c.seen() > .01, tries = [], ground = way.at(-1)[0] === 'f', look = ground ? Object.values(item).map(full).find((f) => f.endsWith('.fcg')) : full(item.LUA); let inside = []; try { inside = paths(get(look)); } catch { /* one of the game's */ }
    if (ground) tries.push(() => paint(get, edged(get, look), false), () => paint(get, shaped(get, item, look), true));
    else {
      const banks = new Map(), skeletons = inside.filter((p) => p.path.endsWith('.skl')).map((p) => p.path); inside.forEach((p, k) => { if (p.path.endsWith('.pbk') && !banks.has(p.id)) banks.set(p.id, { bank: p.path, sheet: inside[k + 1]?.path ?? '' }); });
      for (const m of calm(inside.filter((p) => p.path.endsWith('.anm')).map((p) => p.path))) tries.push(() => { const own = paths(get(m)).find((p) => p.path.endsWith('.skl'))?.path; return paint(get, posed(get, banks, m, skeletons.includes(own) || !skeletons.length ? own : skeletons[0]), false); });
    }
    const pieces = !ground && inside.some((p) => /\.(pbk|m3d)$/.test(p.path)); // its picture is a sheet of loose pieces, which shows nothing
    if (!pieces) for (const f of new Set([...named(item), ...inside.map((p) => p.path)])) if (PIC.test(f) && !/\/fx\//.test(f)) tries.push(() => flat(get, f, f.startsWith('world/pictures/') && item.SCALE?.every((v) => v > 0) ? item.SCALE : undefined));
    const end = Date.now() + 60000; for (const t of tries.slice(0, 40)) { if (Date.now() > end) break; let c = null; try { c = t(); } catch { /* the next way */ } if (good(c)) return c.png(); }
  } catch { /* nothing that can be drawn */ } return null;
}

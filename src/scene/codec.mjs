// Reads and writes cooked UbiArt objects (big-endian) from a generated layout file.
// The same layout walk drives both directions, so reading and writing cannot drift apart.
import { stringId } from './stringid.mjs';

export class FormatError extends Error {}
const hex = (v) => '0x' + v.toString(16);

class Reader {
  constructor(buf) { this.b = buf; this.p = 0; this.reading = true; }
  need(n) { if (this.p + n > this.b.length) throw new FormatError(`needs ${n} bytes past end of file`); }
  u32() { this.need(4); const v = this.b.readUInt32BE(this.p); this.p += 4; return v; }
  u8() { this.need(1); return this.b[this.p++]; }
  // NaN bit patterns are not preserved by JS numbers, so keep those as {bits}.
  f32() { const v = this.u32(); const f = this.b.readFloatBE(this.p - 4); return Number.isNaN(f) ? { bits: v } : f; }
  str() { const n = this.u32(); if (n > 4096) throw new FormatError(`string length ${n}`); this.need(n); const s = this.b.toString('latin1', this.p, this.p + n); if (/[\x00-\x08\x0e-\x1f]/.test(s)) throw new FormatError('control characters in string'); this.p += n; return s; }
}
class Writer {
  constructor() { this.b = Buffer.alloc(1 << 16); this.p = 0; this.reading = false; }
  room(n) { if (this.p + n > this.b.length) { const b = Buffer.alloc(Math.max(this.b.length * 2, this.p + n)); this.b.copy(b, 0, 0, this.p); this.b = b; } }
  u32(v) { this.room(4); this.b.writeUInt32BE(v >>> 0, this.p); this.p += 4; }
  u8(v) { this.room(1); this.b[this.p++] = v; }
  f32(v) { if (typeof v === 'object') return this.u32(v.bits); this.room(4); this.b.writeFloatBE(v, this.p); this.p += 4; }
  str(v) { this.u32(v.length); this.room(v.length); this.b.write(v, this.p, 'latin1'); this.p += v.length; }
  done() { return this.b.subarray(0, this.p); }
}

const bool = (r, v, w) => { if (!r.reading) return r[w](typeof v === 'number' ? v : +v); const x = r[w](); if (x > 1) throw new FormatError(`bool is ${hex(x)}`); return x === 1; };
const floats = (n) => (r, v) => { if (!r.reading) { for (let i = 0; i < n; i++) r.f32(v[i]); return; } const a = []; for (let i = 0; i < n; i++) a.push(r.f32()); return a; };
const u32 = (r, v) => (r.reading ? r.u32() : r.u32(v));
const f32 = (r, v) => (r.reading ? r.f32() : r.f32(v));
const str = (r, v) => (r.reading ? r.str() : r.str(v));

function path(r, v) {
  if (!r.reading) {
    r.str(v.dir); r.str(v.file);
    const full = v.dir + v.file;
    r.u32(v.hash ?? (full ? stringId(full) : 0xffffffff)); r.u32(v.flags ?? 0);
    return;
  }
  const o = { dir: r.str(), file: r.str() }, hash = r.u32(), flags = r.u32();
  const full = o.dir + o.file, want = full ? stringId(full) : 0xffffffff;
  // Some shipped files leave the hash of a non-empty path unset; anything else means misalignment.
  if (hash !== want) { if (full && hash !== 0xffffffff) throw new FormatError(`path hash ${hex(hash)} does not match "${full}"`); o.hash = hash; }
  if (flags) o.flags = flags;
  return o;
}

const i32 = (r, v) => (r.reading ? r.u32() | 0 : r.u32(v));
const u16 = (r, v) => { if (!r.reading) { r.u8(v >> 8); r.u8(v & 255); return; } const h = r.u8(); return (h << 8) | r.u8(); };
const b8 = (r, v) => { if (!r.reading) { for (const x of Buffer.from(v, 'hex')) r.u8(x); return; } const a = []; for (let i = 0; i < 8; i++) a.push(r.u8()); return Buffer.from(a).toString('hex'); };
// Stored blue, green, red, alpha; exposed as [r, g, b, a].
const f4 = floats(4);
const color = (r, v) => { if (!r.reading) return f4(r, [v[2], v[1], v[0], v[3]]); const [b, g, d, a] = f4(r); return [d, g, b, a]; };

export const PRIMITIVES = {
  u8: (r, v) => (r.reading ? r.u8() : r.u8(v)),
  u32, i32, u16, b8, id: u32, enum: u32, string: str, path,
  f32, vec2: floats(2), vec3: floats(3), color, mat44: floats(16),
  bool8: (r, v) => bool(r, v, 'u8'),
};

const CMP = { '==': (a, b) => a === b, '!=': (a, b) => a !== b, '<': (a, b) => a < b, '>': (a, b) => a > b, '<=': (a, b) => a <= b, '>=': (a, b) => a >= b };

export class Codec {
  constructor(schema) { this.s = schema; }

  /** Parse a whole file. `root` is a class id (hex) or a layout function name. */
  read(buf, root, opts = {}) {
    const r = new Reader(buf); r.trail = []; Object.assign(r, opts);
    try {
      const version = r.u32();
      if (version !== 1) throw new FormatError(`file version ${version}`);
      const value = this.object(r, this.fn(root));
      if (r.p !== buf.length) throw new FormatError(`${buf.length - r.p} bytes left over`);
      return value;
    } catch (e) { if (e instanceof FormatError) { e.offset = r.p; e.trail = r.trail.slice(); e.message += ` at ${hex(r.p)} in ${r.trail.slice(-7).join(' > ')}`; } throw e; }
  }
  write(value, root) {
    const w = new Writer(); w.trail = []; w.u32(1); this.object(w, this.fn(root), value); return w.done();
  }
  fn(root) { return this.s.classes[root]?.fn ?? root; }

  object(r, fn, v) {
    const out = r.reading ? {} : v, byOff = new Map(), used = new Map();
    this.ops(r, this.s.types[fn], out, byOff, used, fn);
    return out;
  }
  /** Returns true when the layout ended early inside a branch. */
  ops(r, list, o, byOff, used, fn) {
    if (!list) throw new FormatError(`no layout ${fn}`);
    for (const op of list) {
      if (op.op === 'field') {
        const n = used.get(op.name) ?? 0; used.set(op.name, n + 1);
        const key = n ? `${op.name}#${n + 1}` : op.name; // a few classes write one name twice
        r.trail.push(key);
        if (r.reading) o[key] = this.value(r, op); else { if (!(key in o)) throw new FormatError(`missing field ${key}`); this.value(r, op, o[key]); }
        r.trail.pop();
        if (op.off !== undefined) byOff.set(op.off, o[key]);
      } else if (op.op === 'base') this.ops(r, this.s.types[op.fn], o, byOff, used, op.fn);
      else if (op.op === 'if') { if (this.ops(r, this.test(op.c, byOff) ? op.a : op.b, o, byOff, used, fn)) return true; }
      else if (op.op === 'return') return true;
      else throw new FormatError(`layout ${fn}: ${op.why}`);
    }
  }
  test(c, byOff) {
    if (c.not) return !this.test(c.not, byOff);
    if (c.and) return c.and.every((x) => this.test(x, byOff));
    if (c.or) return c.or.some((x) => this.test(x, byOff));
    if (!byOff.has(c.off)) throw new FormatError(`condition on unread field +${hex(c.off)}`);
    let v = byOff.get(c.off);
    v = typeof v === 'boolean' ? +v : v === null ? 0 : typeof v === 'object' ? 1 : Number.isInteger(v) ? v | 0 : v; // null pointer = 0
    if (c.mask !== undefined) v &= c.mask;
    return CMP[c.cmp](v, c.v);
  }
  value(r, t, v) {
    const prim = PRIMITIVES[t.type];
    if (prim) return prim(r, v);
    switch (t.type) {
      case 'object': return this.object(r, t.fn, v);
      case 'nullable': {
        const on = bool(r, r.reading ? undefined : v !== null, 'u32');
        if (r.reading) return on ? this.value(r, t.of) : null;
        if (v !== null) this.value(r, t.of, v);
        return;
      }
      case 'list': {
        if (!r.reading) { r.u32(v.length); for (const x of v) this.value(r, t.of, x); return; }
        const n = r.u32(); if (n > r.b.length - r.p) throw new FormatError(`list length ${n}`);
        const a = []; for (let i = 0; i < n; i++) { r.trail.push(i); a.push(this.value(r, t.of)); r.trail.pop(); } return a;
      }
      case 'generic': {
        if (!r.reading) { if (v === null) return r.u32(0xffffffff); r.u32(parseInt(v.$class, 16)); this.object(r, this.fn(v.$class), v); return; }
        const id = r.u32(); if (id === 0xffffffff) return null;
        const k = id.toString(16); if (!this.s.classes[k]) throw new FormatError(`unknown class ${k}`);
        r.trail.push(k); const o = { $class: k, ...this.object(r, this.fn(k)) }; r.trail.pop(); return o;
      }
      default: throw new FormatError(`unsupported type ${t.type} ${t.why ?? ''}`);
    }
  }
}

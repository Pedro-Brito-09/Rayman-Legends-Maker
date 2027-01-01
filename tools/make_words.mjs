// Makes mod/src/words.json: what the text form of the game's files needs to know besides the layout. Class names, how much memory each kind of object takes, and the value a setting has in most of the game's own files.
// Usage: node tools/make_words.mjs "<game folder>" <file with one possible class name per line>
import fs from 'node:fs'; import path from 'node:path';
import { Codec } from '../src/scene/codec.mjs'; import { Ipk } from '../src/scene/ipk.mjs'; import { stringId } from '../src/scene/stringid.mjs';
const [, , game, words] = process.argv, schema = JSON.parse(fs.readFileSync(new URL('../src/scene/schema.json', import.meta.url)));
const names = {}; for (const w of fs.readFileSync(words, 'latin1').split(/\r?\n/)) { const id = stringId(w).toString(16); if (w && schema.classes[id]) names[id] ??= w; }
const many = new Map(), count = (kind, at, v) => { const k = `${kind} ${at}`; let m = many.get(k); if (!m) many.set(k, m = new Map()); m.set(v, (m.get(v) ?? 0) + 1); }, most = (m) => [...m].sort((a, b) => b[1] - a[1])[0][0];
const plain = new Set(['u8', 'u32', 'i32', 'u16', 'id', 'enum', 'f32', 'vec2', 'vec3', 'color', 'bool8', 'string']);
class Sized extends Codec {
  object(r, fn, v) { const size = r.u32(), o = super.object(r, fn, v); o.$size = size; count('size', fn, size); return o; }
  ops(r, list, o, byOff, used, fn) { const end = super.ops(r, list, o, byOff, used, fn); for (const f of list) if (f.op === 'field' && plain.has(f.type) && f.name in o) count('usual', `${fn} ${f.name}`, JSON.stringify(o[f.name])); return end; }
  value(r, t, v) { const o = super.value(r, t, v); if (t.type === 'generic' && o) count('class', o.$class, o.$size); return o; }
}
const codec = new Sized(schema), ipk = new Ipk(path.join(game, 'Bundle_PC.ipk')); let read = 0, all = 0;
for (const e of ipk.entries) if (/\.(tpl|fcg|gmt|msh|isg)\.ckd$/.test(e.path)) { const b = ipk.read(e); all++; if (b.length < 16 || b.readUInt32BE(0) !== 1) continue; try { codec.read(Buffer.concat([b.subarray(0, 4), b.subarray(12)]), b.readUInt32BE(8).toString(16)); read++; count('class', b.readUInt32BE(8).toString(16), b.readUInt32BE(12)); } catch { /* the rest of the files says enough */ } }
const out = { names, sizes: {}, classes: {}, usual: {} }, nothing = new Set(['0', '""', 'false', '[0,0]', '[0,0,0]', '[0,0,0,0]']);
for (const [k, m] of many) { const [kind, at, field] = k.split(' '); if (kind === 'size') out.sizes[at] = most(m); else if (kind === 'class') out.classes[at] = most(m); else { const v = most(m), t = schema.types[at] && v; if (!nothing.has(t)) (out.usual[at] ??= {})[field] = JSON.parse(v); } }
fs.writeFileSync(new URL('../mod/src/words.json', import.meta.url), JSON.stringify(out)); console.log(`${read} of ${all} files, ${Object.keys(names).length} names, ${Object.keys(out.sizes).length} sizes, ${Object.keys(out.classes).length} classes`);

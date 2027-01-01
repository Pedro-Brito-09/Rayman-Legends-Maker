// Whether a file is what its name says, as far as that can be told without the game. Everything here reads files from strangers: never past the end, never run.
import { readActor, readScene } from '../../src/scene/index.mjs'; import { readBank, readBones, readMoves } from './draw.mjs';
const bad = (t) => { throw new Error(t); };

/** A cooked picture: { w, h }. Its size must be that of its pixels. */
export function picture(c) {
  if (c.length < 180 || c.toString('latin1', 4, 8) !== 'TEX\0') bad('it is no cooked picture'); const from = c.readUInt32BE(8); if (from < 12 || from > 256 || from + 128 > c.length) bad('its beginning is damaged');
  const b = c.subarray(from), u = (o) => b.readUInt32LE(o), w = u(16), h = u(12), most = Math.max(1, u(28)), kind = b.toString('latin1', 84, 88), packed = /^DXT[135]$/.test(kind); if (b.toString('latin1', 0, 4) !== 'DDS ' || u(4) !== 124) bad('there is no picture in it'); if (!w || !h || w > 4096 || h > 4096 || most > 13) bad(`its size makes no sense (${w} by ${h})`);
  if (!packed && (u(84) || ![8, 16, 24, 32].includes(u(88)))) bad('its pixels are of a kind the game does not use'); if (u(112) & 0x200200) bad('it is not a flat picture'); let n = 128; for (let k = 0, x = w, y = h; k < most; k++, x = Math.max(1, x >> 1), y = Math.max(1, y >> 1)) n += packed ? ((x + 3) >> 2) * ((y + 3) >> 2) * (kind === 'DXT1' ? 8 : 16) : x * y * u(88) / 8;
  if (b.length < n) bad('it is cut short'); if (b.length > n + 1024) bad('something else is hidden behind the picture'); return { w, h };
}
/** A cooked sound: { kind, channels, hz, data, block, seconds }. */
export function sound(b) {
  if (b.length < 0x4c || b.toString('latin1', 4, 8) !== 'RAKI') bad('it is no cooked sound'); const u = (o) => (o + 4 <= b.length ? b.readUInt32LE(o) : bad('it is cut short')), kind = b.toString('latin1', 12, 20), n = u(0x1c), part = {}; if (kind !== 'Win pcm ' && kind !== 'Win adpc') bad('it is not cooked for PC'); if (n < 2 || n > 16) bad('its beginning is damaged');
  for (let k = 0; k < n; k++) { const o = 0x24 + 12 * k, at = u(o + 4), size = u(o + 8); if (at + size > b.length || at < 0x24 + 12 * n) bad('it is cut short'); part[b.toString('latin1', o, o + 4)] = b.subarray(at, at + size); } const f = part['fmt '], data = part.data; if (!f || f.length < 16 || !data) bad('its beginning is damaged');
  const tag = f.readUInt16LE(0), channels = f.readUInt16LE(2), hz = f.readUInt32LE(4), block = f.readUInt16LE(12), bits = f.readUInt16LE(14); if (tag !== (kind === 'Win pcm ' ? 1 : 2) || channels < 1 || channels > 2 || hz < 8000 || hz > 384000) bad('its beginning makes no sense');
  if (tag === 1 ? bits !== 16 || block !== 2 * channels : bits !== 4 || block <= 7 * channels || block > 4096) bad('its samples are of a kind the game does not use'); if (!data.length || data.length % block > (tag === 1 ? 0 : block)) bad('it is cut short'); if (b.length - 0x24 - 12 * n - Object.values(part).reduce((s, x) => s + x.length, 0) > 1024 || Object.entries(part).some(([k, x]) => k !== 'data' && x.length > 65536)) bad('something else is hidden in it');
  if (tag === 2) for (let p = 0; p + 7 * channels <= data.length; p += block) for (let k = 0; k < channels; k++) if (data[p + k] > 6) bad('its samples are damaged'); const frames = tag === 1 ? data.length / block : Math.floor(data.length / block) * (2 + 2 * (block - 7 * channels) / channels); return { kind: tag, channels, hz, data, block, seconds: frames / hz };
}
/** A cooked sound as a .wav that every player can play. */
export function wav(b) { const s = sound(b), pcm = s.kind === 1 ? s.data : plain(s), h = Buffer.alloc(44); h.write('RIFF'); h.writeUInt32LE(36 + pcm.length, 4); h.write('WAVEfmt ', 8); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(s.channels, 22); h.writeUInt32LE(s.hz, 24); h.writeUInt32LE(s.hz * 2 * s.channels, 28); h.writeUInt16LE(2 * s.channels, 32); h.writeUInt16LE(16, 34); h.write('data', 36); h.writeUInt32LE(pcm.length, 40); return Buffer.concat([h, pcm]); }
const STEP = [230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230], A = [256, 512, 0, 192, 240, 460, 392], B = [0, -256, 0, 64, 0, -208, -232];
function plain({ data, block, channels: n }) { // Microsoft's ADPCM, as in mod/src/sound.cpp
  const blocks = Math.floor(data.length / block), out = Buffer.alloc(blocks * 2 * n * (2 + 2 * (block - 7 * n) / n)); let w = 0; const put = (x) => { w = out.writeInt16LE(x, w); };
  for (let at = 0; at + block <= data.length; at += block) { const v = Array.from({ length: n }, (_, k) => ({ a: A[data[at + k]], b: B[data[at + k]], step: data.readInt16LE(at + n + 2 * k), one: data.readInt16LE(at + 3 * n + 2 * k), two: data.readInt16LE(at + 5 * n + 2 * k) })); for (const s of v) put(s.two); for (const s of v) put(s.one);
    let k = 0; for (let o = at + 7 * n; o < at + block; o++) for (const q of [data[o] >> 4, data[o] & 15]) { const s = v[k], x = Math.max(-32768, Math.min(32767, ((s.one * s.a + s.two * s.b) >> 8) + (q > 7 ? q - 16 : q) * s.step)); s.two = s.one; s.one = x; s.step = Math.max(16, Math.min(1 << 20, (s.step * STEP[q]) >> 8)); put(x); k = (k + 1) % n; } } return out.subarray(0, w);
}

const starts = (version, first) => (b) => { if (b.length < 16 || b.readUInt32BE(0) !== version || (first && b.readUInt32BE(8) !== first)) bad('it does not begin like one'); };
/** By ending: what it is called, and how it is looked into. The ones with starts() are only looked at from outside. */
const KINDS = {
  tga: ['Pictures', picture], png: ['Pictures', picture], wav: ['Sounds', sound], isc: ['Scenes', (b) => void readScene(b)], tsc: ['Scenes', (b) => void readScene(b)], act: ['Objects', (b) => void readActor(b)], tpl: ['Objects', starts(1)],
  anm: ['Animations', (b) => void readMoves(b)], skl: ['Animations', (b) => void readBones(b)], pbk: ['Animations', (b) => void readBank(b)], a3d: ['Animations', starts(8)], m3d: ['Models', starts(5)], s3d: ['Models', starts(4)], msh: ['Surfaces', starts(1, 0xe6a935e1)], gmt: ['Surfaces', starts(1, 0x56ee53e6)], fcg: ['Surfaces', starts(1, 0xfeefd98d)],
  asc: ['Other files', starts(11)], isg: ['Other files', starts(1)], sgs: ['Other files', starts(1)], tfn: ['Other files', starts(1, 0x433a0c96)],
};
const PROGRAM = Buffer.from('This program cannot be run in DOS mode'), ELF = Buffer.from([0x7f, 0x45, 0x4c, 0x46, 1]);
/** What a file is: { group, about, loud }. `name` is as scenes call it, without .ckd. Throws, with the reason, if it is not what it says. */
export function inspect(name, b) {
  const [group, look] = KINDS[name.slice(name.lastIndexOf('.') + 1)] ?? bad('the game has no files of this kind'); if (b.includes(PROGRAM) || b.subarray(0, 4096).includes(ELF)) bad('there is a program in it');
  let r; try { r = look(b); } catch (e) { bad(e instanceof RangeError ? 'it is cut short or damaged' : e.message); } return { group, about: r?.w ? `${r.w} by ${r.h}` : r?.seconds !== undefined ? `${r.seconds < 10 ? r.seconds.toFixed(1) : Math.round(r.seconds)} seconds` : '', loud: r?.seconds !== undefined };
}

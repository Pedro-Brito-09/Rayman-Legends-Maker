// Music and sounds for the marketplace: from a .mp3, .ogg, .flac or .wav to a pack with one sound of the game's kind. mod/src/tune.cpp does the same on a player's own PC.
import { spawnSync } from 'node:child_process'; import fs from 'node:fs';
import { COOKED, LIMITS, readZip, Refused, sha, writeIpk } from './pack.mjs';
const no = (t) => { throw new Refused(t); };
export const HZ = 48000, LONGEST = 360, SONG = 10, LOUD = -16, TOP = .94; // seconds at most; from how many on it is music: stereo, and read from the disk while it plays; how loud it is made, in dB, and the highest peak
export const isSound = (n) => /\.(mp3|ogg|flac|wav)$/i.test(n) && !/(^|\/)(__MACOSX\/|\.)/.test(n);
/** Where the sound of an asset is, by the name the game calls it. Levels look for it there. */
export const soundFile = (id) => `world/sounds/${id}.wav`;

const sniff = (b) => (b.toString('latin1', 0, 4) === 'OggS' ? 'ogg' : b.toString('latin1', 0, 4) === 'fLaC' ? 'flac' : b.toString('latin1', 0, 4) === 'RIFF' && b.toString('latin1', 8, 12) === 'WAVE' ? 'wav' : b.toString('latin1', 0, 3) === 'ID3' || (b[0] === 0xff && (b[1] & 0xe0) === 0xe0) ? 'mp3' : '');
/** A .wav that needs no changes: 48000 Hz, 16 bit, one or two channels. Else null. */
function easy(b) { let f, d; for (let p = 12; p + 8 <= b.length;) { const n = b.readUInt32LE(p + 4), id = b.toString('latin1', p, p + 4), part = b.subarray(p + 8, p + 8 + n); if (id === 'fmt ') f = part; if (id === 'data') { d = part; break; } p += 8 + n + (n & 1); } if (!f || f.length < 16 || !d || f.readUInt16LE(0) !== 1 || f.readUInt32LE(4) !== HZ || f.readUInt16LE(14) !== 16) return null; const ch = f.readUInt16LE(2); if (ch !== 1 && ch !== 2) return null; const n = Math.floor(d.length / 2 / ch), o = new Int16Array(2 * n); for (let k = 0; k < n; k++) { o[2 * k] = d.readInt16LE(2 * ch * k); o[2 * k + 1] = d.readInt16LE(2 * ch * k + 2 * (ch - 1)); } return o; }
/** Another program reads what strangers send: as a user that may do nothing, without network and without our environment. */
function ffmpeg(b, kind) {
  if (process.platform !== 'linux') throw new Error('only on GitHub'); if (!fs.existsSync('/usr/bin/ffmpeg')) { const q = spawnSync('sudo', ['sh', '-c', 'apt-get update -qq && apt-get install -y -qq --no-install-recommends ffmpeg'], { stdio: 'inherit', timeout: 240000 }); if (q.status) throw new Error('ffmpeg cannot be installed'); }
  const r = spawnSync('sudo', ['unshare', '-n', 'setpriv', '--reuid=65534', '--regid=65534', '--clear-groups', '--no-new-privs', 'env', '-i', 'prlimit', '--as=2000000000', '--fsize=0', 'timeout', '90', '/usr/bin/ffmpeg', '-v', 'error', '-protocol_whitelist', 'pipe', '-f', kind, '-i', 'pipe:0', '-map', '0:a:0', '-t', String(LONGEST + 1), '-ac', '2', '-ar', String(HZ), '-c:a', 'pcm_s16le', '-f', 's16le', 'pipe:1'], { input: b, maxBuffer: 100 << 20 });
  if (r.status || !r.stdout?.length) { console.log(String(r.stderr).slice(0, 500), r.status, r.signal, r.error?.message); return null; } return new Int16Array(r.stdout.buffer.slice(r.stdout.byteOffset, r.stdout.byteOffset + (r.stdout.length & ~3)));
}
/** As the game wants it, from two channels at 48000 Hz. */
export function cook(s, name) {
  const n = s.length / 2, seconds = n / HZ; if (seconds < .05) no(`${name} is empty.`); if (seconds > LONGEST) no(`${name} is longer than ${LONGEST / 60} minutes.`); const song = seconds >= SONG, ch = song ? 2 : 1, x = new Float64Array(n * ch); for (let k = 0; k < n; k++) if (song) { x[2 * k] = s[2 * k]; x[2 * k + 1] = s[2 * k + 1]; } else x[k] = (s[2 * k] + s[2 * k + 1]) / 2;
  const w = Math.min(x.length, HZ * ch * .4), parts = []; let top = 0; for (let at = 0; at < x.length; at += w) { let e = 0, k = at; for (; k < Math.min(x.length, at + w); k++) { e += x[k] * x[k]; top = Math.max(top, Math.abs(x[k])); } if (k - at > w / 2) parts.push(e / (k - at)); } if (top < 30) no(`${name} is silent.`);
  const most = Math.max(...parts), heard = parts.filter((e) => e > most * .01), loud = Math.sqrt(heard.reduce((a, e) => a + e, 0) / heard.length) / 32768, gain = Math.min(10 ** (LOUD / 20) / loud, TOP * 32768 / top); // pauses do not count
  const h = Buffer.alloc(0x4c), o = Buffer.alloc(x.length * 2); for (let k = 0; k < x.length; k++) o.writeInt16LE(Math.round(x[k] * gain), 2 * k); h.writeUInt32BE(11); h.write('RAKI', 4); h.write('Win pcm ', 12); [0x4c, 0x4c, 2, song ? 3 : 0].forEach((v, k) => h.writeUInt32LE(v, 0x14 + 4 * k)); h.write('fmt ', 0x24); h.writeUInt32LE(0x3c, 0x28); h.writeUInt32LE(16, 0x2c); h.write('data', 0x30); h.writeUInt32LE(0x4c, 0x34); h.writeUInt32LE(o.length, 0x38);
  h.writeUInt16LE(1, 0x3c); h.writeUInt16LE(ch, 0x3e); h.writeUInt32LE(HZ, 0x40); h.writeUInt32LE(HZ * 2 * ch, 0x44); h.writeUInt16LE(2 * ch, 0x48); h.writeUInt16LE(16, 0x4a); return { file: Buffer.concat([h, o]), song, seconds };
}
/** What one of several files is called: its name in the marketplace, and a short name that begins with that of the upload. */
export function callIt(path, info, taken, kind) {
  const name = path.slice(path.lastIndexOf('/') + 1).replace(/\.\w+$/, '').replace(/[^\x20-\x7e]+/g, ' ').replace(/[_\s]+/g, ' ').trim().slice(0, 40) || kind, slug = name.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-+|-+$/g, '') || kind.toLowerCase(), make = (end) => `${info.id.slice(0, 15)}-${slug.slice(0, 16 - end.length).replace(/-+$/, '')}${end}`;
  let id = make(''); for (let n = 2; taken.has(id); n++) id = make(`-${n}`); taken.add(id); return { id, name };
}
/** The sounds of an upload, each an asset of its own, in the same shape as buildAll() of pack.mjs gives. `rest` says whether there is something else in it. */
export function soundsOf(zip, info) {
  const top = readZip(zip), all = [...top.keys()].filter(isSound), rest = [...top.keys()].some((n) => /\.(ckd|ipk)$/i.test(n)); if (!all.length) return { list: [], rest: true }; if (all.length > LIMITS.bulk) no(`There are ${all.length} sounds in it. Up to ${LIMITS.bulk} can come in one zip.`); const many = rest || all.length > 1 || [...top.keys()].some((n) => /\.png$/i.test(n) && !/(^|\/)(__MACOSX\/|\.)/.test(n)), taken = new Set(); let time = 0;
  const list = all.sort().map((path) => {
    const plain = path.slice(path.lastIndexOf('/') + 1).replace(/\.\w+$/, ''), b = top.get(path)(), kind = sniff(b); if (!kind) no(`\`${plain.replace(/[^\w .-]/g, '')}\` is no .mp3, .ogg, .flac or .wav file, whatever its name says.`);
    const { id, name } = many ? callIt(path, info, taken, 'Sound') : info;
    const s = (kind === 'wav' && easy(b)) || ffmpeg(b, kind) || no(`"${name}" cannot be read. Save it again as .mp3 or .wav.`), c = cook(s, `"${name}"`); if ((time += c.seconds) > 3600) no('Together the sounds are longer than an hour. Send them in several zips.'); const f = soundFile(id), ipk = writeIpk([[`${COOKED}${f}.ckd`, c.file], ['pack.json', Buffer.from(JSON.stringify({ id, name }))]]);
    return { id, name, ipk, hashes: { [f]: sha(c.file).slice(0, 16) }, sha256: sha(ipk), files: [f], scenes: [f], bytes: c.file.length, things: [{ ref: f, file: f, kind: c.song ? 'M' : 'N', name }], notes: { replaced: [], left: [], broken: [], missing: [], unused: [] }, seconds: c.seconds };
  }); return { list, rest, taken };
}

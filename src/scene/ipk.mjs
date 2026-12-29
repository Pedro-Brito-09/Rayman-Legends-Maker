// Read-only access to UbiArt .ipk archives (v5, big-endian). Never writes to the archive.
import fs from 'node:fs';
import zlib from 'node:zlib';

export class Ipk {
  constructor(file) {
    this.fd = fs.openSync(file, 'r');
    const head = this.bytes(0, 0x30);
    if (head.readUInt32BE(0) !== 0x50ec12ba) throw new Error(`${file} is not an ipk archive`);
    this.base = head.readUInt32BE(0x0c);
    const t = this.bytes(0, this.base); let p = 0x30;
    const u32 = () => { p += 4; return t.readUInt32BE(p - 4); };
    const u64 = () => { p += 8; return Number(t.readBigUInt64BE(p - 8)); };
    const str = () => { const n = u32(); p += n; return t.toString('latin1', p - n, p); };
    this.entries = [];
    for (let i = head.readUInt32BE(0x10); i > 0; i--) {
      const n = u32(), size = u32(), packed = u32(); u64();
      const offsets = Array.from({ length: n }, u64), path = str() + str(); u32(); u32();
      this.entries.push({ path, size, packed, offset: offsets[0] });
    }
  }
  bytes(pos, len) {
    const b = Buffer.alloc(len); let got = 0;
    while (got < len) { const n = fs.readSync(this.fd, b, got, len - got, pos + got); if (!n) throw new Error('archive is cut short'); got += n; }
    return b;
  }
  read(e) {
    const d = this.bytes(this.base + e.offset, e.packed || e.size);
    if (!e.packed) return d;
    try { return zlib.inflateSync(d); } catch { return zlib.inflateRawSync(d); }
  }
  close() { fs.closeSync(this.fd); }
}

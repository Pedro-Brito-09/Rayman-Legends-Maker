// UbiArt StringID: Bob Jenkins' 1996 hash over the uppercase text.
// Checked against all 980 path hashes in a real Legends archive.
export function stringId(text) {
  const s = Buffer.from(text.toUpperCase(), 'latin1');
  let a = 0x9e3779b9, b = 0x9e3779b9, c = 0, p = 0;
  const at = (i) => (p + i < s.length ? s[p + i] : 0);
  const mix = () => {
    a = (a - b - c) ^ (c >>> 13); b = (b - c - a) ^ (a << 8); c = (c - a - b) ^ (b >>> 13);
    a = (a - b - c) ^ (c >>> 12); b = (b - c - a) ^ (a << 16); c = (c - a - b) ^ (b >>> 5);
    a = (a - b - c) ^ (c >>> 3); b = (b - c - a) ^ (a << 10); c = (c - a - b) ^ (b >>> 15);
  };
  const w = (i) => at(i) | (at(i + 1) << 8) | (at(i + 2) << 16) | (at(i + 3) << 24);
  for (; p + 12 <= s.length; p += 12) { a = (a + w(0)) | 0; b = (b + w(4)) | 0; c = (c + w(8)) | 0; mix(); }
  a = (a + w(0)) | 0; b = (b + w(4)) | 0;
  c = (c + s.length + ((at(8) << 8) | (at(9) << 16) | (at(10) << 24))) | 0;
  mix();
  return c >>> 0;
}

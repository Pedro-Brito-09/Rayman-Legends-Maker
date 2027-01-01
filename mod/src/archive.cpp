#include "archive.h"

namespace {
struct Bits {
  const uint8_t* p; const uint8_t* end; uint32_t buf = 0; int n = 0; bool bad = false;
  uint32_t get(int count) {
    while (n < count) { if (p == end) { bad = true; return 0; } buf |= uint32_t(*p++) << n; n += 8; }
    uint32_t v = buf & ((1u << count) - 1); buf >>= count; n -= count; return v;
  }
};
struct Huffman {
  uint16_t count[16] = {}, symbol[288] = {};
  void build(const uint8_t* lengths, int n) {
    for (auto& c : count) c = 0;
    for (int i = 0; i < n; i++) count[lengths[i]]++;
    count[0] = 0;
    uint16_t at[16]; at[1] = 0;
    for (int i = 1; i < 15; i++) at[i + 1] = at[i] + count[i];
    for (int i = 0; i < n; i++) if (lengths[i]) symbol[at[lengths[i]]++] = uint16_t(i);
  }
  int decode(Bits& b) const {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
      code |= b.get(1); if (b.bad) return -1;
      if (code - count[len] < first) return symbol[index + code - first];
      index += count[len]; first = (first + count[len]) << 1; code <<= 1;
    }
    return -1;
  }
};
bool inflateRaw(Bits b, size_t size, Bytes& out) {
  static const uint16_t LB[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
  static const uint8_t LE[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
  static const uint16_t DB[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
  static const uint8_t ORDER[] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
  out.clear(); out.reserve(size);
  bool last;
  do {
    last = b.get(1);
    int type = b.get(2);
    if (b.bad || type == 3) return false;
    if (type == 0) {
      b.buf = 0; b.n = 0;
      if (b.end - b.p < 4) return false;
      size_t len = b.p[0] | b.p[1] << 8; b.p += 4;
      if (size_t(b.end - b.p) < len || out.size() + len > size) return false;
      out.insert(out.end(), b.p, b.p + len); b.p += len;
      continue;
    }
    uint8_t lengths[320] = {}; Huffman lit, dist;
    if (type == 1) {
      for (int i = 0; i < 288; i++) lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
      lit.build(lengths, 288);
      for (int i = 0; i < 30; i++) lengths[i] = 5;
      dist.build(lengths, 30);
    } else {
      int nl = b.get(5) + 257, nd = b.get(5) + 1, nc = b.get(4) + 4;
      if (b.bad || nl > 286 || nd > 30) return false;
      for (int i = 0; i < nc; i++) lengths[ORDER[i]] = uint8_t(b.get(3));
      lit.build(lengths, 19);
      for (auto& l : lengths) l = 0;
      for (int i = 0; i < nl + nd;) {
        int s = lit.decode(b);
        if (s < 0) return false;
        if (s < 16) { lengths[i++] = uint8_t(s); continue; }
        if (s == 16 && !i) return false;
        uint8_t v = s == 16 ? lengths[i - 1] : 0;
        int run = s == 16 ? 3 + b.get(2) : s == 17 ? 3 + b.get(3) : 11 + b.get(7);
        if (i + run > nl + nd) return false;
        while (run--) lengths[i++] = v;
      }
      uint8_t dl[30] = {};
      for (int i = 0; i < nd; i++) dl[i] = lengths[nl + i];
      lit.build(lengths, nl); dist.build(dl, nd);
    }
    for (;;) {
      int s = lit.decode(b);
      if (s < 0 || s > 285) return false;
      if (s == 256) break;
      if (s < 256) { if (out.size() == size) return false; out.push_back(uint8_t(s)); continue; }
      size_t len = LB[s - 257] + b.get(LE[s - 257]);
      int d = dist.decode(b);
      if (d < 0 || d > 29) return false;
      size_t far = DB[d] + b.get(d < 2 ? 0 : (d - 2) / 2);
      if (b.bad || far > out.size() || out.size() + len > size) return false;
      for (; len; len--) out.push_back(out[out.size() - far]);
    }
  } while (!last);
  return out.size() == size;
}
uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
}

bool inflate(const uint8_t* d, size_t n, size_t size, Bytes& out) {
  bool zlib = n > 2 && (d[0] & 15) == 8 && (d[0] << 8 | d[1]) % 31 == 0;
  if (zlib && inflateRaw({d + 2, d + n}, size, out)) return true;
  return inflateRaw({d, d + n}, size, out);
}

bool Archive::open(const std::wstring& file) {
  close(); f_ = _wfopen(file.c_str(), L"rb");
  uint8_t head[0x30];
  if (!f_ || fread(head, 1, sizeof head, f_) != sizeof head || be32(head) != 0x50ec12ba) return false;
  base_ = be32(head + 12);
  if (base_ < 0x30 || base_ > (64u << 20)) return false;
  Bytes t(base_); fseek(f_, 0, SEEK_SET);
  if (fread(t.data(), 1, base_, f_) != base_) return false;
  size_t p = 0x30; bool ok = true;
  auto u32 = [&]() -> uint32_t { if (p + 4 > t.size()) { ok = false; return 0; } p += 4; return be32(&t[p - 4]); };
  auto str = [&]() -> std::string { uint32_t n = u32(); if (!ok || n > t.size() - p) { ok = false; return {}; } p += n; return std::string(reinterpret_cast<char*>(&t[p - n]), n); };
  for (uint32_t i = be32(head + 16); i && ok; i--) {
    uint32_t n = u32(); Entry e{u32(), u32(), 0}; u32(); u32();
    for (uint32_t k = 0; k < n && ok; k++) { uint64_t o = uint64_t(u32()) << 32; o |= u32(); if (!k) e.offset = o; }
    std::string a = str(), b = str(); u32(); u32();
    if (ok) entries_.emplace(a + b, e);
  }
  return ok;
}

bool Archive::read(const std::string& path, Bytes& out) {
  auto it = entries_.find(path);
  if (it == entries_.end()) return false;
  const Entry& e = it->second; Bytes b; if (!raw(e, b)) return false;
  if (!e.packed) { out = std::move(b); return true; }
  return inflate(b.data(), b.size(), e.size, out);
}
bool Archive::raw(const Entry& e, Bytes& out) {
#ifdef READ_TEST
  if (broken) return false;
#endif
  const uint32_t n = e.packed ? e.packed : e.size; if (!f_ || e.size > (256u << 20) || n > (256u << 20) || e.offset > (1ull << 40)) return false; // a damaged table must not make us ask for all the memory
  if (n > (1u << 20)) { _fseeki64(f_, 0, SEEK_END); if (base_ + e.offset + n > uint64_t(_ftelli64(f_))) return false; }
  out.resize(n); return !_fseeki64(f_, int64_t(base_ + e.offset), SEEK_SET) && fread(out.data(), 1, n, f_) == n;
}

void GameFiles::open(const std::wstring& folder) {
  archives_.clear(); archives_.reserve(3);
  for (auto name : {L"Bundle_PC.ipk", L"persistentLoading_PC.ipk"}) { // a patch_PC.ipk is a mod's
    archives_.emplace_back();
    if (!archives_.back().open(folder + L"\\" + name)) archives_.pop_back();
  }
}
bool GameFiles::read(const std::string& path, Bytes& out) {
  for (auto& a : archives_) if (a.read(COOKED + path, out)) return true;
  return false;
}

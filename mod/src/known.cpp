#include "known.h"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

#ifndef KNOWN_INC // the modding API (api/) has lists of its own
#define KNOWN_INC "known.inc"
#define FIND_INC "find.inc"
#endif
namespace {
constexpr int SIZE = 32;
struct Sample { uint32_t rva; uint64_t moved; uint64_t sum; }; // `moved`: where addresses begin, which depend on where the game was loaded; from 3 bytes before
struct Place { uint32_t address; Sample samples[8]; };
constexpr Place PLACES[] = {
#include KNOWN_INC
};
struct Clue { uint32_t address, rva; uint8_t kind, len; int16_t off; int32_t add; uint16_t head; uint64_t wild, sum; }; // kind 0: the place itself, 1: code that names it, 2: a call to it, 3: code that may belong to a neighbour, 4: the only data that points to the function at `rva`
constexpr Clue CLUES[] = {
#include FIND_INC
};
struct Build { uint32_t built, size, address, there; };
constexpr Build BUILDS[] = {
#include "builds.inc"
};
bool readable(const uint8_t* p, size_t n) { for (const uint8_t* q = p; q < p + n;) { MEMORY_BASIC_INFORMATION m; if (!VirtualQuery(q, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false; q = static_cast<const uint8_t*>(m.BaseAddress) + m.RegionSize; } return true; }
bool matches(const uint8_t* image, uint32_t size, const Sample& s) {
  constexpr size_t ALL = SIZE + 6; if (s.rva < 3 || s.rva + SIZE + 3 > size || !readable(image + s.rva - 3, ALL)) return false;
  uint8_t b[ALL]; memcpy(b, image + s.rva - 3, ALL); const uint32_t by = uint32_t(reinterpret_cast<uintptr_t>(image)) - 0x400000;
  for (int k = 0; k < SIZE + 3; k++) if (s.moved >> k & 1) { uint32_t v; memcpy(&v, b + k, 4); v -= by; memcpy(b + k, &v, 4); }
  uint64_t h = 0xcbf29ce484222325ull; for (int k = 0; k < SIZE; k++) h = (h ^ b[k + 3]) * 0x100000001b3ull; return h == s.sum;
}
}

known::Found known::find(const uint8_t* image, const std::vector<uint32_t>& lose) {
  constexpr uint32_t REACH = 0x8000; Found out; auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(image + reinterpret_cast<const IMAGE_DOS_HEADER*>(image)->e_lfanew); const uint32_t size = nt->OptionalHeader.SizeOfImage;
  auto text = IMAGE_FIRST_SECTION(nt); const uint32_t lo = text->VirtualAddress, hi = std::min<uint32_t>(size, lo + text->Misc.VirtualSize); const bool fine = nt->FileHeader.NumberOfSections && hi > lo && readable(image + lo, hi - lo);
  constexpr size_t N = sizeof CLUES / sizeof *CLUES; std::vector<std::pair<uint32_t, uint32_t>> fits; // where the code of a clue is in the Steam version and here
  for (size_t c = 0; c < N;) {
    const uint32_t address = CLUES[c].address; std::vector<std::pair<uint32_t, int>> votes[2]; std::string said; uint32_t only = 0; const bool lost = std::find(lose.begin(), lose.end(), address) != lose.end(); // without and with the neighbours
    for (; c < N && CLUES[c].address == address; c++) {
      const Clue& q = CLUES[c]; if (!fine || lost) continue;
      if (q.kind == 4) { // classes that look alike have the same code, but each function of them is its own
        uint32_t to = 0; for (auto& [a, there] : out.places) if (a == q.rva + 0x400000) to = there - 0x400000 + uint32_t(reinterpret_cast<uintptr_t>(image)); int hits = 0; uint32_t hit = 0; if (!to || nt->FileHeader.NumberOfSections < 2) { said += " 4:unknown"; continue; }
        const uint32_t a = text[1].VirtualAddress, b = std::min<uint32_t>(size, a + text[1].Misc.VirtualSize); if (b > a && readable(image + a, b - a)) for (uint32_t p = (a + 3) & ~3u; p + 4 <= b; p += 4) { uint32_t v; memcpy(&v, image + p, 4); if (v == to) hit = p, hits++; }
        char note[24]; snprintf(note, sizeof note, hits == 1 ? " 4:%x" : hits ? " 4:many" : " 4:none", hit + 0x400000); said += note; if (hits == 1) only = hit; continue; } uint8_t is[64]; int n = 0; for (int k = 0; k < q.len; k++) if (!(q.wild >> k & 1)) is[n++] = uint8_t(k);
      const uint32_t from = std::max(lo, q.rva > REACH ? q.rva - REACH : 0), to = std::min(hi - q.len, q.rva + REACH); uint32_t hit = 0; int hits = 0;
      for (uint32_t p = from; p < to && hits < 2; p++) {
        const uint8_t* b = image + p; uint32_t head = 0; for (int k = 0; k < 4; k++) head = (head * 31 + b[is[k]]) & 0xffff; if (head != q.head) continue;
        uint64_t h = 0xcbf29ce484222325ull; for (int k = 0; k < n; k++) h = (h ^ b[is[k]]) * 0x100000001b3ull; if (h == q.sum) hit = p, hits++;
      }
      char note[40]; snprintf(note, sizeof note, " %d%+d:%s", q.kind, q.off, !hits ? "none" : hits > 1 ? "many" : ""); said += note; if (hits != 1) continue; fits.push_back({q.rva, hit}); uint32_t at = hit + uint32_t(int32_t(q.off)), v; if (q.kind == 1 || q.kind == 2) { if (at + 4 > size) continue; memcpy(&v, image + at, 4); at = q.kind == 1 ? v - uint32_t(reinterpret_cast<uintptr_t>(image)) + uint32_t(q.add) : at + 4 + v; }
      if (at >= size) continue; snprintf(note, sizeof note, "%x", at + 0x400000); said += note; for (int v2 = q.kind == 3; v2 < 2; v2++) { bool had = false; for (auto& [a, k] : votes[v2]) if (a == at) k++, had = true; if (!had) votes[v2].push_back({at, 1}); }
    }
    uint32_t sure = only; for (auto& v : votes) { std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second > b.second; }); if (!sure && !v.empty() && (v.size() == 1 || v[0].second > v[1].second * 2)) sure = v[0].first; }
    if (!sure) for (auto& b : BUILDS) if (b.address == address && b.built == nt->FileHeader.TimeDateStamp && b.size == size) sure = b.there - 0x400000;
    if (sure) out.places.push_back({address, sure + 0x400000}); else { char name[16]; snprintf(name, sizeof name, " [%x", address); out.lost.push_back(address); out.votes += name + said + "]"; }
  }
  // What was found tells how far the code around a lost place has moved, so also about where that is. What is there goes into the log, as nobody has every version of the game.
  std::sort(fits.begin(), fits.end()); size_t left = 0x6000; const uint32_t base = uint32_t(reinterpret_cast<uintptr_t>(image));
  auto show = [&](uint32_t address, int kind, uint32_t spot, int32_t add) {
    auto above = std::lower_bound(fits.begin(), fits.end(), std::pair{spot, 0u}); if (fits.empty()) return; int32_t d[2]; auto moved = [](auto& f) { return int32_t(f.second - f.first); };
    d[0] = moved(above == fits.begin() ? *above : above[-1]); d[1] = moved(above == fits.end() ? above[-1] : *above); if (d[0] > d[1]) std::swap(d[0], d[1]);
    uint32_t from = std::max(int32_t(lo), int32_t(spot) + d[0] - 0x60), to = std::min(int32_t(hi), int32_t(spot) + d[1] + 0xa0); if (from >= to) return; const uint32_t most = uint32_t(std::min<size_t>(left, 0x800)); if (to - from > most) { from += (to - from - most) / 2; to = from + most; } if (to - from < 0x60) return; left -= to - from;
    char head[96]; snprintf(head, sizeof head, "look %x %d %x %d %x %x:", address, kind, spot + 0x400000, add, base, from + 0x400000); std::string line = head; constexpr char HEX[] = "0123456789abcdef"; for (uint32_t p = from; p < to; p++) line += HEX[image[p] >> 4], line += HEX[image[p] & 15]; out.look.push_back(line);
  };
  for (uint32_t address : out.lost) { const uint32_t rva = address - 0x400000; if (rva >= lo && rva < hi) show(address, 0, rva, 0); int n = 0; for (auto& q : CLUES) if (q.address == address && (q.kind == 1 || q.kind == 2) && n < 3) n++, show(address, q.kind, q.rva + uint32_t(int32_t(q.off)), q.add); }
  return out;
}

known::Look known::at(const uint8_t* image) {
  Look l; auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(image + reinterpret_cast<const IMAGE_DOS_HEADER*>(image)->e_lfanew); const uint32_t size = nt->OptionalHeader.SizeOfImage;
  for (auto& p : PLACES) { int have = 0, good = 0; for (auto& s : p.samples) if (s.rva) { have++; good += matches(image, size, s); } l.places++; if (!good) l.lost.push_back(p.address); else if (good < have) l.touched++; }
  return l;
}

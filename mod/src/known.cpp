#include "known.h"
#include <windows.h>
#include <algorithm>
#include <cstring>

namespace {
constexpr int SIZE = 32;
struct Sample { uint32_t rva; uint64_t moved; uint64_t sum; }; // `moved`: where addresses begin, which depend on where the game was loaded; from 3 bytes before
struct Place { uint32_t address; Sample samples[8]; };
constexpr Place PLACES[] = {
#include "known.inc"
};
struct Clue { uint32_t address, rva; uint8_t kind, len; int16_t off; int32_t add; uint16_t head; uint64_t wild, sum; }; // kind 0: the place itself, 1: code that names it, 2: a call to it
constexpr Clue CLUES[] = {
#include "find.inc"
};
bool readable(const uint8_t* p, size_t n) { for (const uint8_t* q = p; q < p + n;) { MEMORY_BASIC_INFORMATION m; if (!VirtualQuery(q, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false; q = static_cast<const uint8_t*>(m.BaseAddress) + m.RegionSize; } return true; }
bool matches(const uint8_t* image, uint32_t size, const Sample& s) {
  constexpr size_t ALL = SIZE + 6; if (s.rva < 3 || s.rva + SIZE + 3 > size || !readable(image + s.rva - 3, ALL)) return false;
  uint8_t b[ALL]; memcpy(b, image + s.rva - 3, ALL); const uint32_t by = uint32_t(reinterpret_cast<uintptr_t>(image)) - 0x400000;
  for (int k = 0; k < SIZE + 3; k++) if (s.moved >> k & 1) { uint32_t v; memcpy(&v, b + k, 4); v -= by; memcpy(b + k, &v, 4); }
  uint64_t h = 0xcbf29ce484222325ull; for (int k = 0; k < SIZE; k++) h = (h ^ b[k + 3]) * 0x100000001b3ull; return h == s.sum;
}
}

known::Found known::find(const uint8_t* image) {
  constexpr uint32_t REACH = 0x8000; Found out; auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(image + reinterpret_cast<const IMAGE_DOS_HEADER*>(image)->e_lfanew); const uint32_t size = nt->OptionalHeader.SizeOfImage;
  auto text = IMAGE_FIRST_SECTION(nt); const uint32_t lo = text->VirtualAddress, hi = std::min<uint32_t>(size, lo + text->Misc.VirtualSize); const bool fine = nt->FileHeader.NumberOfSections && hi > lo && readable(image + lo, hi - lo);
  constexpr size_t N = sizeof CLUES / sizeof *CLUES;
  for (size_t c = 0; c < N;) {
    const uint32_t address = CLUES[c].address; std::vector<std::pair<uint32_t, int>> votes;
    for (; c < N && CLUES[c].address == address; c++) {
      const Clue& q = CLUES[c]; if (!fine) continue; uint8_t is[64]; int n = 0; for (int k = 0; k < q.len; k++) if (!(q.wild >> k & 1)) is[n++] = uint8_t(k);
      const uint32_t from = std::max(lo, q.rva > REACH ? q.rva - REACH : 0), to = std::min(hi - q.len, q.rva + REACH); uint32_t hit = 0; int hits = 0;
      for (uint32_t p = from; p < to && hits < 2; p++) {
        const uint8_t* b = image + p; uint32_t head = 0; for (int k = 0; k < 4; k++) head = (head * 31 + b[is[k]]) & 0xffff; if (head != q.head) continue;
        uint64_t h = 0xcbf29ce484222325ull; for (int k = 0; k < n; k++) h = (h ^ b[is[k]]) * 0x100000001b3ull; if (h == q.sum) hit = p, hits++;
      }
      if (hits != 1) continue; uint32_t at = hit + uint32_t(int32_t(q.off)), v; if (q.kind) { if (at + 4 > size) continue; memcpy(&v, image + at, 4); at = q.kind == 1 ? v - uint32_t(reinterpret_cast<uintptr_t>(image)) + uint32_t(q.add) : at + 4 + v; }
      if (at >= size) continue; bool had = false; for (auto& [a, k] : votes) if (a == at) k++, had = true; if (!had) votes.push_back({at, 1});
    }
    std::sort(votes.begin(), votes.end(), [](auto& a, auto& b) { return a.second > b.second; });
    if (votes.empty() || (votes.size() > 1 && votes[0].second <= votes[1].second * 2)) out.lost.push_back(address); else out.places.push_back({address, votes[0].first + 0x400000});
  }
  return out;
}

known::Look known::at(const uint8_t* image) {
  Look l; auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(image + reinterpret_cast<const IMAGE_DOS_HEADER*>(image)->e_lfanew); const uint32_t size = nt->OptionalHeader.SizeOfImage;
  for (auto& p : PLACES) { int have = 0, good = 0; for (auto& s : p.samples) if (s.rva) { have++; good += matches(image, size, s); } l.places++; if (!good) l.lost.push_back(p.address); else if (good < have) l.touched++; }
  return l;
}

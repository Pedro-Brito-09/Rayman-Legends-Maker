#include "known.h"
#include <windows.h>
#include <cstring>

namespace {
constexpr int SIZE = 32;
struct Sample { uint32_t rva; uint64_t moved; uint64_t sum; }; // `moved`: where addresses begin, which depend on where the game was loaded; from 3 bytes before
struct Place { uint32_t address; Sample samples[8]; };
constexpr Place PLACES[] = {
#include "known.inc"
};
bool readable(const uint8_t* p, size_t n) { for (const uint8_t* q = p; q < p + n;) { MEMORY_BASIC_INFORMATION m; if (!VirtualQuery(q, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false; q = static_cast<const uint8_t*>(m.BaseAddress) + m.RegionSize; } return true; }
bool matches(const uint8_t* image, uint32_t size, const Sample& s) {
  constexpr size_t ALL = SIZE + 6; if (s.rva < 3 || s.rva + SIZE + 3 > size || !readable(image + s.rva - 3, ALL)) return false;
  uint8_t b[ALL]; memcpy(b, image + s.rva - 3, ALL); const uint32_t by = uint32_t(reinterpret_cast<uintptr_t>(image)) - 0x400000;
  for (int k = 0; k < SIZE + 3; k++) if (s.moved >> k & 1) { uint32_t v; memcpy(&v, b + k, 4); v -= by; memcpy(b + k, &v, 4); }
  uint64_t h = 0xcbf29ce484222325ull; for (int k = 0; k < SIZE; k++) h = (h ^ b[k + 3]) * 0x100000001b3ull; return h == s.sum;
}
}

known::Look known::at(const uint8_t* image) {
  Look l; auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(image + reinterpret_cast<const IMAGE_DOS_HEADER*>(image)->e_lfanew); const uint32_t size = nt->OptionalHeader.SizeOfImage;
  for (auto& p : PLACES) { int have = 0, good = 0; for (auto& s : p.samples) if (s.rva) { have++; good += matches(image, size, s); } l.places++; if (!good) l.lost.push_back(p.address); else if (good < have) l.touched++; }
  return l;
}

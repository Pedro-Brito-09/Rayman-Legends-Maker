// The player's own exe, patched in many ways, must be recognised; one in which things have moved must not.
#include "../src/known.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <sstream>
#include <string>
using Bytes = std::vector<uint8_t>;
constexpr uint32_t USED[] = {
#include "../out/used.inc"
};
uint32_t u32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
/** As Windows would load it. */
struct Loaded { uint8_t* p; uint32_t size; ~Loaded() { VirtualFree(p, 0, MEM_RELEASE); } };
Loaded load(const Bytes& f, uint32_t more = 0) {
  auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(&f[u32(&f[60])]); uint32_t size = nt->OptionalHeader.SizeOfImage + more; auto p = static_cast<uint8_t*>(VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
  memcpy(p, f.data(), 0x400); auto s = IMAGE_FIRST_SECTION(nt); for (int k = 0; k < nt->FileHeader.NumberOfSections; k++) memcpy(p + s[k].VirtualAddress, &f[s[k].PointerToRawData], std::min(s[k].SizeOfRawData, s[k].Misc.VirtualSize));
  uint32_t by = uint32_t(uintptr_t(p)) - 0x400000; auto d = nt->OptionalHeader.DataDirectory[5]; for (uint32_t a = d.VirtualAddress, e = a + d.Size; a < e;) { uint32_t page = u32(p + a), n = u32(p + a + 4); if (!n) break; for (uint32_t k = 8; k < n; k += 2) { uint16_t r; memcpy(&r, p + a + k, 2); if (r >> 12 == 3) { uint32_t v = u32(p + page + (r & 0xfff)) + by; memcpy(p + page + (r & 0xfff), &v, 4); } } a += n; }
  reinterpret_cast<IMAGE_NT_HEADERS32*>(p + u32(p + 60))->OptionalHeader.SizeOfImage = size; return {p, size};
}
int main(int, char** a) {
  std::ifstream in(a[1], std::ios::binary); const Bytes f((std::istreambuf_iterator<char>(in)), {}); if (f.empty()) return 2; int bad = 0; std::mt19937 r(5);
  auto check = [&](const uint8_t* p, bool want, const std::string& what) { auto l = known::at(p); if (l.same() != want) { printf("BAD %s: %u lost, %u touched\n", what.c_str(), unsigned(l.lost.size()), unsigned(l.touched)); bad++; } return l; };
  { Loaded x = load(f); auto l = check(x.p, true, "untouched"); if (l.touched) bad++, puts("BAD untouched is touched"); LARGE_INTEGER t0, t1, q; QueryPerformanceFrequency(&q); QueryPerformanceCounter(&t0); known::at(x.p); QueryPerformanceCounter(&t1); printf("%u places, loaded at %p, %.2f ms\n", unsigned(l.places), static_cast<void*>(x.p), double(t1.QuadPart - t0.QuadPart) * 1000 / double(q.QuadPart)); }
  const uint32_t TEXT = 0x9323ca; Loaded x = load(f, 0x10000); const Bytes clean(x.p, x.p + x.size); auto again = [&] { memcpy(x.p, clean.data(), clean.size()); };
  check(x.p, true, "a section more");
  for (uint32_t u : USED) { again(); uint8_t* p = x.p + u - 0x400000; if (u - 0x401000 < TEXT) { p[0] = 0xe9; for (int k = 1; k < 200; k++) p[k] = uint8_t(r()); } else for (int k = 0; k < 4; k++) p[k] = uint8_t(r()); check(x.p, true, "place overwritten " + std::to_string(u)); }
  again(); for (uint32_t u : USED) if (u - 0x401000 < TEXT) { uint8_t* p = x.p + u - 0x400000; p[0] = 0xe9; for (int k = 1; k < 5; k++) p[k] = uint8_t(r()); } auto l = check(x.p, true, "every function diverted"); printf("every function diverted: %u touched\n", unsigned(l.touched));
  int most = 0; for (int n = 0; n < 300; n++) { again(); int patches = 1 << (n % 12); for (int k = 0; k < patches; k++) { uint32_t at = 0x1000 + r() % (TEXT - 200), len = 1 + r() % 128; for (uint32_t q = 0; q < len; q++) x.p[at + q] = uint8_t(r()); } auto l = check(x.p, true, "random patches " + std::to_string(patches)); most = std::max(most, int(l.touched)); } printf("300 random mods of up to 2048 patches, up to %d places touched\n", most);
  for (int n = 0; n < 120; n++) { again(); uint32_t from = 0x1000 + r() % 0x3a0000, by = 1 + r() % 64; memmove(x.p + from + by, x.p + from, TEXT + 0x1000 - from - by); check(x.p, false, "code moved by " + std::to_string(by) + " from " + std::to_string(from)); }
  auto d = reinterpret_cast<IMAGE_NT_HEADERS32*>(x.p + u32(x.p + 60))->OptionalHeader.DataDirectory[5]; // data somewhere else: only the addresses in the code tell
  for (uint32_t by : {4u, 16u, 0x1000u}) { again(); for (uint32_t a = d.VirtualAddress, e = a + d.Size; a < e;) { uint32_t page = u32(&clean[a]), n = u32(&clean[a + 4]); if (!n) break; for (uint32_t k = 8; k < n; k += 2) { uint16_t q; memcpy(&q, &clean[a + k], 2); if (q >> 12 != 3) continue; uint8_t* p = x.p + page + (q & 0xfff); uint32_t v = u32(p); if (v - uint32_t(uintptr_t(x.p)) >= 0xa46000) { v += by; memcpy(p, &v, 4); } } a += n; } check(x.p, false, "data moved by " + std::to_string(by)); }
  again(); memset(x.p + 0x1000, 0, TEXT); check(x.p, false, "empty"); { HMODULE other = GetModuleHandleA("kernel32.dll"); check(reinterpret_cast<uint8_t*>(other), false, "another program"); }
  { // a class whose code looks like its neighbour's, as in a build a player had: the clues name two places, but only one has the function
    auto at = [&] { uint32_t is = 0; for (auto& [a, there] : known::find(x.p).places) if (a == 0xd9ac9c) is = there; return is; }; again(); for (uint32_t u : {0x60b06cu, 0x60c13cu}) { uint32_t v = u32(x.p + u - 0x400000) + 0x138; memcpy(x.p + u - 0x400000, &v, 4); } for (int k = 0; k < 32; k++) x.p[0x55ce28 + k] = uint8_t(r());
    if (at() != 0xd9ac9c) printf("BAD look-alike classes: %x\n", at()), bad++; }
  { std::ifstream list("others.txt"); std::string row; int all = 0; double slowest = 0; while (std::getline(list, row)) { std::istringstream w(row); int k; w >> k; std::ifstream b("other" + std::to_string(k) + ".bin", std::ios::binary); Bytes o((std::istreambuf_iterator<char>(b)), {});
      auto p = static_cast<uint8_t*>(VirtualAlloc(nullptr, o.size(), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)); memcpy(p, o.data(), o.size()); { std::ifstream r("other" + std::to_string(k) + ".fix", std::ios::binary); Bytes n((std::istreambuf_iterator<char>(r)), {}); for (size_t j = 0; j + 4 <= n.size(); j += 4) { uint32_t v = u32(p + u32(&n[j])) + uint32_t(uintptr_t(p)) - 0x400000; memcpy(p + u32(&n[j]), &v, 4); } }
      if (known::at(p).same()) { printf("BAD other build %d passes for the Steam one\n", k); bad++; }
      LARGE_INTEGER t0, t1, q; QueryPerformanceFrequency(&q); QueryPerformanceCounter(&t0); auto f = known::find(p); QueryPerformanceCounter(&t1); slowest = std::max(slowest, double(t1.QuadPart - t0.QuadPart) * 1000 / double(q.QuadPart)); std::map<uint32_t, uint32_t> got(f.places.begin(), f.places.end());
      { std::ofstream log("other" + std::to_string(k) + ".log"); constexpr size_t n = sizeof USED / sizeof *USED, GROUP = 8; for (size_t from = 0; from < n; from += GROUP) { std::vector<uint32_t> lose(USED + from, USED + std::min(n, from + GROUP)); for (auto& l : known::find(p, lose).look) log << "00:00:00.000 " << l << "\n"; } }
      for (uint32_t u : USED) { uint32_t want; w >> want; auto g = got.find(u); uint32_t is = g == got.end() ? 0 : g->second; if (!is && (u == 0xe13b5c || u == 0xe13b60)) continue; /* only Steam has them, the mod does without */ if (is != want) { printf("BAD other build %d: %x is at %x, not at %x\n", k, u, want, is); bad++; } else all++; } VirtualFree(p, 0, MEM_RELEASE); }
    printf("other builds: %d places found, %.0f ms at most\n", all, slowest); }
  printf("%d bad\n", bad); return bad ? 1 : 0;
}

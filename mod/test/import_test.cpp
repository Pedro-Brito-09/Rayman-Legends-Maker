// Opens scenes as levels, writes them again and compares every piece's place with where the game itself had put it.
//   import_test <game> [part of a scene's name] [stock]
#include <windows.h>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include "../src/import.h"
void logf(const char*, ...) {}
int wmain(int n, wchar_t** a) {
  Catalog c; std::wstring game = a[1]; if (!c.open(game)) return 1; ImportSource src; bool stock = n > 3; if (!src.open(game + (stock ? L"\\Bundle_PC.ipk" : L"\\patch_PC.ipk"))) { puts("cannot open"); return 1; }
  std::string want; if (n > 2) for (wchar_t* p = a[2]; *p; p++) want += char(*p); int bad = 0, done = 0; ImportReport all; std::map<std::string, int> missing; int skip = 0;
  for (auto& s : src.scenes()) {
    if (s.find("/ui/") != std::string::npos || s.rfind("world/", 0) != 0 || s.find(want) == std::string::npos) continue; if (stock && n > 4 && skip++ % _wtoi(a[4])) continue;
    ULONGLONG t = GetTickCount64(); Importer i(c); Level l; std::string why; if (!i.open(src, s, l, why)) { printf("-- %s: %s\n", s.c_str(), why.c_str()); if (why.find("nothing") == std::string::npos) bad++; continue; }
    auto& r = i.report(); Cook k(c); Bytes b; bool cooked = k.level(l, true, nullptr, b); std::string text = l.save(); if (const char* to = getenv("IMPORT_OUT")) if (FILE* o = fopen(to, "wb")) { fwrite(text.data(), 1, text.size(), o); fclose(o); }
    printf("%s: %d objects, %d ground, %d moving, %d still, %d unknown, %d simplified, %d cut, start %d exit %d, %u KB, %llu ms%s\n", s.c_str(), r.objects, r.grounds, r.moving, r.still, r.unknown, r.simplified, r.cut, r.start, r.exit, unsigned(text.size() >> 10), GetTickCount64() - t, cooked ? "" : (" NOT WRITTEN: " + k.error()).c_str()); all.checked += r.checked; all.astray += r.astray; for (auto& [m, q] : r.why) all.why[m] += q; bad += !cooked; done++;
    all.objects += r.objects; all.grounds += r.grounds; all.moving += r.moving; all.still += r.still; all.unknown += r.unknown; all.simplified += r.simplified; for (auto& [m, q] : r.missing) missing[m] += q;
  }
  printf("ALL %d scenes: %d objects, %d ground, %d moving, %d still, %d unknown, %d simplified; %d bad\n", done, all.objects, all.grounds, all.moving, all.still, all.unknown, all.simplified, bad); int shown = 0; for (auto& [m, q] : missing) if (shown++ < 25) printf("  missing %d x %s\n", q, m.c_str());
  printf("places checked %d, astray %d\n", all.checked, all.astray); std::vector<std::pair<int, std::string>> w; for (auto& [m, q] : all.why) w.push_back({-q, m}); std::sort(w.begin(), w.end()); for (size_t k = 0; k < w.size() && k < 22; k++) printf("  still %d x %s\n", -w[k].first, w[k].second.c_str());
  return bad;
}

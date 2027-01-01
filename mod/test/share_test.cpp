// Run by share.mjs: makes the file to upload, as the Share page of the editor does.
#include <windows.h>
#include <cstdio>
#include <filesystem>
#include <set>
#include "../src/pack.h"
#include "../src/share.h"
#include "../src/catalog.h"
#include "../src/mend.h"
void logf(const char*, ...) {}
int wmain(int n, wchar_t** a) {
  if (n == 3) { std::string s; for (const wchar_t* c = a[2]; *c; c++) s += char(*c); printf("%s", share::shortName(s).c_str()); return 0; }
  if (n == 5 && a[1][0] == L'c') { std::vector<std::pair<std::string, Bytes>> parts; const std::string bad = share::cooked(a[2], parts); if (!bad.empty()) { printf("%s", bad.c_str()); return 1; } std::vector<pack::Blob> all; for (auto& [p, d] : parts) { const uint32_t k = uint32_t(d.size()); all.push_back({p, k, 0, nullptr, {}, std::move(d)}); } return !pack::write(a[3], all); }
  auto text = [](const std::string& s) { printf("%s", s.c_str()); }; std::wstring name;
  if (n == 5 && a[1][0] == L'k') { Archive in; Catalog c; if (!c.open(a[4]) || !in.open(a[2])) return 2; std::vector<pack::Blob> all; for (auto& [path, e] : in.entries()) { const std::string f = path.substr(20, path.size() - 24); std::vector<std::string> failed; for (auto& s : mend::scenes(c.codec(), {f}, [&](const std::string&, Bytes& b) { return in.read(path, b); }, [](const std::string&) { return false; }, failed)) { const uint32_t k = uint32_t(s.data.size()); all.push_back({f, k, 0, nullptr, {}, std::move(s.data)}); } } return !pack::write(a[3], all); } // a scene for each file on its own
  if (n == 5 && a[1][0] == L'a') { PackReport r; Pack p; p.id = "one"; p.name = "One"; p.own = true; std::string bad = pack::make(a[3], {{a[2], p}}, "", r); if (bad.empty()) bad = pack::swap(a[3]); if (!bad.empty()) { text(bad); return 1; } for (auto& q : pack::read(a[3])) if (q.id == "one") for (auto& t : q.things) { text(t.ref + "|" + t.file + "|" + t.kind); for (auto& f : q.files) text("|" + f); } return 0; }
  if (n == 5 && a[1][0] == L'b') { const std::string bad = share::bring(a[2], a[3], name); printf("%s%ls", bad.c_str(), name.c_str()); return !bad.empty(); }
  if (n == 5 && a[1][0] == L'x') { // things of the game as text, and cooked again. a[2]: a name, or * for all of them
    Catalog c; if (!c.open(a[4])) return 2; std::string want; for (const wchar_t* q = a[2]; *q; q++) want += char(*q); int fine = 0, none = 0, k = 0; std::set<std::string> done;
    for (auto& e : c.entries()) { if (!e.tested() || (want != "*" && e.title() != want) || !done.insert(e.file).second) continue; if (const std::string bad = share::asText(c, e.ref, a[3], name); !bad.empty()) { none++; if (want != "*") text(bad); continue; } if (want != "*") { printf("%ls", name.c_str()); return 0; }
      std::vector<std::pair<std::string, Bytes>> parts; const std::string bad = share::cooked(std::wstring(a[3]) + L"\\" + name, parts); if (!bad.empty()) { printf("%s: %s\n", e.file.c_str(), bad.c_str()); continue; } std::set<std::string> mine; for (auto& p : parts) mine.insert(p.first.substr(20, p.first.size() - 24)); std::vector<std::string> failed;
      const auto made = mend::scenes(c.codec(), mine, [&](const std::string& f, Bytes& d) { for (auto& p : parts) if (p.first.substr(20, p.first.size() - 24) == f) { d = p.second; return true; } return false; }, [&](const std::string& f) { return c.has(f); }, failed); if (made.size() != 1 || !failed.empty()) printf("%s: %zu scenes\n", e.file.c_str(), made.size()); else fine++; std::error_code x; std::filesystem::remove_all(std::filesystem::path(a[3]) / name, x); if (++k > 4000) break; }
    printf("%d fine, %d without", fine, none); return 0; }
  if (n == 5 && a[1][0] == L'h') return !share::hasCooked(a[2]);
  if (n < 5) return 2; std::wstring file; const std::string bad = share::make(a[2], "my-thing-1", a[3], file); printf("%s%ls", bad.c_str(), file.substr(file.rfind(L'\\') + 1).c_str()); return !bad.empty();
}

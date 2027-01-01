// Every file of the game as text and back has to be the same file again. And files written by hand: what is missing, what is wrong.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <algorithm>
#include <fstream>
#include <sstream>
#include "../src/archive.h"
#include "../src/scene.h"
static int bad = 0; static void check(bool ok, const char* what) { if (!ok) { bad++; printf("BAD %s\n", what); } else printf("ok %s\n", what); }
int wmain(int argc, wchar_t** argv) {
  const int part = argc > 2 ? _wtoi(argv[2]) : 0, of = argc > 3 ? _wtoi(argv[3]) : 1; std::ifstream in(LAYOUT_FILE); std::stringstream all_; all_ << in.rdbuf(); const std::string layout = all_.str(); SceneCodec codec(layout); Archive a; if (!a.open(std::wstring(argv[1]) + L"\\Bundle_PC.ipk")) { printf("BAD no game\n"); return 1; }
  std::map<std::string, int> same, kept, lost; int n = 0, shown = 0; double most = 0;
  std::vector<std::string> names; for (auto& [f, e] : a.entries()) names.push_back(f); std::sort(names.begin(), names.end());
  for (auto& f : names) {
    const size_t dot = f.rfind(".ckd"); if (dot == f.npos || dot + 4 != f.size()) continue; const std::string path = f.substr(0, dot), end = path.substr(std::min(path.size(), path.rfind('.'))); if (!SceneCodec::hasText(end) || n++ % of != part) continue; if (argc < 5 && (end == ".isc" || end == ".tsc") && n / of % 6) continue; // scenes are large: a sixth of them, unless all are asked for
    Bytes b, c; if (!a.read(f, b)) continue; const std::string t = codec.text(b, end); if (t.empty()) { lost[end]++; if (shown++ < 6) printf("no text: %s: %s\n", path.c_str(), codec.error().c_str()); continue; } most = std::max(most, double(t.size()));
    if (!codec.cook(t, end, c)) { printf("BAD %s: %s\n", path.c_str(), codec.error().c_str()); bad++; continue; }
    if (!(end == ".act" || end == ".isc" || end == ".tsc") && b.size() > 8 && c.size() > 8) { auto all = [](const Bytes& q) { return uint32_t(q[4]) << 24 | q[5] << 16 | q[6] << 8 | q[7]; }; if (all(c) < all(b)) { bad++; printf("BAD %s asks for %u bytes, was %u\n", path.c_str(), all(c), all(b)); } memcpy(c.data() + 4, b.data() + 4, 4); }
    if (b != c) { bad++; size_t k = 0; while (k < b.size() && k < c.size() && b[k] == c[k]) k++; printf("BAD %s is not the same, %zu and %zu long, from %zu\n", path.c_str(), b.size(), c.size(), k); } else (t.find("RAW = \"") == t.npos ? same : kept)[end]++;
  }
  for (auto& [e, k] : same) printf("ok %d %s the same, %d more with parts kept as they are, %d without text\n", k, e.c_str(), kept[e], lost[e]); printf("longest text %.1f MB\n", most / 1048576); if (part) return bad != 0;
  Bytes b, c; auto fails = [&](const char* t, const char* why) { const bool no = !codec.cook(t, ".tpl", c); if (!no || codec.error().find(why) == std::string::npos) { bad++; printf("BAD wanted \"%s\", got \"%s\"\n", why, no ? codec.error().c_str() : "a file"); } else printf("ok refused: %s\n", codec.error().c_str()); };
  check(codec.cook("params = { NAME = \"Actor_Template\", Actor_Template = { COMPONENTS = { { NAME = \"TextureGraphicComponent_Template\", TextureGraphicComponent_Template = {} } } } }", ".tpl", b), "a short one, the rest as usual"); Value v; check(codec.readTemplate(b, v) && v["actor"]["COMPONENTS"].size() == 1, "and it can be read"); if (!codec.error().empty()) printf("%s\n", codec.error().c_str());
  check(codec.cook("-- mine\nincludes = 0", ".tpl", c) == false, "no table"); fails("params =\n{\n\tNAME = \"Actor_Template\",\n\tActor_Template = { WIP = 1 PROCEDURAL = 0 } }", "line 4: a , is missing"); fails("params = { NAME = \"Actor_Template\", Actor_Template = { WIPP = 1 } }", "WIPP: there is no such setting"); fails("params = { NAME = \"Actor_Template\", Actor_Template = { WIP = \"a\" } }", "WIP: this has to be a whole number"); fails("params = { NAME = \"Nonsense\", Nonsense = {} }", "no such kind"); fails("params = { NAME = \"Actor_Template\", ", "no closing }"); fails("<root/>", "XML"); fails("includeReference(\"a\")", "cannot put other files"); fails("", "empty"); fails(std::string(5000, '{').c_str(), "too many tables");
  printf("%d BAD\n", bad); return bad != 0;
}

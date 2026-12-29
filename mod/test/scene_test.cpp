// Reads every scene and actor in the archives, writes it back, and checks it is byte for byte the same.
#include "../src/scene.h"
#include <ctime>
int wmain(int argc, wchar_t** argv) {
  if (argc < 5) return 1;
  std::string layout; { FILE* f = _wfopen(argv[1], L"rb"); char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f))) layout.append(b, n); fclose(f); }
  SceneCodec c(layout); if (!c.error().empty()) { puts(c.error().c_str()); return 1; }
  int part = _wtoi(argv[3]), parts = _wtoi(argv[4]);
  Archive a; if (!a.open(argv[2])) return 1;
  size_t ok = 0, bad = 0, i = 0; clock_t t = clock();
  for (auto& [path, e] : a.entries()) {
    bool isc = path.ends_with(".isc.ckd"), act = path.ends_with(".act.ckd");
    if ((!isc && !act) || int(i++ % size_t(parts)) != part) continue;
    Bytes b, o; Value v; const char* k = isc ? "scene" : "actor";
    if (a.read(path, b) && c.read(b, k, v) && c.write(v, k, o) && o == b) { ok++; Value j; if (!Value::parse(v.dump(), j)) bad++; }
    else if (bad++ < 5) printf("%s: %s\n", path.c_str(), c.error().c_str());
  }
  printf("%zu same, %zu bad, %.1f s\n", ok, bad, double(clock() - t) / CLOCKS_PER_SEC);
}

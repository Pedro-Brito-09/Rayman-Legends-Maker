// Reads every entry of the player's archives with our own unpacker and prints a checksum per archive.
#include "../src/archive.h"
int wmain(int argc, wchar_t** argv) {
  for (int i = 1; i < argc; i++) {
    Archive a; if (!a.open(argv[i])) { printf("cannot open\n"); return 1; }
    size_t n = 0, bad = 0; uint64_t sum = 0;
    for (auto& [path, e] : a.entries()) {
      if (e.size > 6000000) continue;
      Bytes b; n++;
      if (!a.read(path, b)) { bad++; if (bad < 5) printf("bad %s\n", path.c_str()); continue; }
      uint32_t h = 2166136261u; for (uint8_t c : b) h = (h ^ c) * 16777619u; sum += h;
    }
    printf("%zu %zu %llu\n", n, bad, sum);
  }
}

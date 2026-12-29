// Makes the pause menus with our button and the painting, without the game: run by doors.mjs, which reads what came out.
#include <cstdarg>
#include <cstdio>
#include <windows.h>
#include "../src/bridge.h"
#include "../src/doors.h"
static std::string (*other)(const std::string&); static std::string spawned, where = "world/home/level/home.isc"; static Vec2 player{-3, -3};
namespace bridge {
void swapFiles(std::string (*f)(const std::string&)) { other = f; }
void onPause(bool (*)(uint32_t)) {}
void onPainting(void (*)(const char*, bool)) {}
bool givePicture(const char*, const char*) { return true; }
bool paused() { return false; }
std::vector<Vec2> players() { return {player}; }
const std::string& level() { return where; }
unsigned loads() { return 1; }
int activeViews() { return 1; }
void* spawn(const std::string& p) { spawned = p; return &spawned; }
}
void logf(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); }
int wmain(int, wchar_t** a) {
  Doors::install(a[1]); int bad = 0; auto check = [&](bool ok, const char* what) { printf("%s %s\n", ok ? "ok" : "BAD", what); bad += !ok; };
  const std::string dir = "cache/itf_cooked/pc/world/common/ui/menupause/pc/";
  for (const char* m : {"menupause_home", "menupause_main", "menupause_main_checkpoint"}) for (int k = 0; k < 2; k++) check(other(dir + m + ".isc.ckd") == std::string("cache/itf_cooked/pc/world/leveleditor/") + m + ".isc.ckd", m);
  check(other(dir + "menupause_soccer.isc.ckd").empty() && other("cache/x").empty() && other("").empty(), "other files stay");
  Doors d; for (int i = 0; i < 1200 && spawned.empty(); i++) { d.frame(); Sleep(50); } check(spawned == "world/leveleditor/door.isc", "the painting is hung"); check(!d.entered(), "nobody went in");
  spawned.clear(); where = "world/x.isc"; for (int i = 0; i < 60; i++) d.frame(); check(spawned.empty(), "elsewhere there is none"); return bad;
}

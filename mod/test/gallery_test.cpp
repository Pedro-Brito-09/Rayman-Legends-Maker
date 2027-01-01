// The paintings of levels in a gallery that is only pretended: run by gallery.mjs.
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <algorithm>
#include <list>
#include <optional>
#include <windows.h>
#include "../src/bridge.h"
#include "../src/gallery.h"
#include "../src/shop.h"
static std::list<char> made; static std::vector<bridge::Object> all; static std::vector<Vec2> people{{0, -3.9f}}; static std::string where = Gallery::LEVEL; static unsigned load = 1;
static void (*enter)(const char*, bool); static std::optional<bridge::Camera> held; static bridge::Camera eye{0, 0, 14};
static bridge::Object thing(const char* name, float x, Vec2 scale, Vec2 lo, Vec2 hi) { bridge::Object o{}; made.push_back(0); o.at = &made.back(); o.name = name; o.pos = {x, 0}; o.scale = scale; o.lo = lo; o.hi = hi; o.on = true; return o; }
static bridge::Object* find(void* p) { for (auto& o : all) if (o.at == p) return &o; return nullptr; }
namespace bridge {
void onPainting(void (*f)(const char*, bool)) { enter = f; }
bool givePicture(const char*, const char*) { return true; }
std::vector<Vec2> joined() { return people; }
const std::string& level() { return where; }
unsigned loads() { return load; }
int activeViews() { return 1; }
std::vector<Object> everything() { return all; } std::vector<Vec2> players() { return people; }
std::vector<void*> spawned(const std::string& begin) { std::vector<void*> l; for (auto& o : all) if (o.name.rfind(begin, 0) == 0) l.push_back(o.at); return l; }
Camera camera() { return held ? *held : eye; }
float viewSlope() { return .3f; }
float viewAspect() { return 1.78f; }
void holdCamera(const Camera& c) { held = c; }
void freeCamera() { if (held) eye = *held; held.reset(); }
void park(Vec2 at) { for (auto& p : people) p = at; }
void move(void* o, Vec2 at, float, float) { if (auto* i = find(o)) { const Vec2 d = at - i->pos; i->pos = at; i->lo = i->lo + d; i->hi = i->hi + d; } }
void setScale(void* o, Vec2 s) { if (auto* i = find(o)) { const float half = (i->hi.x - i->lo.x) / 2 * s.x / i->scale.x; i->lo.x = i->pos.x - half; i->hi.x = i->pos.x + half; i->scale = s; } }
void remove(void* o) { std::erase_if(all, [&](const Object& i) { return i.at == o; }); }
void* spawn(const std::string& path) { std::string n = path.substr(path.rfind('/') + 1); all.push_back(thing((n.substr(0, n.size() - 4) + "_spawned").c_str(), 0, {1, 1}, {}, {})); return all.back().at; }
}
void logf(const char*, ...) {}
int wmain(int, wchar_t** a) {
  int bad = 0; auto check = [&](bool ok, const char* what) { printf("%s %s\n", ok ? "ok" : "BAD", what); bad += !ok; };
  auto stock = [] { all.clear(); all.push_back(thing("home_end_spawned", 63.47f, {1, 1}, {}, {})); auto z = thing("cameramodifier", 9.22f, {10, 5}, {-45.03f, -10}, {63.47f, 10}); all.push_back(z); }; stock();
  Gallery g; g.install(a[1]); std::vector<Gallery::Work> want; Canvas picture(90, 50);
  for (int i = 0; i < 14; i++) { const std::string id = "test" + std::to_string(i), key = Gallery::keyOf(id, "p"); g.make(key, picture); want.push_back({id, "Level " + std::to_string(i), "Tester", key}); }
  for (int i = 0; i < 1200 && !std::all_of(want.begin(), want.end(), [&](auto& w) { return g.made(w.key); }); i++) Sleep(50);
  check(std::all_of(want.begin(), want.end(), [&](auto& w) { return g.made(w.key); }), "the files of every painting are made"); check(Gallery::keyOf("a", "1") != Gallery::keyOf("a", "2"), "another picture is another painting");
  auto skulls = [&](int hard) { Shop shop(a[1]); const std::string key = Gallery::keyOf("test0", "p"); if (!Gallery::scene(shop, key, hard)) return -1; std::string s; char b[4096]; size_t got; FILE* f = _wfopen((Shop::folder(a[1]) + std::wstring(key.begin(), key.end()) + L".isc.ckd").c_str(), L"rb"); while (f && (got = fread(b, 1, sizeof b, f))) s.append(b, got); if (f) fclose(f); int n = 0; for (size_t at = 0; (at = s.find("_skull", at)) != s.npos; at++) n++; return n; };
  check(skulls(0) == 0 && skulls(3) == 3 && skulls(5) == 5, "as many skulls as the level is hard"); check(Gallery::keyOf("a", "1", 2) != Gallery::keyOf("a", "1", 3) && Gallery::keyOf("a", "1", 0) == Gallery::keyOf("a", "1"), "another difficulty is another painting");
  auto run = [&](int n) { while (n--) g.frame(1.f / 60); }; auto end = [&] { for (auto& o : all) if (o.name == "home_end_spawned") return o.pos.x; return 0.f; };
  auto spot = [&](const std::string& key) { float x = -1; int n = 0; for (auto& o : all) if (o.name == key + "_spawned") { x = o.pos.x; n++; } return n == 1 ? x : -1000.f * float(n + 1); }; auto close = [](float x, float y) { return std::fabs(x - y) < .02f; };
  auto zone = [&] { for (auto& o : all) if (o.name == "cameramodifier") return o.hi.x; return 0.f; };
  g.want(want); run(60); check(close(end(), 63.47f + 7 * 12) && all.size() == 14, "twelve at most, a length for each"); check(close(spot(want[0].key), 61.72f) && close(spot(want[11].key), 61.72f + 77), "side by side"); check(close(zone(), end()), "the camera gets there");
  want.resize(3); g.want(want); run(60); people = {{75.7f, -3.9f}}; run(1); check(g.standing() == "test2" && g.tags().size() == 3, "who stands under which");
  want.pop_back(); g.want(want); run(60); check(all.size() == 4 && close(end(), 77.47f) && close(zone(), end()), "one less"); check(people[0].x < end() - 5 && people[0].y > -5, "nobody is left in the wall");
  want.erase(want.begin()); g.want(want); run(60); check(all.size() == 3 && close(spot("wall2_") , -1000.f) && close(spot(want[0].key), 61.72f), "the others move up");
  // The level is gone: its painting goes only once the game is through with it, and the player comes back out.
  enter(("le_" + want[0].key + "_node").c_str(), false); check(g.entered().empty(), "jumping is not yet going in"); enter(("le_" + want[0].key + "_node").c_str(), true); check(g.entered() == "test1" && g.entered().empty(), "going in is told once");
  const auto before = all.size(); g.want({}); run(5); check(all.size() == before, "it stays while the game needs it"); people = {{0, Gallery::AWAY - 4}}; run(2); check(people[0].y > -5 && close(people[0].x, 61.72f) && held, "out of the painting, not into nothing"); run(400); check(!held && all.size() == 2 && close(end(), 63.47f), "then it goes, and the camera is free");
  // Back from a level: the game still has what we hung there, and its own end is where it was.
  g.want(want); run(60); auto old = all; where = "world/x.isc"; run(3); stock(); for (auto& o : old) if (o.name.rfind("wall2_", 0) == 0) all.push_back(o); where = Gallery::LEVEL; load++; people = {{0, -3.9f}}; eye = {0, 0, 14}; g.comeBackTo("test1"); run(60);
  check(close(spot(want[0].key), 61.72f), "no painting hangs twice"); check(close(people[0].x, 61.72f) && held, "back in front of it"); run(300); check(!held, "and the camera is free again");
  // Taken down while its level is played: nothing is left of it, also if it was the only one.
  for (int left = 1; left >= 0; left--) { g.want(want); run(60); auto now = all; where = "world/x.isc"; run(3); g.want(left ? std::vector<Gallery::Work>{want[0]} : std::vector<Gallery::Work>{}); if (left) want = {want[0]}; stock(); for (auto& o : now) if (o.name.rfind("wall2_", 0) == 0) all.push_back(o); where = Gallery::LEVEL; load++; run(60); check(int(all.size()) == 2 + left && close(end(), 63.47f + 7 * float(left)), "one taken down during its level is gone"); }
  // What the game shows of it in a level is put away at once and taken out there.
  g.want(want); run(60); g.away(true); check(all.size() == 3 && find(all.back().at)->pos.y < -20000, "out of sight when a level begins to load"); where = "world/x.isc"; load++; g.away(false); check(all.size() == 2, "and gone in the level"); where = Gallery::LEVEL; load++; stock(); g.away(false); run(60); check(all.size() == 3 && close(spot(want[0].key), 61.72f), "and back in the gallery");
  g.want({}); g.sweep(); check(!g.made(want[0].key), "files nobody needs are deleted"); return bad;
}

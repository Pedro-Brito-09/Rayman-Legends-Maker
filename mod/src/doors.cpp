#include "doors.h"
#include <windows.h>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include "bridge.h"
#include <thread>
#include "catalog.h"
#include "painting.h"

namespace {
constexpr const char *MENUS = "cache/itf_cooked/pc/world/common/ui/menupause/pc/", *OURS = "cache/itf_cooked/pc/world/leveleditor/", *GALLERY = "world/home/level/home.isc";
// In the gallery's first room, right of the middle. Free in the stock game and with the Journey mod, which has a painting at 5.
constexpr Vec2 PLACE{8.7f, .12f}; constexpr float FLOOR = -3.47f, SIZE = .66f; constexpr uint32_t CHANNEL = 0x4c454454;
std::wstring game; std::atomic<bool> chosen{false}; std::atomic<int> painted{0}; // 1: ready, 2: cannot be made

bool write(const std::wstring& name, const void* data, size_t size) {
  std::wstring at = game; for (const wchar_t* p : {L"\\cache", L"\\itf_cooked", L"\\pc", L"\\world", L"\\leveleditor"}) { at += p; CreateDirectoryW(at.c_str(), nullptr); }
  FILE* f = _wfopen((at + L"\\" + name).c_str(), L"wb"); if (!f) return false; bool ok = fwrite(data, 1, size, f) == size; return (fclose(f) == 0) && ok;
}
/** The game's archives and scene layout. Only open while something is being made. */
struct Shop {
  Catalog catalog; GameFiles files; bool ok; Shop() { ok = catalog.open(game); files.open(game); }
  bool read(const std::string& path, Value& v) { Bytes b; return ok && files.read(path + ".ckd", b) && catalog.codec().read(b, "scene", v); }
  bool save(const Value& v, const std::string& name) { Bytes b; return catalog.codec().write(v, "scene", b) && write(std::wstring(name.begin(), name.end()), b.data(), b.size()); }
};
Value* called(Value& scene, const char* name) { for (auto& a : scene.at("ACTORS").items()) if (a["USERFRIENDLY"].str() == name) return &a; return nullptr; }
Value* part(Value& actor, const char* kind) { for (auto& c : actor.at("COMPONENTS").items()) if (c["$class"].str() == kind) return &c; return nullptr; }
void lower(Value& a, double by) { Value &p = a.at("POS2D").items()[1]; p = p.num() + by; if (a["parentBind"].isObject()) { Value& o = a.at("parentBind").at("offsetPos").items()[1]; o = o.num() + by; } }

/** The game opens a file: which one of ours to open instead. A menu is made from the stock one when it is first asked for. */
std::string swapped(const std::string& path) {
  static std::mutex lock; static std::vector<std::pair<std::string, bool>> done;
  size_t n = strlen(MENUS); if (path.compare(0, n, MENUS)) return {};
  std::string name = path.substr(n); if (name != "menupause_home.isc.ckd" && name != "menupause_main.isc.ckd" && name != "menupause_main_checkpoint.isc.ckd") return {};
  std::lock_guard<std::mutex> hold(lock); for (auto& [d, ok] : done) if (d == name) return ok ? OURS + name : std::string();
  static Shop shop; Value v; bool ok = shop.read(path.substr(strlen("cache/itf_cooked/pc/"), path.size() - strlen("cache/itf_cooked/pc/") - 4), v) && Doors::addButton(v) && shop.save(v, name);
  done.push_back({name, ok}); logf("%s: %s", name.c_str(), ok ? "with our button" : "left as it is"); return ok ? OURS + name : std::string();
}
bool take(uint32_t name) { static const uint32_t ours = stringId(Doors::BUTTON); if (name != ours) return false; chosen = true; return true; }

uint32_t big(const Bytes& b, size_t p) { return uint32_t(b[p]) << 24 | b[p + 1] << 16 | b[p + 2] << 8 | b[p + 3]; }
/** The template of the "Heroes" puppet, wearing another sheet. */
bool dress(Bytes& b, const std::string& dir, const std::string& file) {
  std::string was = std::string(PUPPET) + "animation/", sheet = "painting_collectionofheroes_a1.tga"; auto put = [](Bytes& o, uint32_t v) { for (int i = 3; i >= 0; i--) o.push_back(uint8_t(v >> (8 * i))); };
  for (size_t p = 0; p + 12 + was.size() + sheet.size() <= b.size(); p++) {
    size_t q = p + 4 + was.size(); if (big(b, p) != was.size() || memcmp(&b[p + 4], was.data(), was.size()) || big(b, q) != sheet.size() || memcmp(&b[q + 4], sheet.data(), sheet.size())) continue;
    size_t end = q + 4 + sheet.size(); if (big(b, end) != stringId(was + sheet)) return false;
    Bytes n; put(n, uint32_t(dir.size())); n.insert(n.end(), dir.begin(), dir.end()); put(n, uint32_t(file.size())); n.insert(n.end(), file.begin(), file.end()); put(n, stringId(dir + file));
    b.erase(b.begin() + long(p), b.begin() + long(end + 4)); b.insert(b.begin() + long(p), n.begin(), n.end()); return true;
  }
  return false;
}

/** The painting: trigger, puppet and frame of the stock "Heroes" one, and the kind of door that lets players out of such a painting again, right below it. */
bool paint() {
  Shop shop; Value v, room; Bytes puppet; Canvas sheet; const std::string HOME = "world/home/", OURS_DIR = "world/leveleditor/";
  if (!shop.read(HOME + "paintings_and_notifications/painting_costumes/costumes.isc", v) || !shop.read(HOME + "level/challenge/challenge.isc", room)) return false;
  Value *n = called(v, "node_h"), *p = called(v, "Painting"), *f = called(v, "FRAME"), *d = called(room, "homedoorznowalk"); if (!n || !p || !f || !d) return false;
  Value node = *n, painting = *p, frame = *f, door = *d;
  for (const char* kind : {"44376f1b", "a68df4a2", "28c01093", "683bef32", "5732e6d6"}) if (!part(node, kind)) return false;
  if (!part(door, "a68df4a2") || !part(door, "44376f1b") || !shop.files.read(std::string(PUPPET) + "painting_collectionofheroes.tpl.ckd", puppet) || !dress(puppet, OURS_DIR, "painting.tga")) return false;
  if (!paintSheet([&](const std::string& path, Bytes& b) { return shop.files.read(path, b); }, sheet)) return false;
  Vec2 middle{float(p->at("POS2D").items()[0].num()), float(p->at("POS2D").items()[1].num())};
  auto put = [&](Value& a, const char* name, bool standing) {
    Vec2 at{float(a["POS2D"][0].num()), float(a["POS2D"][1].num())}, size{float(a["SCALE"][0].num()), float(a["SCALE"][1].num())}; at = PLACE + (at - middle) * SIZE; if (standing) at = {PLACE.x, FLOOR}; else size = size * SIZE;
    a.at("USERFRIENDLY") = name; a.at("POS2D") = Value::array({at.x, at.y}); a.at("SCALE") = Value::array({size.x, size.y}); a.at("RELATIVEZ") = a["RELATIVEZ"].num() - .02;
  };
  put(node, "le_door_node", true); put(painting, "le_door_painting", false); put(frame, "le_door_frame", false); put(door, "le_door_exit", true);
  painting.at("LUA").at("dir") = OURS_DIR; painting.at("LUA").at("file") = "painting.tpl";
  Value link = part(node, "44376f1b")->at("Children").items().front(); link.at("Path").at("id") = "le_door_painting"; part(node, "44376f1b")->at("Children") = Value::array({link}); part(door, "44376f1b")->at("Children") = Value::array();
  for (Value* a : {&node, &door}) part(*a, "a68df4a2")->at("channelID") = CHANNEL;
  Value& reach = part(node, "28c01093")->at("localScale").items()[0]; reach = reach.num() * SIZE; part(node, "683bef32")->at("doorOffset") = Value::array({0, PLACE.y - FLOOR}); part(node, "5732e6d6")->at("highlightText") = 0xffffffffu;
  v.at("ACTORS") = Value::array({node, painting, frame, door}); v.at("FRISE") = Value::array(); v.at("DEPENDENCIES") = Value::array();
  Bytes cooked = sheet.cook(); return shop.save(v, "door.isc.ckd") && write(L"painting.tpl.ckd", puppet.data(), puppet.size()) && write(L"painting.tga.ckd", cooked.data(), cooked.size());
}
}

static std::atomic<bool> inside;
static void went(const char* name, bool in) {
#ifdef EDITOR_TEST
  logf("painting %s: %s", name, in ? "inside" : "jump");
#endif
  if (in && !strcmp(name, "le_door_node")) inside = true;
}

bool Doors::addButton(Value& menu) {
  Value *last = called(menu, "itemPauseMainScreen"), *box = called(menu, "uibackground"); if (!last) last = called(menu, "itemPauseQuit");
  if (!last || !box || !part(*last, "d10cbeed") || !part(*box, "a9a85954") || !part(*box, "eb0c05cf")) return false;
  constexpr double ROW = 66; Value ours = *last; double end = (*last)["POS2D"][1].num();
  ours.at("USERFRIENDLY") = BUTTON; Value& text = *part(ours, "d10cbeed"); text.at("rawText") = "Level editor"; text.at("locId") = 0xffffffffu;
  for (auto& a : menu.at("ACTORS").items()) if (part(a, "ec59cf6e") || part(a, "d10cbeed")) lower(a, a["POS2D"][1].num() < end ? -ROW / 2 : ROW / 2);
  lower(ours, -ROW / 2);
  Value& least = part(*box, "a9a85954")->at("minimumSize").items()[1]; double was = least.num(), scale = (*box)["SCALE"][1].num(1); least = was + ROW / scale;
  Value& size = part(*box, "eb0c05cf")->at("size").items()[1]; if (was > 0) size = size.num() * least.num() / was;
  menu.at("ACTORS").items().push_back(std::move(ours)); return true;
}
void Doors::install(const std::wstring& folder) { game = folder; bridge::swapFiles(swapped); bridge::onPause(take); if (!PAINTING) return; bridge::onPainting(went); std::thread([] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); painted = paint() ? 1 : 2; }).detach(); }
bool Doors::pressed() { return chosen.exchange(false); }
bool Doors::entered() { return inside.exchange(false); }
void Doors::frame() {
  if (!PAINTING) return;
  if (bridge::level() != GALLERY) { hung_ = false; seen_ = 0; return; }
  if (seen_ != bridge::loads()) { seen_ = bridge::loads(); wait_ = 0; hung_ = false; }
  if (!hung_) {
    if (bridge::activeViews() != 1 || bridge::players().empty()) { wait_ = 0; return; }
    if (++wait_ < 20) return;
    if (!painted) return; hung_ = true; moves_ = false; if (painted == 2) { logf("no painting: the game's own could not be read"); return; }
    void* p = bridge::spawn("world/leveleditor/door.isc"); logf("painting hung: %p", p); return;
  }
  if (!moves_ && wait_++ < 300) moves_ = bridge::givePicture("le_door_node", "le_door_painting");
  if (bridge::paused()) return;
}

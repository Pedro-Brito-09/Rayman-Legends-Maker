#include "gallery.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <set>
#include <thread>
#include "bridge.h"
#include "shop.h"

namespace {
constexpr const char *HOME = "world/home/", *OURS = "world/leveleditor/";
constexpr float LENGTH = 7, TO_GAP = 5.25f;             // a brick of the gallery; from the middle of its right end to where that starts
constexpr float FLOOR = -3.92f, HEIGHT = -.05f;         // of the ground, and of the middle of a painting
constexpr float WALL = 4.9f;                             // how far left of the middle of the right end its wall stands
constexpr float WIDE = 6.2f, TALL = 4.9f;               // the frame, which has air around it in its texture
constexpr float INNER_W = 4.55f, INNER_H = 2.95f;       // the picture, which goes on a little behind the frame
constexpr const char* TILES[] = {"home_tile_01", "home_tile_02", "home_tile_03"};
constexpr int SIDE = 512;
std::mutex lock; std::string wentInto;
std::string nodeOf(const std::string& key) { return "le_" + key + "_node"; }
void went(const char* name, bool inside) {
  const std::string n = name; if (!inside || n.rfind("le_wall", 0) != 0 || n.size() < 9) return;
  std::lock_guard<std::mutex> hold(lock); wentInto = n.substr(3, n.size() - 8);
}
std::wstring wide(const std::string& s) { return {s.begin(), s.end()}; }
}

std::string Gallery::keyOf(const std::string& id, const std::string& picture, int hard) { char b[40]; snprintf(b, sizeof b, "wall1_%08x%08x", stringId(id), stringId(id + " " + picture + (hard ? " " + std::to_string(hard) : ""))); return b; }
void Gallery::install(const std::wstring& folder) { game_ = folder; bridge::onPainting(went); }
std::string Gallery::entered() { std::string key; { std::lock_guard<std::mutex> hold(lock); key.swap(wentInto); } for (auto& w : works_) if (w.key == key) { inside_ = 300; last_ = w.id; return w.id; } return {}; }
bool Gallery::made(const std::string& key) const { return GetFileAttributesW((Shop::folder(game_) + wide(key) + L".isc.ckd").c_str()) != INVALID_FILE_ATTRIBUTES; }
void Gallery::sweep() const {
  const std::wstring at = Shop::folder(game_); WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((at + L"wall*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return;
  std::vector<std::wstring> gone; do { const std::wstring n = f.cFileName; if (std::none_of(works_.begin(), works_.end(), [&](const Work& w) { return n.rfind(wide(w.key) + L".", 0) == 0; })) gone.push_back(n); } while (FindNextFileW(h, &f)); FindClose(h);
  for (auto& n : gone) DeleteFileW((at + n).c_str());
}

/** A screenshot does not look like it belongs in a frame: each spot takes the calmest of the four patches around it, which leaves strokes and sharp edges as a brush does. */
Canvas Gallery::paint(const Canvas& shot) {
  Canvas big(SIDE, SIDE); const float w = float(shot.width()), h = float(shot.height()); if (w < 8 || h < 8) return big;
  const float part = std::min(1.f, INNER_W / INNER_H * h / w), cut = w * part, high = std::min(h, cut * INNER_H / INNER_W); // as much of it as has the shape of the frame
  big.draw(shot, {(w - cut) / 2, (h - high) / 2}, {(w + cut) / 2, (h + high) / 2}, {{SIDE / 2.f, SIDE / 2.f}, {SIDE / cut, SIDE / high}});
  Canvas out(SIDE, SIDE); constexpr int R = 4;
  for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
    Colour best{0, 0, 0}; float least = 1e9f;
    for (int q = 0; q < 4; q++) {
      Colour s{0, 0, 0, 0}; float two = 0; int n = 0; const int dx = q & 1 ? 1 : -1, dy = q & 2 ? 1 : -1;
      for (int j = 0; j <= R; j++) for (int k = 0; k <= R; k++) { const int px = std::clamp(x + dx * k, 0, SIDE - 1), py = std::clamp(y + dy * j, 0, SIDE - 1); const Colour& c = big.at(px, py); const float light = c.r * .3f + c.g * .59f + c.b * .11f; s = {s.r + c.r, s.g + c.g, s.b + c.b}; two += light * light; n++; }
      const float m = float(n), mean = (s.r * .3f + s.g * .59f + s.b * .11f) / m, spread = two / m - mean * mean; if (spread < least) { least = spread; best = {s.r / m, s.g / m, s.b / m}; }
    }
    const float grey = best.r * .3f + best.g * .59f + best.b * .11f; auto lively = [&](float v) { return std::clamp(grey + (v - grey) * 1.12f, 0.f, 1.f); }; out.at(x, y) = {lively(best.r), lively(best.g), lively(best.b), 1};
  }
  return out;
}
/** Picture, frame and shade of the game's own paintings of levels; the trigger of its "Heroes" painting, and the kind of door that lets players out of such a painting again. */
bool Gallery::scene(Shop& shop, const std::string& key, int hard) {
  Value v, heroes, room, tile, dlc; const std::string home = HOME;
  if (!shop.read(home + "paintings_and_notifications/painting_levels/painting_deadland.isc", v) || !shop.read(home + "paintings_and_notifications/painting_costumes/costumes.isc", heroes) || !shop.read(home + "level/challenge/challenge.isc", room) || !shop.read(home + "brick/" + TILES[stringId(key) % 3] + ".isc", tile)) return false;
  Value *n = called(heroes, "node_h"), *p = called(v, "painting"), *s = called(v, "focus"), *f = called(v, "frame_horizontal"), *d = called(room, "homedoorznowalk"); if (!n || !p || !s || !f || !d) return false;
  Value node = *n, picture = *p, shade = *s, frame = *f, door = *d;
  for (const char* kind : {"44376f1b", "a68df4a2", "28c01093", "683bef32", "5732e6d6"}) if (!part(node, kind)) return false;
  if (!part(door, "a68df4a2") || !part(door, "44376f1b") || !part(picture, "7b48a9ae")) return false;
  auto put = [&](Value& a, const char* name, Vec2 at, Vec2 size, double z) { a.at("USERFRIENDLY") = "le_" + key + name; a.at("POS2D") = Value::array({at.x, at.y + AWAY}); a.at("SCALE") = Value::array({size.x, size.y}); a.at("RELATIVEZ") = z; };
  const Vec2 stock{float((*p)["POS2D"][0].num()), float((*p)["POS2D"][1].num())}, rim = Vec2{float((*f)["POS2D"][0].num()), float((*f)["POS2D"][1].num())} - stock, dim = Vec2{float((*s)["POS2D"][0].num()), float((*s)["POS2D"][1].num())} - stock;
  put(node, "_node", {0, FLOOR}, {1, 1}, 0); put(door, "_exit", {0, FLOOR}, {float(door["SCALE"][0].num()), float(door["SCALE"][1].num())}, 0);
  put(picture, "_picture", {0, HEIGHT}, {INNER_W, INNER_H}, 0); put(frame, "_frame", Vec2{0, HEIGHT} + rim, {WIDE, TALL}, .01);
  put(shade, "_shade", Vec2{0, HEIGHT} + dim, {float((*s)["SCALE"][0].num()), float((*s)["SCALE"][1].num()) * WIDE / 5.7f}, .009);
  Value& from = part(picture, "7b48a9ae")->at("material").at("textureSet").at("diffuse"); from.at("dir") = OURS; from.at("file") = key + ".tga";
  Value link = part(node, "44376f1b")->at("Children").items().front(); link.at("Path").at("id") = "le_" + key + "_shade"; part(node, "44376f1b")->at("Children") = Value::array({link}); part(door, "44376f1b")->at("Children") = Value::array();
  for (Value* a : {&node, &door}) part(*a, "a68df4a2")->at("channelID") = stringId("leveleditor " + key);
  part(node, "683bef32")->at("doorOffset") = Value::array({0, HEIGHT - FLOOR}); part(node, "5732e6d6")->at("highlightText") = 0xffffffffu;
  const Value* row = called(v, "difficulty"); const float low = row ? float((*row)["POS2D"][1].num()) - stock.y : -1.6f; // where this frame has its skulls
  Value parts = Value::array({node, picture, shade, frame, door}); hard = std::clamp(hard, 0, 5);
  if (hard && shop.read(home + "paintings_and_notifications/dlc/dlcadventure.isc", dlc)) if (Value* one = called(dlc, "framesdifficultyindicator")) for (int k = 0; k < hard; k++) { Value skull = *one; put(skull, ("_skull" + std::to_string(k)).c_str(), {(float(k) - float(hard - 1) / 2) * .61f, HEIGHT + low}, {.6f, .6f}, .02); parts.items().push_back(skull); }
  v.at("ACTORS") = parts; v.at("FRISE") = tile["FRISE"]; v.at("friezeConnections") = tile["friezeConnections"]; for (auto& f1 : v.at("FRISE").items()) { Value& y = f1.at("POS2D").items()[1]; y = y.num() + AWAY; } v.at("DEPENDENCIES") = Value::array();
  return shop.save(v, key + ".isc.ckd");
}
void Gallery::make(const std::string& key, Canvas picture, int hard) const {
  if (game_.empty()) return;
  std::thread([game = game_, key, hard, picture = std::move(picture)] {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); static std::mutex one; std::lock_guard<std::mutex> hold(one);
    const Bytes b = paint(picture).cook(); Shop shop(game); const bool ok = Shop::write(game, wide(key) + L".tga.ckd", b.data(), b.size()) && scene(shop, key, hard); // the scene last: it says that all is there
    logf("painting %s: %s", key.c_str(), ok ? "made" : "cannot be made");
  }).detach();
}

/** Makes what hangs there what should hang there, and the gallery as long as that takes. */
bool Gallery::arrange() {
  const auto all = bridge::everything(); auto there = [&](void* o) { return std::any_of(all.begin(), all.end(), [&](const bridge::Object& e) { return e.at == o; }); };
  const bridge::Object* end = nullptr; for (auto& o : all) if (o.name.rfind("home_end_spawned", 0) == 0 && std::fabs(o.pos.x) < 5000) end = &o;
  if (!end) { if (!found_) logf("the gallery has no end here"); found_ = true; return true; } bool still = true;
  if (!found_ || std::fabs(end->pos.x - end_) > .1f) { base_ = end->pos.x; height_ = end->pos.y; found_ = true; perLength_ = 0; logf("the gallery ends at %.2f", base_); } // the game puts it there, again when it hangs a painting of its own
  // The camera, and with it the players, stay in one zone, which the game has made to reach from the left end to the right one.
  const bridge::Object* zone = nullptr; for (auto& o : all) if (o.name.rfind("cameramodifier", 0) == 0 && std::fabs(o.pos.y - height_) < 5 && o.lo.x < base_ - 20 && o.hi.x > base_ - 6 && o.hi.x < base_ + 6 + LENGTH * MOST) zone = &o;
  if (zone && !perLength_) { left_ = zone->lo.x; perLength_ = zone->scale.x / (zone->hi.x - zone->lo.x); logf("the camera goes from %.2f to %.2f", zone->lo.x, zone->hi.x); }
  if (hung_.empty()) for (auto& o : all) if (!o.piece && o.name.rfind("wall1_", 0) == 0) bridge::remove(o.at);  // the game keeps the gallery while a level is played, with what we hung there the last time
  std::vector<const Work*> show; for (auto& w : works_) if (show.size() < MOST && made(w.key)) show.push_back(&w);
  const float was = end_; end_ = base_ + LENGTH * float(show.size());
  std::erase_if(hung_, [&](Hung& h) {
    if (std::any_of(show.begin(), show.end(), [&](const Work* w) { return w->key == h.key; }) && there(h.piece)) return false;
    if (there(h.piece)) bridge::remove(h.piece); still = false; return true;
  });
  if (was > end_) for (auto& p : bridge::joined()) if (p.x > end_ - WALL && std::fabs(p.y - height_) < 20) { bridge::park({end_ - WALL - 2, height_ + FLOOR + .2f}); break; } // nobody stays outside
  tags_.clear();
  for (size_t k = 0; k < show.size(); k++) {
    const std::string& key = show[k]->key; const Vec2 at{base_ - TO_GAP + LENGTH * (float(k) + .5f), height_ - AWAY}; auto h = std::find_if(hung_.begin(), hung_.end(), [&](const Hung& o) { return o.key == key; });
    if (h == hung_.end()) { Hung n{key, bridge::spawn(OURS + key + ".isc"), false}; logf("painting of \"%s\" hung at %.2f: %p", show[k]->name.c_str(), at.x, n.piece); if (!n.piece) continue; hung_.push_back(n); h = hung_.end() - 1; }
    if (auto e = std::find_if(all.begin(), all.end(), [&](const bridge::Object& i) { return i.at == h->piece; }); e == all.end() || std::fabs(e->pos.x - at.x) > .01f || std::fabs(e->pos.y - at.y) > .01f) { bridge::move(h->piece, at, 0, 0); still = false; }
    if (!h->opens) still = false, h->opens = bridge::givePicture(nodeOf(key).c_str(), ("le_" + key + "_shade").c_str());
    tags_.push_back({{at.x, height_ + HEIGHT + 2.55f}, show[k]->id, show[k]->name, show[k]->by, 0});
  }
  if (zone && std::fabs(zone->scale.x - perLength_ * (end_ - left_)) > .01f) { bridge::setScale(zone->at, {perLength_ * (end_ - left_), zone->scale.y}); bridge::move(zone->at, {(left_ + end_) / 2, zone->pos.y}, zone->z, zone->angle); }
  if (std::fabs(end->pos.x - end_) > .01f) bridge::move(end->at, {end_, height_}, end->z, end->angle);
  return still;
}
constexpr int HELD = 120; // frames
void Gallery::letGo() { if (view_) bridge::freeCamera(); view_ = false; }
void Gallery::frame(float dt) {
  if (bridge::level() != LEVEL || (works_.empty() && hung_.empty())) { if (bridge::level() != LEVEL) { hung_.clear(); found_ = false; seen_ = 0; } letGo(); tags_.clear(); under_.clear(); return; }
  if (seen_ != bridge::loads()) { seen_ = bridge::loads(); wait_ = 0; due_ = 0; hold_ = still_ = inside_ = 0; eyeZ_ = 0; letGo(); hung_.clear(); found_ = false; tags_.clear(); under_.clear(); }
  if (wait_ < 20) { wait_ = bridge::activeViews() == 1 && !bridge::joined().empty() ? wait_ + 1 : 0; return; }
  if (inside_ > 0) inside_--; // somebody goes into a painting: the game still needs it, also to bring them back if there is no level
  else if (--due_ <= 0) { due_ = arrange() ? 600 : 5; }
  const auto people = bridge::joined(); under_.clear();
  if (const auto eye = bridge::camera(); std::fabs(eye.y - height_) < 20 && eye.z > eyeZ_ - .05f) { /* it goes closer when somebody jumps in */ eyeY_ = eye.y; eyeZ_ = eye.z; }
  // Without a level the game lets the players out of the painting again, where that was made: out of sight.
  if (back_.empty() && !last_.empty() && std::any_of(people.begin(), people.end(), [&](const Vec2& p) { return p.y < height_ + AWAY / 4; })) comeBackTo(last_);
  if (!back_.empty()) {
    // The game's camera leaves players alone who are far from what it shows, and pushes them to where it is. So it is made to show the painting, and once it has come there by itself it is let go.
    const Tag* t = nullptr; for (auto& o : tags_) if (o.id == back_) t = &o; const auto eye = bridge::camera(); hold_++;
    if (t && hold_ == 1) { const float half = bridge::viewSlope() * bridge::viewAspect() * eyeZ_; bridge::holdCamera({std::clamp(t->at.x, left_ + half, std::max(left_ + half, end_ - half)), eyeY_, eyeZ_}); view_ = true; }
    if (hold_ == HELD) letGo();
    still_ = hold_ > HELD + 3 && std::fabs(eye.x - camera_) < .02f ? still_ + 1 : 0; camera_ = eye.x;
    if (t && hold_ < HELD + 180 && still_ < 10) bridge::park({t->at.x, height_ + FLOOR + .1f}); else {
      letGo(); back_.clear();
#ifdef EDITOR_TEST
      logf("held for %d frames, the camera is at %.2f", hold_, eye.x);
#endif
    }
  }
  for (auto& t : tags_) {
    bool in = false; for (auto& p : people) in |= std::fabs(p.x - t.at.x) < 1.6f && std::fabs(p.y - height_) < 6; if (in) under_ = t.id;
    float& g = glow_[t.id]; g = std::clamp(g + (in ? dt : -dt) * 5, 0.f, 1.f); t.near_ = g;
  }
}

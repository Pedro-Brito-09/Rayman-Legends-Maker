// The route of a treasure chest in the editor: its stops, and what the chest does on the way to each.
#include <cmath>
#include "chest.h"
#include "cook.h"
#include "editor.h"

namespace {
constexpr uint32_t SOFT = 0xff7a5030, WARN = 0xffa02818;
#define AI "~4751ff08/genericBehavior/"
int numberOf(const Item& i, const char* key) { const Value* v = i.setting(key); return v ? v->i() : 0; }
}

int Editor::wayOf(const Item& i) { const int k = numberOf(i, WAY); return k > 0 && k < WAY_COUNT ? k : 0; }
bool Editor::isStop(const Item& i) const { const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); return e && Cook::stop(e->file); }
bool Editor::isChest(const Item& i) const { const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); return e && Cook::chest(e->file); }

/** The stops after `i`, in order. */
std::vector<int> Editor::stopsFrom(const Item& i) const {
  std::vector<int> out; for (const Item* at = &i; at && out.size() < 1000;) { const Item* next = nullptr; for (int id : at->links) if (const Item* k = level_.find(id); k && isStop(*k)) { next = k; break; } if (!next || next->id == i.id || std::find(out.begin(), out.end(), next->id) != out.end()) break; out.push_back(next->id); at = next; }
  return out;
}
/** The chest that comes by this stop, or null. */
const Item* Editor::chestOf(int stop) const { for (auto& c : level_.items) if (isChest(c)) { const auto all = stopsFrom(c); if (std::find(all.begin(), all.end(), stop) != all.end()) return &c; } return nullptr; }

/** One more stop after this chest or stop: on the way to the next one, or further along. */
void Editor::addStop(int after) {
  const Entry* e = catalog_.named("Chest stop"); const Item* a = level_.find(after); if (!e || !a) return; if (level_.items.size() >= 5000) return say("The level is full");
  const Item *next = nullptr, *was = nullptr; for (int id : a->links) if (const Item* k = level_.find(id); k && isStop(*k)) { next = k; break; } for (auto& k : level_.items) if (isStop(*a) && std::find(k.links.begin(), k.links.end(), after) != k.links.end() && (isStop(k) || isChest(k))) was = &k;
  Item n = make(*e, a->pos); n.z = a->z; if (next) n.pos = (a->pos + next->pos) * .5f; else { Vec2 d = was ? a->pos - was->pos : Vec2{6, 0}; const float far_ = d.length(); d = far_ > .5f ? d * (std::clamp(far_, 3.f, 12.f) / far_) : Vec2{6, 0}; n.pos = a->pos + d; }
  if (const Item* like = next ? next : a; isStop(*like)) if (const int k = wayOf(*like); k == 3 || k == 5) n.set(WAY, k); // still in the air, or in the water
  const int to = next ? next->id : 0; if (to) n.links.push_back(to); const int id = level_.add(std::move(n)).id;
  Item* from = level_.find(after); if (to) std::replace(from->links.begin(), from->links.end(), to, id); else from->links.push_back(id);
  select(id, false); ui_.noise(Sound::Place); say("Drag it where the chest should go");
}
/** Before these are gone: the stops around them hold together. */
void Editor::mendRoutes(const std::vector<int>& gone) {
  auto out = [&](int id) { return std::find(gone.begin(), gone.end(), id) != gone.end(); };
  for (auto& i : level_.items) { if (out(i.id) || !(isStop(i) || isChest(i))) continue;
    for (int& id : i.links) { const Item* k = level_.find(id); if (!k || !out(id) || !isStop(*k)) continue; for (int next : stopsFrom(*k)) if (!out(next)) { if (next != i.id && std::find(i.links.begin(), i.links.end(), next) == i.links.end()) id = next; break; } } }
}

/** The rows of a chest or one of its stops. True when something was added, and `i` is no longer there. */
bool Editor::inspectRoute(Item& i, float x, float& y, float w) {
  const bool chest = isChest(i); if (!chest && !isStop(i)) return false; char t[120];
  auto note = [&](const char* s, uint32_t c = SOFT) { ui_.label(s, x, y + 6, 12, c); y += 18; };
  const Item* by = chest ? &i : chestOf(i.id); const std::vector<int> all = by ? stopsFrom(*by) : std::vector<int>{}; const Item* first = all.empty() ? nullptr : level_.find(all[0]); const bool there = first && ((first->pos - by->pos).length() < SAME_PLACE || by->setting(AT_FIRST)); // it begins at the first one
  auto list = [&] {
    int n = 0; for (int id : all) { const Item* k = level_.find(id); n++; Rect q{x, y, w, 24}; y += 25; if (q.y > 720 || q.y < 30) continue; const bool over = ui_.hover(q), on = id == i.id;
      if (on || over) gfx_.fill({q.x * ui_.s, q.y * ui_.s, q.w * ui_.s, q.h * ui_.s}, on ? 0x90ffc93c : 0x50406fb4); snprintf(t, sizeof t, "%d.  %s", n, n == 1 && there ? "It starts here" : WAYS[wayOf(*k)].name); ui_.label(t, q.x + 8, q.y + 12, 14, INK);
      if (over) { ui_.tip("Click to change this stop"); if (ui_.in.pressed && !on) { select(id, false); ui_.noise(Sound::Click); } } } y += 6; };
  if (chest) {
    ui_.label("Its route", x, y + 10, 15); y += 24; if (all.empty()) note("Without stops it stays here"); else note("What it does on the way to each stop:");
    list(); if (ui_.button("stop+", {x, y, w, 28}, all.empty() ? "Add a stop" : "Add a stop at the end")) { addStop(all.empty() ? i.id : all.back()); return true; } if (ui_.hover({x, y, w, 28})) ui_.tip("The chest runs, jumps, flies or swims from stop to stop once it starts. At the last one it opens"); y += 34;
    if (first && (first->pos - i.pos).length() >= SAME_PLACE) { bool on = i.setting(AT_FIRST); if (ui_.checkbox("stop1", {x, y, w, 24}, "Starts at its first stop", on)) { if (on) i.set(AT_FIRST, 1); else unset(i, AT_FIRST); } if (ui_.hover({x, y, w, 24})) ui_.tip("Off: it starts here and goes to the first stop"); y += 32; }
    return false;
  }
  const size_t at = size_t(std::find(all.begin(), all.end(), i.id) - all.begin());
  if (by) snprintf(t, sizeof t, "Stop %d of %d", int(at) + 1, int(all.size())); ui_.label(by ? t : "Stop of a chest", x, y + 10, 15); y += 24;
  if (!by) { note("No chest comes by. Link a Treasure chest", WARN); note("or another stop to it", WARN); }
  if (by && !at && there) note("The chest starts here");
  else {
    static const std::vector<std::pair<int, const char*>> ROWS = [] { std::vector<std::pair<int, const char*>> r; for (int k = 0; k < WAY_COUNT; k++) r.push_back({k, WAYS[k].name}); return r; }(); const int now = wayOf(i);
    ui_.label("How the chest gets here", x, y + 8, 13); y += 20; if (const int k = pickRow("way", x, y, w, ROWS, now, WAYS[now].tip); k >= 0) { opened_.clear(); if (k) i.set(WAY, k); else unset(i, WAY); }
    if (now == 10 && by && !triggered(by->id)) { note("It stays here: link a trigger to the chest", WARN); note("to send it on", WARN); y += 4; }
    const bool swims = now == 5 || now == 6; auto usual = [&](const char* p, float none) { return by ? valueOf(*by, p) : none; };
    const float normal[] = {usual(swims ? AI "swimMinSpeed" : AI "minSpeed", swims ? 5.5f : 6.f), usual(swims ? AI "swimMaxSpeed" : AI "maxSpeed", swims ? 14.f : 25.f), usual(AI "safeDistance", 6)};
    static constexpr struct { const char *name, *tip, *format; float per, lo, hi; } SHOW[] = {{"Speed, players far", "How fast it comes here while the players are far behind", "%.1f m/s", .05f, .1f, 100}, {"Speed, players close", "How fast it comes here with a player right behind it", "%.1f m/s", .05f, .1f, 100}, {"Close is within", "From this distance on it gets faster the closer a player is. A chest that waits runs off when one is this close", "%.1f m", .05f, .1f, 100}};
    for (int k = 0; k < 3; k++) { const Value* s = i.setting(PACES[k].key); float v = s ? s->f() : normal[k]; const int c = amount(PACES[k].key, SHOW[k].name, SHOW[k].tip, x, y, w, v, SHOW[k].per, SHOW[k].lo, SHOW[k].hi, SHOW[k].format, s); if (c == 1) i.set(PACES[k].key, v); if (c == 2) unset(i, PACES[k].key); }
    y += 4; auto three = [&](const char* key, const char* name, std::initializer_list<const char*> names, const char* tip) { ui_.label(name, x, y + 8, 13); y += 20; if (const int k = choose(key, x, y, w, names, numberOf(i, key), tip); k >= 0) { if (k) i.set(key, k); else unset(i, key); } };
    three("chest/open", "Hits, from here on", {"As before", "Open it", "Do nothing"}, "Whether players can break the chest open before its last stop. At the last one they always can, unless hits do nothing");
    three("chest/camera", "Camera, from here on", {"As before", "Follows it", "Ignores it"}, "Whether the view keeps the chest in sight");
    bool small = i.setting("chest/small"); if (ui_.checkbox("chest/small", {x, y, w, 24}, "Changes size on the way", small)) { if (small) i.set("chest/small", 1); else unset(i, "chest/small"); } if (ui_.hover({x, y, w, 24})) ui_.tip("It gets small, or as big as before if it was small. How small is a setting of the chest"); y += 30;
  }
  if (ui_.button("stop+", {x, y, w, 28}, "Add a stop after this")) { addStop(i.id); return true; } y += 36;
  if (by) { const Rect q{x, y, w, 28}; if (ui_.button("tochest", q, "Select its chest")) { select(by->id, false); return true; } y += 36; if (all.size() > 1) { ui_.label("The whole route", x, y + 8, 13); y += 20; list(); } }
  return false;
}

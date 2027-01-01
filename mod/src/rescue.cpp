// Rescue rooms: a door that leads to a hidden room, and the ritual that brings the players back out once the Teensy in there is free.
// The game wants more parts than makers should have to place, so they are added here the way the stock levels have them.
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include "cook.h"

namespace {
constexpr const char *LINKS = "44376f1b", *CHECKPOINT = "5534cae2", *TEENSY = "2fba13a8", *PAGE = "a68df4a2", *GREETER = "c9783af";
constexpr const char* GROUP = "world/music/level/mu_rl_c1_goingdown/mu_rl_c1_goingdown.isc#6/0/14";
constexpr unsigned DOOR_TAG = 0x1b644538, GREET_TAG = 0x9dc28def, SPAWN_TAG = 0xd354336e;
constexpr float NEARBY = 12, LEVEL_WITH = 4, BESIDE = 6; // how far from a door its checkpoint may be to the side and up or down, and the place where the rescued one waits
Value* partOf(Value& a, const char* type) { if (a.find("COMPONENTS")) for (auto& c : a.at("COMPONENTS").items()) if (c["$class"].str() == type) return &c; return nullptr; }
Value to(const std::string& name) { return Value::object({{"levels", Value::array()}, {"id", name}, {"absolute", 0}}); }
Value link(const std::string& name) { return Value::object({{"Path", to(name)}, {"TagValues", Value::array()}}); }
Value link(const std::string& name, unsigned tag, const char* v) { return Value::object({{"Path", to(name)}, {"TagValues", Value::array({Value::object({{"Tag", tag}, {"Value", v}})})}}); }
bool linked(const Item& a, const Item& b) { return std::find(a.links.begin(), a.links.end(), b.id) != a.links.end() || std::find(b.links.begin(), b.links.end(), a.id) != b.links.end(); }
/** Every path in a thing, but not those in a scene inside it. */
template <class F> void paths(Value& v, F&& f) {
  if (v.isArray()) { for (auto& q : v.items()) paths(q, f); return; } if (!v.isObject()) return;
  if (v.find("levels") && v.find("id") && v.find("absolute")) return f(v); for (auto& [k, q] : v.members()) if (k != "SCENE") paths(q, f);
}
}

bool Cook::hasPart(const Item& i, const char* type) const { const Value* e = i.ground ? nullptr : catalog_.example(i.ref); const Value* all = e ? e->find("COMPONENTS") : nullptr; return all && std::any_of(all->items().begin(), all->items().end(), [&](const Value& c) { return c["$class"].str() == type; }); }
bool Cook::rescueDoor(const Item& i) const { return hasPart(i, GREETER); }
/** Where a door can lead: another door, a portal or a bare point. */
bool Cook::arrival(const Item& i) const { if (i.ground || rescueDoor(i)) return false; const Entry* e = catalog_.find(i.ref); return e && (hasPart(i, PAGE) || e->file.find("logicactor/bouncetarget") != std::string::npos); }
bool Cook::holdsTeensy(const Item& i, const Level& l) const {
  if (hasPart(i, TEENSY)) return true; const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); if (!e || (post(e->file) && i.setting(FREE))) return false; bool brings = plant(e->file) && i.setting(IN_PLANT);
  for (const char* f : {"/prisonercage.tpl", "/prisonercage_up.tpl", "/flyingprisonercage.tpl", "/post.tpl", "/teensyrocket.tpl"}) brings |= e->file.find(f) != std::string::npos;
  return brings && std::none_of(i.links.begin(), i.links.end(), [&](int id) { const Item* k = l.find(id); return k && hasPart(*k, TEENSY); });
}

/** What belongs to a door: where it leads, the checkpoint next to it, and the point where the rescued one waits if somebody placed one. */
Cook::Way Cook::wayOf(const Item& door, const Level& l) const {
  Way w; float best = NEARBY; auto far_ = [&](const Item& i) { return (i.pos - door.pos).length(); };
  for (int id : door.links) if (const Item* i = l.find(id)) {
    if (hasPart(*i, CHECKPOINT)) { if (!w.checkpoint) w.checkpoint = id; continue; } if (!arrival(*i)) continue;
    if (!hasPart(*i, PAGE) && far_(*i) < BESIDE) { if (!w.waits) w.waits = id; } else if (!w.entrance) w.entrance = id;
  }
  if (!w.entrance) for (auto& i : l.items) if (i.id != door.id && arrival(i) && std::find(i.links.begin(), i.links.end(), door.id) != i.links.end()) { w.entrance = i.id; break; }
  if (!w.checkpoint) for (auto& i : l.items) if (std::fabs(i.pos.y - door.pos.y) < LEVEL_WITH && far_(i) < best && hasPart(i, CHECKPOINT)) best = far_(i), w.checkpoint = i.id;
  return w;
}

/** Which Teensy and which door every ritual belongs to. Links decide; without them it is the closest ones. */
std::vector<Cook::Rescue> Cook::rescues(const Level& l) const {
  std::vector<Rescue> out; std::vector<const Item*> doors, held; std::map<int, Way> ways; std::set<int> taken;
  for (auto& i : l.items) { const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); if (e && ritual(e->file)) out.push_back({i.id, 0, 0}); } if (out.empty()) return out;
  for (auto& i : l.items) { if (rescueDoor(i)) doors.push_back(&i), ways[i.id] = wayOf(i, l); if (holdsTeensy(i, l)) held.push_back(&i); }
  auto brought = [&](const Item& r, const Item& t) { if (linked(r, t)) return true; for (auto& c : l.items) if (linked(r, c) && !rescueDoor(c) && std::find(c.links.begin(), c.links.end(), t.id) != c.links.end()) return true; return false; }; // also by its cage
  for (bool sure : {true, false}) for (auto& r : out) { const Item& at = *l.find(r.ritual);
    if (!r.teensy) { float best = 1e9f; for (auto* t : held) if (const float d = (t->pos - at.pos).length(); d < best && !taken.count(t->id) && (!sure || brought(at, *t))) best = d, r.teensy = t->id; if (r.teensy) taken.insert(r.teensy); }
    if (!r.door) { float best = 1e9f; for (auto* d : doors) { const Item* in = l.find(ways[d->id].entrance); const float away = ((in ? in->pos : d->pos) - at.pos).length() + (in ? 0 : 1e6f); if (away < best && (!sure || linked(at, *d))) best = away, r.door = d->id; } }
  }
  return out;
}

/** Adds the parts of the rescue rooms to a level that is to be played. */
void Cook::rescueRooms(const Level& l, std::vector<Value>& actors) {
  auto by = [&](const std::string& n) { for (auto& a : actors) if (a["USERFRIENDLY"].str() == n) return &a; return static_cast<Value*>(nullptr); };
  auto kidsOf = [&](Value* a) { Value* c = a ? partOf(*a, LINKS) : nullptr; return c ? &c->at("Children").items() : nullptr; };
  auto refOf = [&](const char* end) { for (auto& e : catalog_.entries()) if (e.file.ends_with(end)) return e.ref; return std::string(); };
  const auto all = rescues(l); std::set<std::string> rituals; for (auto& r : all) rituals.insert(liveName(r.ritual)); std::map<int, std::string> back; std::string spot, plain, flag;
  for (auto& d : l.items) { if (!rescueDoor(d)) continue; if (spot.empty()) spot = refOf("logicactor/bouncetargetwithprefetcharea.tpl"), plain = refOf("logicactor/bouncetarget.tpl"), flag = refOf("/checkpoint_innovisualnotrigger.tpl");
    const std::string name = liveName(d.id); if (!by(name)) continue; const Way w = wayOf(d, l); const Entry* e = catalog_.find(d.ref); const bool cage = e->file.find("cagedoor") != std::string::npos, small = e->file.find("smalldoor") != std::string::npos; const float side = (cage ? -1.f : 1.f) * (d.flip ? -1.f : 1.f);
    auto beside = [&](float x, float y) { return d.pos + Vec2{x * side * std::fabs(d.scale.x), y * std::fabs(d.scale.y)}; };
    std::vector<Value> add; std::string waits = name + "k", flagged = name + "y";
    if (w.waits) waits = liveName(w.waits); else { Value v = actor(spot.c_str(), waits, small ? beside(2.33f, .34f) : cage ? beside(1.86f, .65f) : beside(1.43f, .18f), d.z); if (!v.isNull()) { if (auto* k = kidsOf(&v)) k->clear(); add.push_back(std::move(v)); } }
    if (w.checkpoint) flagged = liveName(w.checkpoint); else if (Value v = actor(flag.c_str(), flagged, beside(4.5f, 1.1f), d.z); !v.isNull()) {
      v.at("SCALE") = Value::array({1.f, 1.f}); if (Value* c = partOf(v, CHECKPOINT)) c->at("INDEX") = 0xffffffffu; if (auto* k = kidsOf(&v)) { k->clear();
        for (int n = 0; n < 5; n++) if (Value s = actor(plain.c_str(), flagged + std::to_string(n), beside(3.5f + .5f * n, .28f), d.z); !s.isNull()) { k->push_back(link(flagged + std::to_string(n), SPAWN_TAG, "spawnpos")); add.push_back(std::move(s)); } } add.push_back(std::move(v)); }
    back[d.id] = flagged; if (auto* k = kidsOf(by(name))) {
      std::erase_if(*k, [&](const Value& v) { const std::string id = v["Path"]["id"].str(); return id == waits || id == flagged || rituals.count(id) || (w.entrance && id == liveName(w.entrance)); });
      if (w.entrance) k->insert(k->begin(), link(liveName(w.entrance))); k->insert(k->begin(), link(waits, GREET_TAG, "")); k->push_back(link(flagged)); }
    if (w.checkpoint) if (auto* k = kidsOf(by(flagged))) for (auto& c : *k) for (auto& o : l.items) if (o.ref == plain && c["Path"]["id"].str() == liveName(o.id)) { c = link(liveName(o.id), SPAWN_TAG, "spawnpos"); break; } // where each of the players stands
    if (w.entrance) if (auto* k = kidsOf(by(liveName(w.entrance)))) std::erase_if(*k, [&](const Value& v) { return v["Path"]["id"].str() == name; }); // a link drawn the other way round means the same, not a way back
    for (auto& a : add) actors.push_back(std::move(a));
  }
  // The ritual asks everyone in its own scene who is to be rescued, and the last to answer it is. So it and its Teensy get a small scene of their own.
  std::map<std::string, std::string> moved; std::vector<Value> rooms;
  for (auto& r : all) { const std::string name = liveName(r.ritual), room = name + "v"; const Item* t = l.find(r.teensy); const std::string who = t ? hasPart(*t, TEENSY) ? liveName(t->id) : liveName(t->id) + "t" : std::string();
    Value *a = by(name), *q = who.empty() ? nullptr : by(who); auto b = back.find(r.door); Value g = a && q && b != back.end() && partOf(*q, TEENSY) ? actor(GROUP, room, {}) : Value();
    if (g.isNull()) { std::erase_if(actors, [&](const Value& v) { return v["USERFRIENDLY"].str() == name; }); continue; } // the game does not expect one without a door or a Teensy
    if (auto* k = kidsOf(a)) { std::set<std::string> drop{liveName(r.door), b->second, who}; if (t) drop.insert(liveName(t->id)); std::erase_if(*k, [&](const Value& v) { return drop.count(v["Path"]["id"].str()) != 0; }); k->insert(k->begin(), link(b->second)); k->insert(k->begin(), link(liveName(r.door), DOOR_TAG, "")); }
    if (t) for (auto& c : l.items) if (linked(c, *l.find(r.ritual))) if (auto* k = kidsOf(by(liveName(c.id)))) std::erase_if(*k, [&](const Value& v) { return v["Path"]["id"].str() == name; });
    if (Value& kind = partOf(*q, TEENSY)->at("prisonerType"); !kind.i()) kind = 4; /* one that does not count is never asked */ g.at("SCENE") = Value(); moved[name] = moved[who] = room; rooms.push_back(std::move(g));
  }
  if (rooms.empty()) return;
  for (auto& a : actors) { auto me = moved.find(a["USERFRIENDLY"].str()); const std::string* in = me == moved.end() ? nullptr : &me->second;
    paths(a, [&](Value& p) { const std::string id = p["id"].str(); if (id.empty() || p["levels"].size()) return; auto k = moved.find(id); const std::string* out = k == moved.end() ? nullptr : &k->second; if ((!in && !out) || (in && out && *in == *out)) return;
      std::vector<Value> way; if (in) way.push_back(Value::object({{"name", ""}, {"parent", 1}})); if (out) way.push_back(Value::object({{"name", *out}, {"parent", 0}})); p.at("levels") = Value::array(std::move(way)); }); }
  for (auto& g : rooms) { const std::string room = g["USERFRIENDLY"].str(); g.at("SCENE") = bareScene(); auto& list = g.at("SCENE").at("ACTORS").items(); for (auto& a : actors) if (auto k = moved.find(a["USERFRIENDLY"].str()); k != moved.end() && k->second == room) list.push_back(std::move(a)), a = Value(); std::erase_if(actors, [&](const Value& a) { return a.isNull(); }); }
  for (auto& g : rooms) actors.push_back(std::move(g));
}

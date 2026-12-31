#include "level.h"
#include <algorithm>

Vec2 Item::centre() const {
  if (!ground || points.empty()) return pos;
  Vec2 lo = points[0].at, hi = lo;
  for (auto& p : points) { lo = {std::min(lo.x, p.at.x), std::min(lo.y, p.at.y)}; hi = {std::max(hi.x, p.at.x), std::max(hi.y, p.at.y)}; }
  return (lo + hi) * .5f;
}
void Item::shift(Vec2 by) { if (!ground) pos = pos + by; for (auto& p : points) p.at = p.at + by; }
float Item::girth(Vec2 way, Vec2 scale) { const float n = way.length(), k = n > .001f ? Vec2{way.x * scale.x, way.y * scale.y}.length() / n : 0; return k > .001f ? std::fabs(scale.x * scale.y) / k : 1; }
void Item::set(const std::string& path, Value v) { for (auto& [k, x] : settings) if (k == path) { x = std::move(v); return; } settings.emplace_back(path, std::move(v)); }

namespace {
/** Light glow. Up to 1.4.1 it was drawn like ground, though it only ever showed at its first point. */
constexpr const char* GLOW = "world/jungle_retro/level/ju_bosspursuit/subscene/bossplant_graph.isc#f114";
Value pair(Vec2 v) { return Value::array({v.x, v.y}); }
struct Bad { const char* why; };
float number(const Value& v, float other, float lo = -100000, float hi = 100000) { float f = v.isNull() ? other : v.f(other); if (!(f >= lo && f <= hi)) throw Bad{"a number is out of range"}; return f; }
Vec2 vec(const Value& v, Vec2 other) { return v.size() < 2 ? other : Vec2{number(v[0], 0), number(v[1], 0)}; }
std::string text(const Value& v, size_t most) { std::string s = v.str().substr(0, most); for (char& c : s) if (uint8_t(c) < 32 || uint8_t(c) > 126) c = '?'; return s; }
uint32_t colour(const Value& v, uint32_t other) { return v.isNumber() ? uint32_t(std::clamp(v.num(), 0., 16777215.)) | 0xff000000 : other; }
}

/** A ninth value of a step: how far each point of the ground goes. */
static void shapeOut(const Stride& s, const Item& i, Value& to) { if (s.shape.empty() && (!s.placed() || !i.motion.shapes())) return; std::vector<Value> all; if (s.shape.empty()) all.resize(i.points.size() * 2, Value(0)); for (auto& v : s.shape) all.push_back(v.x), all.push_back(v.y); to.items().push_back(Value::array(std::move(all))); }
static void shapeIn(const Value& s, const Item& i, Stride& to) {
  if (!i.ground || !to.placed()) return; if (s.size() < 9) { if (i.motion.steps.size() > 1) for (size_t k = i.motion.steps.size() - 1; k-- > 0;) if (i.motion.steps[k].placed()) { to.shape = i.motion.steps[k].shape; break; } return; } // says nothing about its shape: it keeps the one before. Back to normal is written as zeros
  const Value& v = s[8]; bool any = false;
  for (size_t k = 0; k < i.points.size(); k++) { to.shape.push_back({number(v[k * 2], 0), number(v[k * 2 + 1], 0)}); any |= to.shape.back() != Vec2{}; } if (!any) to.shape.clear();
}
std::string Level::save() const {
  Value list = Value::array();
  for (auto& i : items) {
    Value v = Value::object({{"id", i.id}, {"ref", i.ref}, {"name", i.name}});
    if (i.ground) {
      std::vector<Value> p; for (auto& q : i.points) p.push_back(q.edge ? Value::array({q.at.x, q.at.y, q.edge}) : pair(q.at));
      v.at("points") = Value::array(std::move(p)); if (!i.closed) v.at("open") = true;
    } else {
      v.at("at") = pair(i.pos); if (i.angle != 0) v.at("angle") = i.angle; if (i.scale != Vec2{1, 1}) v.at("scale") = pair(i.scale); if (i.flip) v.at("flip") = true;
    }
    if (i.z != 0) v.at("z") = i.z;
    if (!i.settings.empty()) { std::vector<Value::Member> m; for (auto& [k, x] : i.settings) m.emplace_back(k, x); v.at("set") = Value::object(std::move(m)); }
    if (!i.links.empty()) { std::vector<Value> l(i.links.begin(), i.links.end()); v.at("links") = Value::array(std::move(l)); }
    if (i.motion.kind) v.at("moves") = Value::object({{"kind", i.motion.kind}, {"to", pair(i.motion.to)}, {"seconds", i.motion.seconds}, {"offset", i.motion.offset}, {"waits", i.motion.waits}}); if (i.motion.kind && i.motion.whole) v.at("moves").at("whole") = true;
    if (i.motion.kind == Motion::Steps) { std::vector<Value> all; for (auto& s : i.motion.steps) all.push_back(Value::array({s.kind, s.to.x, s.to.y, s.seconds, s.turn, s.size, s.in, s.out})), shapeOut(s, i, all.back()); v.at("moves").at("steps") = Value::array(std::move(all)); v.at("moves").at("after") = i.motion.after; }
    if (i.group) v.at("group") = i.group;
    if (i.parent) v.at("parent") = i.parent; if (i.parent && i.leaves) v.at("leaves") = true;
    if (i.locked) v.at("locked") = true;
    list.items().push_back(std::move(v));
  }
  const Mood& m = mood; Value look = Value::object({{"sky", m.sky & 0xffffff}, {"light", m.light & 0xffffff}, {"back", m.back & 0xffffff}, {"glow", m.glow}, {"saturation", m.saturation}, {"contrast", m.contrast}, {"brightness", m.brightness}, {"blur", m.blur},
    {"oldTv", m.oldTv}, {"noise", m.noise}, {"fisheye", m.fisheye}, {"negative", m.negative}, {"mosaic", m.mosaic}});
  auto lamp = [&](const char* k, uint32_t c, uint32_t plain) { if (c != plain) look.at(k) = c & 0xffffff; }; lamp("midLight", m.midLight, Mood::PLAIN); lamp("midBack", m.midBack, Mood::NONE); lamp("foreLight", m.foreLight, Mood::PLAIN); lamp("foreBack", m.foreBack, Mood::NONE);
  // The goals lie with the look: the server keeps whatever is in there, and older versions of the mod skip it.
  if (goals.cups()) look.at("bronze") = goals.bronze, look.at("silver") = goals.silver, look.at("gold") = goals.gold;
  if (goals.teensies != 10) look.at("teensies") = goals.teensies; if (!goals.murphy) look.at("noMurphy") = 1; if (goals.critters) look.at("critters") = 1; if (remix) look.at("remix") = 1; if (!recap.empty()) look.at("recap") = recap; if (!hub.empty()) look.at("hub") = hub; if (!under.empty()) look.at("under") = under;
  Value v = Value::object({{"format", 1}, {"game", "Rayman Legends"}, {"name", name}, {"author", author}, {"about", about}, {"hard", hard}, {"online", online}, {"music", music}, {"cleared", cleared}, {"time", time},
    {"mood", std::move(look)},
    {"items", std::move(list)}});
  if (lums >= 0) v.at("lums") = lums, v.at("all") = all;
  return v.dump(true);
}

Vec2 Level::pivot(const Item& i) const {
  const auto all = crew(i); if (all.size() < 2) return i.centre(); Vec2 lo{1e9f, 1e9f}, hi{-1e9f, -1e9f}; auto take = [&](Vec2 p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)}; };
  for (int id : all) if (const Item* o = find(id)) { if (o->points.empty()) take(o->pos); for (auto& p : o->points) take(p.at); } return (lo + hi) * .5f;
}

std::string Level::fingerprint() const {
  Level l; l.items = items; l.goals.murphy = goals.murphy; l.goals.critters = goals.critters; for (auto& i : l.items) { i.name.clear(); if (!leader(i.group)) i.group = 0; i.locked = false; }
  uint64_t h = 14695981039346656037ull; for (char c : l.save()) h = (h ^ uint8_t(c)) * 1099511628211ull;
  char t[20]; snprintf(t, 20, "%016llx", static_cast<unsigned long long>(h)); return t;
}

bool Level::load(const std::string& source, std::string& error) {
  Value v; Level l;
  if (source.size() > MOST) { error = "it is bigger than 8 MB"; return false; }
  if (!Value::parse(source, v) || !v.isObject()) { error = "this is not a level file"; return false; }
  if (v["format"].i() != 1) { error = "this level needs a newer version of the editor"; return false; }
  try {
    l.name = text(v["name"], 60); if (l.name.empty()) l.name = "Untitled"; l.author = text(v["author"], 40); l.about = text(v["about"], 300); l.hard = std::clamp(v["hard"].i(), 0, 5); l.online = text(v["online"], 40);
    l.music = text(v["music"], 40); l.cleared = text(v["cleared"], 16); l.time = number(v["time"], 0, 0, 1e6f); l.lums = v["lums"].isNumber() ? int(number(v["lums"], 0, 0, 999999)) : -1; l.all = v["all"].truthy();
    const Value& m = v["mood"]; Mood& d = l.mood;
    d.sky = colour(m["sky"], d.sky); d.light = colour(m["light"], d.light); d.back = colour(m["back"], d.back); d.midLight = colour(m["midLight"], d.midLight); d.midBack = colour(m["midBack"], d.midBack); d.foreLight = colour(m["foreLight"], d.foreLight); d.foreBack = colour(m["foreBack"], d.foreBack);
    d.glow = number(m["glow"], 0, 0, 5); d.saturation = number(m["saturation"], 1, 0, 5); d.contrast = number(m["contrast"], 0, -5, 5); d.brightness = number(m["brightness"], 0, -5, 5); d.blur = number(m["blur"], 0, 0, 20);
    d.oldTv = m["oldTv"].truthy(); d.noise = m["noise"].truthy(); d.fisheye = m["fisheye"].truthy(); d.negative = m["negative"].truthy(); d.mosaic = m["mosaic"].truthy();
    Goals& g = l.goals; g.bronze = int(number(m["bronze"], 150, 1, 99999)); g.silver = int(number(m["silver"], 300, 1, 99999)); g.gold = int(number(m["gold"], 600, 1, 99999)); g.teensies = int(number(m["teensies"], 10, 0, 999)); g.murphy = !m["noMurphy"].truthy(); g.critters = m["critters"].truthy(); g.tidy(); l.remix = m["remix"].truthy(); l.recap = text(m["recap"], 20); l.hub = text(m["hub"], 8); if (l.hub.size() != 8) l.hub.clear(); l.under = text(m["under"], 8); if (l.under.size() != 8 || !l.hub.empty()) l.under.clear();
    if (v["items"].items().size() > 5000) throw Bad{"it has more than 5,000 objects in it"};
    for (auto& x : v["items"].items()) {
      Item i; i.id = x["id"].i(); i.ref = text(x["ref"], 300); i.name = text(x["name"], 60);
      if (i.id <= 0 || i.id > 1000000 || l.find(i.id)) throw Bad{"two objects share a number"};
      if (i.ref.find('#') == std::string::npos) throw Bad{"it uses something unknown"};
      if (x.find("points")) {
        i.ground = true; i.closed = !x["open"].truthy();
        for (auto& p : x["points"].items()) i.points.push_back({vec(p, {}), std::clamp(p[2].i(), 0, 4)});
        if (i.points.size() < 2 || i.points.size() > 1000) throw Bad{"a piece of ground has too few or too many points"};
      }
      i.pos = vec(x["at"], {}); i.z = number(x["z"], 0, -1000, 1000); i.angle = number(x["angle"], 0, -1000, 1000); i.scale = vec(x["scale"], {1, 1}); if ((std::fabs(i.scale.x) > 201 || std::fabs(i.scale.y) > 201) && i.name == "Lum chain") i.scale = {1, 1}; /* 1.4.1 could stretch a lum chain without end */ i.flip = x["flip"].truthy();
      if (i.ground && i.ref == GLOW) { i.ground = false; i.pos = i.points[0].at; i.points.clear(); i.closed = true; }
      for (auto& [k, s] : x["set"].members()) if (i.settings.size() < 200 && !s.isObject() && !s.isArray()) i.settings.emplace_back(k.substr(0, 200), s);
      for (auto& k : x["links"].items()) if (i.links.size() < 200) i.links.push_back(k.i());
      const Value& q = x["moves"]; if (q.isObject()) {
        i.motion.kind = std::clamp(q["kind"].i(), 0, 4); i.motion.to = vec(q["to"], {8, 0}); i.motion.seconds = number(q["seconds"], 3, .1f, 600); i.motion.offset = number(q["offset"], 0, 0, 1); i.motion.waits = q["waits"].truthy(); i.motion.whole = q["whole"].truthy(); if (i.motion.whole) for (auto& s : i.motion.steps) s.shape.clear();
        if (i.motion.kind == Motion::Steps) {
          i.motion.after = std::clamp(q["after"].i(), 0, 2);
          for (auto& s : q["steps"].items()) if (i.motion.steps.size() < Motion::MOST) i.motion.steps.push_back({std::clamp(s[0].i(), 0, 6), {number(s[1], 0), number(s[2], 0)}, number(s[3], 2, 0, 600), number(s[4], 0), number(s[5], 1, .01f, 100), number(s[6], 0, 0, 1), number(s[7], 0, 0, 1), {}}), shapeIn(s, i, i.motion.steps.back());
          if (i.motion.steps.empty()) i.motion = {};
        }
      }
      i.group = std::max(0, x["group"].i()); i.parent = std::max(0, x["parent"].i()); i.leaves = i.parent && x["leaves"].truthy(); i.locked = x["locked"].truthy();
      l.nextId = std::max(l.nextId, i.id + 1); l.items.push_back(std::move(i));
    }
    for (auto& i : l.items) std::erase_if(i.links, [&](int id) { return !l.find(id) || id == i.id; });
    for (auto& i : l.items) if (i.parent && (!l.find(i.parent) || l.hangs(i.parent, i.id))) i.parent = 0, i.leaves = false; // nothing hangs on itself
  } catch (const Bad& b) { error = std::string("the file is damaged: ") + b.why; return false; }
  *this = std::move(l); return true;
}

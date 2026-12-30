#include "cook.h"
#include "songs.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <optional>
#include <set>

namespace {
// Examples in the stock levels for the parts a level always needs.
constexpr const char* SKY = "enginedata/defaultloadingscreen/defaultblackscreen.isc#0";
constexpr const char* LIGHT = "world/ocean/level/oc_rl_c1_shaolin_1/oc_rl_c1_shaolin_1.isc";
constexpr const char* LIGHT_FILE = "resolvebothmask.tpl";
constexpr const char* PICTURE = "world/jungle_retro/level/cages/subscene/ju_mapcage_a5_graph.isc#0";
constexpr const char* PRIZE = "world/ocean_retro/level/oc_b3/subscene/oc_b3_ld.isc#176"; // a trigger that hands out prize bubbles
constexpr const char* GROUP = "world/music/level/mu_rl_c1_goingdown/mu_rl_c1_goingdown.isc#6/0/14";
constexpr const char* MOVER = "world/mountain/level/mo_rl_arena/mo_rl_arena.isc#2/121";
constexpr const char *LINKS = "44376f1b", *CHECKPOINT = "5534cae2", *MOTION = "b5a9e174", *TEENSY = "2fba13a8";
constexpr uint32_t NOBODY = 0xffffffff;

bool isFrieze(const std::string& ref) { size_t p = ref.find_last_of("/#"); return p != std::string::npos && ref[p + 1] == 'f'; }
Value pair(Vec2 v) { return Value::array({v.x, v.y}); }
Value triple(Vec2 v, float z = 0) { return Value::array({v.x, v.y, z}); }
Value colour(uint32_t c) { return Value::array({float(c >> 16 & 255) / 255, float(c >> 8 & 255) / 255, float(c & 255) / 255, 1.f}); }
Value path(const std::string& name) { return Value::object({{"levels", Value::array()}, {"id", name}, {"absolute", 0}}); }
Value* component(Value& actor, const char* hash) { for (auto& c : actor.at("COMPONENTS").items()) if (c["$class"].str() == hash) return &c; return nullptr; }
Value emptyScene() {
  return Value::object({{"ENGINE_VERSION", 0}, {"DEPENDENCIES", Value::array()}, {"FRISE", Value::array()}, {"METAFRIEZE", Value::array()}, {"ACTORS", Value::array()}, {"friezeConnections", Value::array()},
    {"sceneConfigs", Value::object({{"activeSceneConfig", 0}, {"sceneConfigs", Value::array()}})}});
}
/** Writes a value where `peek` would find one of the same kind. */
void put(Value& thing, const std::string& where, const Value& v) { auto* at = const_cast<Value*>(Cook::peek(thing, where)); if (at && at->type() == v.type()) *at = v; }
/** Whether a level may change this at all: never what a thing is, how it is linked, or where a line of ground stands. */
bool open(const std::string& where) {
  static const std::set<std::string> OWN{"PrimitiveParameters", "AtlasIndex", "AtlasTessellationIndex", "Thickness", "UvX_Offset", "UvY_Offset", "UvX_Flip", "UvY_Flip", "uvY_Tile", "Filling_OffSetUv", "SwitchTexturePipeExtremity", "SwitchExtremityStart", "SwitchExtremityStop", "DepthOffset", "UseMovingCollision", "LockTexture", "UseTemplatePrimitiveParams"};
  size_t p = where.find('/'); if (p == std::string::npos || (where + "/").find("/$class/") != std::string::npos) return false; std::string part = where.substr(0, p);
  return part.empty() ? OWN.count(where.substr(1, where.find('/', 1) - 1)) > 0 : part != LINKS && part != CHECKPOINT;
}
/** Puts the settings of a level into a thing, those that make sense. */
void change(Value& thing, const Item& i, const Catalog& catalog) {
  std::map<std::string, Value> files; const Entry* e = catalog.find(i.ref);
  for (auto& [where, v] : i.settings) {
    const Value* now = open(where) ? Cook::peek(thing, where) : nullptr; if (!now || now->type() != v.type()) continue;
    if (v.isNumber()) { double n = v.num(), was = now->num(); bool name = n == std::floor(n) && n >= 0 && n <= NOBODY && (n == NOBODY || was > 1e6); if (!name && !(std::fabs(n) <= Cook::most(was))) continue; if (where == "/AtlasIndex" && (n < 0 || (e && e->pictures > 0 && n >= std::max(double(e->pictures), was + 1)))) continue; } // names are kept as big whole numbers
    size_t p = where.rfind('/'); std::string last = where.substr(p + 1); if (v.isString() && (last == "file" || last == "dir")) { std::string of = where.substr(0, p); if (const Value* f = Cook::peek(thing, of); f && !files.count(of)) files.emplace(of, *f); }
    put(thing, where, v);
  }
  auto name = [](const Value& f) { return f["dir"].str() + f["file"].str(); }; auto kind = [](const std::string& s) { size_t d = s.rfind('.'); return d == std::string::npos ? std::string() : s.substr(d); };
  for (auto& [where, was] : files) if (auto* f = const_cast<Value*>(Cook::peek(thing, where))) if (std::string n = name(*f); !n.empty() && (!catalog.has(n) || (!name(was).empty() && kind(n) != kind(name(was))))) *f = was; // only another file of the game, and of the same kind
}
/** Makes the game rebuild a frieze's picture and collision when it loads. */
void forgetShape(Value& f, Vec2 pos, float angle, Vec2 scale) {
  float c = std::cos(angle), s = std::sin(angle);
  f.at("PreComputedForCook") = 0; f.at("CollisionData") = f.at("MeshStaticData") = f.at("MeshBuildData") = Value();
  Value& x = f.at("XfForCook"); x.at("Pos") = pair(pos); x.at("Rot").at("Col1") = Value::array({c * scale.x, s * scale.x}); x.at("Rot").at("Col2") = Value::array({-s * scale.y, c * scale.y});
}
/** A closed outline runs clockwise and repeats its first point at the end; an open one runs as drawn. */
bool setOutline(Value& f, const Item& i) {
  std::vector<GroundPoint> p; float area = 0;
  for (auto& q : i.points) if (p.empty() || (q.at - p.back().at).length() > .01f) p.push_back(q);
  if (i.closed) {
    while (p.size() > 1 && (p.front().at - p.back().at).length() <= .01f) p.pop_back();
    if (p.size() < 3) return false;
    for (size_t k = 0; k < p.size(); k++) { Vec2 a = p[k].at, b = p[(k + 1) % p.size()].at; area += a.x * b.y - b.x * a.y; }
    if (area > 0) { std::vector<GroundPoint> r; for (size_t k = p.size(); k--;) r.push_back({p[k].at, p[(k + p.size() - 1) % p.size()].edge}); p = std::move(r); }
    if (i.ref.find("fo_b3_ld.isc#f1") != std::string::npos) { // Dragon ground leaves out the corner it begins at, so it begins halfway along its underside
      size_t low = 0; auto mid = [&](size_t k) { return (p[k].at + p[(k + 1) % p.size()].at) * .5f; }; for (size_t k = 1; k < p.size(); k++) if (mid(k).y < mid(low).y) low = k;
      GroundPoint half{mid(low), p[low].edge}; std::rotate(p.begin(), p.begin() + int((low + 1) % p.size()), p.end()); p.insert(p.begin(), half);
    }
    p.push_back(p[0]);
  }
  if (p.size() < 2) return false;
  if (p.size() == 2 && !i.closed && i.ref.find("musical_3_eyeofthetrigger_graph.isc#f256") != std::string::npos) p.insert(p.begin() + 1, {p[0].at + (p[1].at - p[0].at) * .2f, p[0].edge}); // light rays do not show with fewer than three points
  const float turn = !i.closed && i.ref.find("fo_rl_pal_drc_lavaeasy_graph.isc#f2") != std::string::npos ? 3.14159265f : 0; // pennants only hang when the whole string is turned around, as in the game's own levels
  if (turn) for (size_t k = p.size(); k--;) p[k].at = p[0].at * 2 - p[k].at;
  Vec2 o = p[0].at; float total = 0; Value list = Value::array(), sample = f["PointsList"]["LocalPoints"][0];
  for (size_t k = 0; k < p.size(); k++) {
    Vec2 v = k + 1 < p.size() ? p[k + 1].at - p[k].at : Vec2{}; float n = v.length(); total += n;
    Value q = sample; q.at("POS") = pair(p[k].at - o); q.at("Scale") = 1; q.at("SwitchTexture") = 0; q.at("HoleMode") = p[k].edge; q.at("GameMaterial") = NOBODY;
    q.at("Vector") = pair(v); q.at("NormalizedVector") = pair(n ? v * (1 / n) : Vec2{}); q.at("Length") = n; list.items().push_back(std::move(q));
  }
  f.at("POS2D") = pair(o); f.at("ANGLE") = turn; f.at("SCALE") = pair({1, 1}); f.at("xFLIPPED") = 0;
  Value& l = f.at("PointsList"); l.at("LocalPoints") = std::move(list); l.at("Loop") = i.closed ? 1 : 0; l.at("Length") = total;
  forgetShape(f, o, turn, {1, 1});
  return true;
}
const Value* findFile(const Value& scene, const char* file) {
  for (auto& a : scene["ACTORS"].items()) { if (a["LUA"]["file"].str() == file) return &a; if (a["SCENE"].isObject()) if (auto* r = findFile(a["SCENE"], file)) return r; }
  return nullptr;
}
}

bool Cook::readPath(const std::string& text, std::vector<Vec2>& at, std::vector<Vec2>& way) {
  at.clear(); way.clear(); const char* p = text.c_str();
  while (*p) { float v[4]; for (int k = 0; k < 4; k++) { char* e; v[k] = strtof(p, &e); if (e == p || !(std::fabs(v[k]) < 10000) || *e != (k < 3 ? ',' : *e == ';' ? ';' : 0)) return false; p = *e ? e + 1 : e; } at.push_back({v[0], v[1]}); way.push_back({v[2], v[3]}); if (at.size() > PATH_MOST) return false; }
  return at.size() > 1;
}
void Cook::pathOf(const Value& thing, std::vector<Vec2>& at, std::vector<Vec2>& way) {
  const Value* part = component(const_cast<Value&>(thing), "760b164e"); if (!part) return; Vec2 o; for (auto& n : (*part)["branch"]["nodes"].items()) { o = o + Vec2{n["pos"][0].f(), n["pos"][1].f()}; at.push_back(o); way.push_back({n["tangent"][0].f(), n["tangent"][1].f()}); } // the game counts each from the one before
}
double Cook::most(double stock) { return std::min(1e6, std::max(1000., std::fabs(stock) * 100)); }
const Value* Cook::peek(const Value& thing, const std::string& where) {
  size_t p = where.find('/'); if (p == std::string::npos) return nullptr;
  const Value* at = p ? component(const_cast<Value&>(thing), where.substr(0, p).c_str()) : &thing;
  while (at && p != std::string::npos) {
    size_t e = where.find('/', p + 1); std::string key = where.substr(p + 1, e == std::string::npos ? e : e - p - 1); p = e;
    if (at->isArray()) { size_t n = strtoul(key.c_str(), nullptr, 10); at = n < at->size() ? &at->items()[n] : nullptr; } else at = at->find(key);
  }
  return at;
}
int Cook::idOf(const std::string& name) { return name.rfind("le_", 0) != 0 ? 0 : atoi(name.c_str() + 3); }

Value Cook::actor(const char* ref, const std::string& name, Vec2 at, float z) {
  const Value* e = strchr(ref, '#') ? catalog_.example(ref) : nullptr; Value a;
  if (e) a = *e; else if (const Value* s = catalog_.scene(ref)) { if (const Value* f = findFile(*s, LIGHT_FILE)) a = *f; }
  if (a.isNull()) return a;
  a.at("USERFRIENDLY") = name; a.at("POS2D") = pair(at); a.at("RELATIVEZ") = z; a.at("ANGLE") = 0; a.at("parentBind") = Value();
  return a;
}

void Cook::dress(Value& t, const Item& i) const {
  static constexpr const char* WHO[] = {"", "baby", "fool", "princess", "prince", "queen", "king"}; const Value* v = i.setting(LOOK); Value* c = v && v->isNumber() ? component(t, TEENSY) : nullptr; if (!c) return;
  const int n = v->i(); const std::string who = n >= 0 && n < 7 ? WHO[n] : WHO[0]; c->at("prisonerVisualType") = who.empty() ? 0 : n;
  auto swap = [&](Value& f, const std::string& after, const std::string& until, const std::string& by) { // only when the game has that file
    if (!f.isObject()) return; std::string s = f["file"].str(); size_t a = s.find(after); if (a == std::string::npos) return; a += after.size(); size_t b = s.find(until, a); if (b == std::string::npos) return;
    s = s.substr(0, a) + by + s.substr(b); if (catalog_.has(f["dir"].str() + s)) f.at("file") = s; };
  swap(c->at("path"), "teensy", ".act", who.empty() ? "" : "_" + who);
  if (Value* p = component(t, "62a12110")) if (const Value* bank = peek(t, "62a12110/subAnimInfo/animPackage/textureBank"); bank && bank->isArray()) { (void)p; for (auto& b : const_cast<Value*>(bank)->items()) { swap(b.at("patchBank"), "teensy_pack_prisoner", "_", who); for (const char* k : {"diffuse", "back_light"}) swap(b.at("textureSet").at(k), "teensy_pack_prisoner", "_", who); } }
}

std::string Cook::leadsTo(const Item& i) {
  const Value* v = i.ground ? nullptr : i.setting(PAINTING); if (!v) return {}; const std::string& id = v->str(); return id.size() <= 40 && std::all_of(id.begin(), id.end(), ofId) ? id : "";
}
/** Puts the picture of the level it leads to on a painting. The stock one names a texture of its own level, which all paintings of this kind do. */
void Cook::repaint(Value& t, const Item& i) const {
  const std::string file = painted(i); if (file.empty()) return; const Value ours = Value::object({{"dir", "world/leveleditor/"}, {"file", file}}), none = Value::object({{"dir", ""}, {"file", ""}}); int n = 0;
  auto texture = [](const Value& v) { return v.isObject() && v["file"].str().ends_with(".tga"); }; auto level = [&](const Value& v) { return texture(v) && v["dir"].str().find("/painting_levels/textures/") != std::string::npos; }; auto any = [&](const Value& v) { return texture(v) && v["dir"].str().find("/frames/") == std::string::npos; };
  std::function<void(Value&, const std::function<bool(const Value&)>&)> walk = [&](Value& v, const std::function<bool(const Value&)>& is) {
    if (v.isArray()) { for (auto& x : v.items()) walk(x, is); return; } if (!v.isObject()) return;
    for (auto& [k, x] : std::vector<Value::Member>(v.members())) if (is(x)) { const bool glow = k.rfind("back_light", 0) == 0; Value to = glow ? none : ours; if (x.find("flags")) to.at("flags") = x["flags"]; v.at(k) = to; n += !glow; } else walk(v.at(k), is); };
  walk(t.at("COMPONENTS"), level); if (!n) walk(t.at("COMPONENTS"), any); repainted = n;
}

/** In the editor everything stands there, also what waits for a trigger or arrives later. */
void appear(Value& t) {
  for (const char* part : {"8ddacc87", "42014318", "aeae137a", "b5aa3b09"}) { const std::string p = part; put(t, p + "/useTrigger", Value(false)); put(t, p + "/useTrigger", Value(0)); put(t, p + "/appearType", Value(3)); }
  put(t, "760b164e/branch/components/0/startCursor", Value(1.f)); put(t, "760b164e/branch/components/0/startCursor", Value(1));
}

/** The size of a block to dig through, in whole metres. */
Vec2 Cook::digs(const Item& i) { return {std::clamp(std::round(std::fabs(i.scale.x)), 1.f, 60.f), std::clamp(std::round(std::fabs(i.scale.y)), 1.f, 60.f)}; }
Value Cook::thing(const Item& i) {
  const Value* e = catalog_.example(i.ref); if (!e || (*e)["SCENE"].isObject()) return {}; // a whole scene is no thing: thousands of them would fill the memory
  Value t = *e; t.at("USERFRIENDLY") = liveName(i.id); t.at("RELATIVEZ") = i.z; if (t.find("parentBind")) t.at("parentBind") = Value();
  if (i.ground) { if (!isFrieze(i.ref) || !setOutline(t, i)) return {}; }
  else {
    t.at("POS2D") = pair(i.pos); t.at("ANGLE") = i.angle; t.at("SCALE") = pair(i.scale); t.at("xFLIPPED") = i.flip ? 1 : 0;
    if (isFrieze(i.ref)) forgetShape(t, i.pos, i.angle, i.scale);
  }
  if (Value* l = isFrieze(i.ref) ? nullptr : component(t, LINKS)) l->at("Children") = Value::array();
  if (Value* c = isFrieze(i.ref) ? nullptr : component(t, "b171c5e5")) if (const Entry* q = catalog_.find(i.ref); q && q->noise()) { // a sound zone: full inside its box, silent five metres away from it
    Vec2 h = Vec2{std::fabs(i.scale.x), std::fabs(i.scale.y)} * .5f, o = h + Vec2{5, 5}; c->at("innerBox").at("MIN") = pair(h * -1); c->at("innerBox").at("MAX") = pair(h); c->at("outerBox").at("MIN") = pair(o * -1); c->at("outerBox").at("MAX") = pair(o); t.at("SCALE") = pair({1, 1}); t.at("ANGLE") = 0; t.at("xFLIPPED") = 0;
  }
  if (Value* c = isFrieze(i.ref) ? nullptr : component(t, "6c8dd66e")) { // a camera zone: a plain box that leaves the view free unless told otherwise
    if (c->find("localAABB")) { c->at("localAABB").at("MIN") = pair({-.5f, -.5f}); c->at("localAABB").at("MAX") = pair({.5f, .5f}); }
    for (const char* side : {"Left", "Right", "Top", "Bottom"}) put(t, std::string("6c8dd66e/CM/constraint") + side + "IsActive", Value(false));
  }
  if (!isFrieze(i.ref)) dress(t, i);
  if (const Entry* q = i.ground ? nullptr : catalog_.find(i.ref); q && q->painting()) repaint(t, i);
  if (!isFrieze(i.ref)) for (const char* c : {"62a12110", "966b519d"}) if (const Value* a = peek(t, std::string(c) + "/PrimitiveParameters/colorFactor/3"); a && a->f() == 0) put(t, std::string(c) + "/PrimitiveParameters/colorFactor/3", Value(1.f)); // hidden until a scene of its level begins
  change(t, i, catalog_);
  // The game counts a wagon's way from the start of a long rail. One placed here has no anchor of its own and counts from its place.
  if (const Value* q = i.setting("fff2ff90/anchorData/pivotPos/0"); q && q->f() == 0) if (Value* c = component(t, "fff2ff90")) { constexpr float RAIL = 20.1297455f; Value& m = c->at("move"); for (const char* k : {"initPos", "minPosLimit", "maxPosLimit"}) m.at(k) = m[k].f() + RAIL; m.at("totalLength") = std::max(m["totalLength"].f(), m["maxPosLimit"].f()); c->at("anchorData").at("pivotPos").items()[0] = -RAIL; }
  if (const Entry* q = i.ground ? nullptr : catalog_.find(i.ref); q && q->dig()) if (Value* c = component(t, "c4bd15d")) { // made of cells, counted from its lower left corner
    float cell = std::max(.05f, (*c)["Grid_Unity"].f()); Vec2 n = digs(i); c->at("Grid_Width") = int(n.x); c->at("Grid_Heigth") = int(n.y); c->at("BoxCountX") = int(std::round(n.x / cell)); c->at("BoxCountY") = int(std::round(n.y / cell));
    t.at("POS2D") = pair(i.pos - n * .5f); t.at("ANGLE") = 0; t.at("SCALE") = pair({1, 1}); t.at("xFLIPPED") = 0;
  }
  std::vector<Vec2> at, way; Value* bent = isFrieze(i.ref) ? nullptr : component(t, "760b164e");
  if (const Value* p = i.setting(PATH); p && bent && readPath(p->str(), at, way)) if (auto& nodes = bent->at("branch").at("nodes").items(); !nodes.empty()) {
    nodes.resize(at.size(), Value(nodes.back())); Vec2 o; for (size_t k = 0; k < at.size(); k++) { nodes[k].at("pos") = triple(at[k] - o); nodes[k].at("tangent") = pair(way[k]); o = at[k]; }
  }
  if (bent && (i.setting(PATH) || rooted(i))) for (auto& n : bent->at("branch").at("nodes").items()) n.at("tween") = Value(); // a few stock ones sway; the shape someone drew stays put
  return t;
}

/** A movement that plays once can be set off again and would go on from there. Resting this long after it keeps it from hearing that. */
constexpr float FOR_GOOD = 100000;
/** The invisible thing that carries `i` along its path. */
Value Cook::mover(const Item& i) {
  Value m = actor(MOVER, liveName(i.id) + "m", i.centre(), i.z); Value* c = m.isNull() ? nullptr : component(m, MOTION); if (!c) return {};
  if (i.motion.kind == Motion::Steps || (i.motion.kind == Motion::Line && i.motion.waits && signalled_.count(i.id))) return steps(i, std::move(m));
  const Motion& q = i.motion; Value& t = c->at("instanceTemplate"); Value set = t["instructionSets"][0], step = set["instructions"][0], names = c->at("instructionSets")[0], name = names["instructions"][0];
  auto shape = [&](float seconds, float ease, float angle) { step.at("duration") = seconds; step.at("startDuration") = ease; step.at("endDuration") = ease; step.at("angle") = angle; };
  std::vector<Value> steps;
  if (q.kind == Motion::Line) {
    shape(q.seconds, std::min(.6f, q.seconds * .25f), 0); step.at("movement") = triple(q.to); steps.push_back(step);
    if (!q.waits) { step.at("movement") = triple(q.to * -1); steps.push_back(step); }
  } else if (q.kind == Motion::Circle) {
    shape(q.seconds, 0, 0); step.at("$class") = "63707ac1"; step.erase("movement"); step.at("pivot") = triple(q.to); step.at("cycleCount") = 1; name.at("$class") = "2519e5b8"; steps.push_back(step);
  } else { shape(q.seconds, 0, i.flip ? -6.2831853f : 6.2831853f); step.at("movement") = triple({}); steps.push_back(step); }
  names.at("instructions") = Value::array(std::vector<Value>(steps.size(), name)); set.at("instructions") = Value::array(std::move(steps));
  set.at("iterationCount") = q.waits && q.kind == Motion::Line ? 1 : 0; set.at("triggable") = q.waits ? 1 : 0;
  t.at("instructionSets") = Value::array({set}); t.at("sync") = q.waits ? 0 : 1; t.at("metronome") = 2; // the clock of the run, see bridge.cpp
  c->at("instructionSets") = Value::array({names}); c->at("autoStart") = q.waits ? 0 : 1; c->at("syncOffset") = q.offset;
  return m;
}

/** The same for a movement made of steps. */
Value Cook::steps(const Item& i, Value m) {
  Value* c = component(m, MOTION); const Motion& q = i.motion; Value& t = c->at("instanceTemplate"); Value set = t["instructionSets"][0], names = c->at("instructionSets")[0]; const Value step = set["instructions"][0], name = names["instructions"][0]; std::vector<Value> go, called;
  auto plain = [&](const char* kind, float seconds) { return Value::object({{"$class", kind}, {"duration", seconds}, {"name", step["name"]}}); };
  auto add = [&](Value v, const char* as) { Value n = name; n.at("$class") = as; go.push_back(std::move(v)); called.push_back(std::move(n)); };
  for (auto& l : q.round()) {
    const Stride& s = l.s;
    if (s.kind == Stride::Wait) add(plain("44e6779d", s.seconds), "b5e28870");
    else if (s.kind == Stride::Jump) { Value v = plain("647a2951", 0); v.at("position") = triple(l.b.at); v.at("resetAngle") = l.b.turn == 0 && l.a.turn != 0 ? 1 : 0; add(std::move(v), "e51c181"); if (const float more = l.b.size - l.a.size; more != 0) { v = step; for (const char* k : {"duration", "startDuration", "endDuration", "angle"}) v.at(k) = 0; v.at("movement") = triple({}); v.at("scaleMultiplier") = pair({more, more}); add(std::move(v), "c32163ac"); } }
    else if (s.kind == Stride::Signal) { Value v = plain("a6179c86", 0); v.at("event") = Value::object({{"$class", "500d33ce"}, {"sender", 0}, {"activated", 1}, {"activator", 0}}); v.at("triggerSelf") = 0; v.at("triggerChildren") = 1; v.at("triggerBoundChildren") = 0; v.at("triggerGameManager") = 0; v.at("triggerBroadcast") = 0; add(std::move(v), "681f310b"); }
    else {
      Value v = step; v.at("duration") = s.seconds; v.at("startDuration") = s.in * s.seconds / 2; v.at("endDuration") = s.out * s.seconds / 2; v.at("angle") = 0;
      if (s.kind == Stride::Circle) { v.at("$class") = "63707ac1"; v.erase("movement"); v.at("pivot") = triple(s.to - l.a.at); v.at("cycleCount") = s.turn / 360; add(std::move(v), "2519e5b8"); }
      else { v.at("angle") = (l.b.turn - l.a.turn) / 360 * 6.2831853f; v.at("movement") = triple(l.b.at - l.a.at); if (const float more = l.b.size - l.a.size; more != 0) v.at("scaleMultiplier") = pair({more, more}); /* it is added, whatever the name says */ add(std::move(v), "c32163ac"); }
    }
  }
  if (q.waits && !q.loops()) add(plain("44e6779d", FOR_GOOD), "b5e28870");
  set.at("instructions") = Value::array(std::move(go)); names.at("instructions") = Value::array(std::move(called)); set.at("iterationCount") = q.loops() ? 0 : 1; set.at("triggable") = q.waits ? 1 : 0;
  t.at("instructionSets") = Value::array({set}); t.at("sync") = q.waits ? 0 : 1; t.at("metronome") = 2;
  c->at("instructionSets") = Value::array({names}); c->at("autoStart") = q.waits ? 0 : 1; c->at("syncOffset") = q.waits ? 0 : q.offset;
  return m;
}

static bool fades(const std::string& file) { return file.find("/trigger_fade_in_out.tpl") != std::string::npos || file.find("/trigger_fade_out.tpl") != std::string::npos; }
float Cook::wakes(const std::string& file) {
  static constexpr struct { const char* file; float reach; } WAKES[] = {
    {"/fallingcloud_block", 0}, {"/breakableground_", 0}, {"/platform_halflemon", 0}, {"/platformbean_x1.tpl", 0}, {"/rocketplatformhoriz.tpl", 0}, {"/peppermillblack_horizontal.tpl", 0}, {"/davinciplatform.tpl", 0},
    {"/djembeplatform.tpl", 9}, {"/components/chest.tpl", 9}, {"/bulb_platform_leaves.tpl", 6}, {"/switchplatformwood.tpl", 9}, {"/switchplatformspikes.tpl", 6}, {"/friendlyroot_babel.tpl", 9}, {"/firepatch.tpl", 20}, {"/flamespawner.tpl", 14}, {"/lavaroot.tpl", 12}, {"/fireball_launcher.tpl", 14}, {"/launcher_flyingsword.tpl", 14}, {"/bullet_launcher_", 14},
    {"/toad_parachute_launcher", 14}, {"/ghost_launcher", 14}, {"/lightning_triggerable.tpl", 5}, {"/flyingbomb_pirateship.tpl", 14}, {"/tweening/buzzsaw/", 14}, {"/spikymoray_", 14}, {"/oceanspider_", 12}, {"/robot_patrol.tpl", 14}, {"/fx_fireworks_01.tpl", 9}, {"/batdrclifeelement", 9}, {"/trigger_fade_in_out.tpl", 3}, {"/trigger_fade_out.tpl", 3}};
  for (auto& w : WAKES) if (file.find(w.file) != std::string::npos) return w.reach;
  return -1;
}
std::vector<int> Cook::foes(const Item& by, const Level& l) const {
  std::vector<int> all; for (auto& i : l.items) if (!i.ground && std::fabs(i.pos.x - by.pos.x) <= std::fabs(by.scale.x) / 2 && std::fabs(i.pos.y - by.pos.y) <= std::fabs(by.scale.y) / 2) if (const Entry* e = catalog_.find(i.ref); e && (e->group == "Enemies" || e->file.find("/enemy/") != std::string::npos)) if (const Value* v = catalog_.example(i.ref); v && peek(*v, std::string(LINKS) + "/Children")) all.push_back(i.id);
  return all;
}
void Cook::outline(const Item& i, std::vector<Vec2>& at, std::vector<Vec2>& local, float& sign) {
  const Value t = thing(i); if (t.isNull()) return; sign = t["ANGLE"].f() != 0 ? -1.f : 1.f; const Vec2 o{t["POS2D"][0].f(), t["POS2D"][1].f()}; for (auto& p : t["PointsList"]["LocalPoints"].items()) { const Vec2 v{p["POS"][0].f(), p["POS"][1].f()}; local.push_back(v); at.push_back(o + v * sign); }
}
int Cook::stays(const Item& i) {
  static const std::set<std::string> STAY{"Rat", "Carnivorous plant", "Circling janod", "Fakir with long beard", "Fakir with plate", "Floating shell", "Flying cage", "Folding umbrella", "Fork trap", "Giant moray", "Jellyfish", "Knife trap", "Lum cage", "Moving saw", "Moving spikes", "Press", "Rising platform", "Robot fish", "Shooting red fish", "Sliding platform", "Wagon", "Souffle", "Spiky chick", "Spiky chick, circling", "Spiky chick, sideways", "Spiky chick, up and down", "Spiky fish", "Spiky shell", "Swinging pan", "Swinging spiked gear", "Treasure chest", "Turning pepper mill", "Yellow flower platform"}; // found by changing every main object while editing and comparing it with the same level opened afresh
  const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); if (!e || e->kind != Entry::Object) return 0; return STAY.count(e->name) ? 2 : e->tested() && !e->painting() ? 0 : 1;
}
bool Cook::wakeArea(const Item& i, Vec2& at, Vec2& size, const Level* in) {
  const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); float reach = e ? wakes(e->file) : -1; if (reach < 0) return false;
  if (in && fades(e->file) && !i.links.empty()) { // the place behind what it hides
    Vec2 lo{1e9f, 1e9f}, hi{-1e9f, -1e9f}; auto take = [&](Vec2 p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)}; };
    for (int id : i.links) if (const Item* o = in->find(id)) { if (o->ground) for (auto& p : o->points) take(p.at); else { const Entry* k = catalog_.find(o->ref); Vec2 a = k && k->sized ? k->lo : Vec2{-1, -1}, b = k && k->sized ? k->hi : Vec2{1, 1}; for (Vec2 c : {a, b, Vec2{a.x, b.y}, Vec2{b.x, a.y}}) take(o->pos + Vec2{c.x * o->scale.x * (o->flip ? -1.f : 1.f), c.y * o->scale.y}.turned(o->angle)); } }
    if (lo.x <= hi.x) { at = (lo + hi) * .5f; size = {std::max(1.f, hi.x - lo.x - .8f), std::max(1.f, hi.y - lo.y - .8f)}; return true; }
  }
  Vec2 k{std::fabs(i.scale.x), std::fabs(i.scale.y)}, lo = e->sized ? e->lo : Vec2{-1, -1}, hi = e->sized ? e->hi : Vec2{1, 1}, c = (lo + hi) * .5f; if (i.flip) c.x = -c.x; c = Vec2{c.x * k.x, c.y * k.y};
  size = {(hi.x - lo.x) * k.x, (hi.y - lo.y) * k.y}; if (reach > 0) size = {reach * 2, reach * 2}; else { c.y = hi.y * k.y + .5f; size = {size.x * .95f, 1.4f}; } // only its top
  at = i.pos + c.turned(i.angle); return true;
}
const char* Cook::alone(const std::string& file) {
  static constexpr struct { const char *file, *text; } SAY[] = {{"/prisonercage", "A teensy sits in it"}, {"/flyingprisonercage", "A teensy sits in it"}, {"/post.tpl", "A teensy is tied to it"}, {"/teensyrocket.tpl", "A teensy is tied to it"}, {"/bulbalums_bubbleprize.tpl", "It gives three lums. Link bubbles to choose"},
    {"/bulb_platform_leaves.tpl", "It opens two flowers. Link others to choose"}, {"/waterhand_bulb.tpl", "Three hands reach out of it"}, {"/spikyfood_waterolive.tpl", "It floats up in water"}, {"/babypiranha.tpl", "They swim in water, under the players"}, {"/pageportal", "!Link it to another portal (L)"}, {"/trigger_fade_in_out.tpl", "!Link it to walls or scenery it should hide (L)"}, {"/trigger_fade_out.tpl", "!Link it to walls or scenery it should hide (L)"}, {"/forcefield", "!Link it to the enemies that keep it up (L)"}};
  for (auto& w : SAY) if (file.find(w.file) != std::string::npos) return w.text;
  return nullptr;
}

namespace {
// What Murphy does to a thing when a player calls him: 0 = holds and drags, 1 = hits, 3 = tickles, 4 = turns.
struct Touch { const char* file; int action; enum { Slide, Cut, Slash, Swing, Poke, Eat, Turn } how; float seconds; };
constexpr Touch TOUCHES[] = {{"/slidingplatform", 0, Touch::Slide, .5f}, {"/bellows.tpl", 0, Touch::Slide, .5f}, {"/wagon_horizontal.tpl", 0, Touch::Slide, .8f}, {"/gyrocontroller.tpl", 4, Touch::Turn, 1}, {"/souffle.tpl", 0, Touch::Slide, .5f}, {"/doublechainplatform.tpl", 0, Touch::Swing, .8f},
  {"/splitrope_drc_cut", 0, Touch::Cut, .2f}, {"/cutplant_", 0, Touch::Slash, .2f}, {"/windmonster.tpl", 3, Touch::Poke, 1}, {"/franckyweapon.tpl", 0, Touch::Poke, .2f}, {"/groundmovingeye.tpl", 0, Touch::Poke, .2f}, {"/components/digregion", 0, Touch::Eat, .5f}};
const Touch* touchOf(const std::string& file) { for (auto& t : TOUCHES) if (file.find(t.file) != std::string::npos) return &t; return nullptr; }
}
bool Cook::forMurphy(const std::string& file) { return touchOf(file); }
bool Cook::wheel(const std::string& file) { return file.ends_with("/gyrocontroller.tpl"); }
bool Cook::critter(const Value& example) { const Value* all = example.find("COMPONENTS"); return all && std::any_of(all->items().begin(), all->items().end(), [](const Value& c) { return c["$class"].str() == "68da00b7"; }); }

/** The invisible point a rope that is linked to nothing is tied to; null for other things. */
Value Cook::ropePoint(Value& t, const Item& i, const std::string& name) {
  const Entry* e = catalog_.find(i.ref); Value* c = component(t, LINKS); if (!e || !c || !rope(e->file)) return {};
  if (point_.empty()) for (auto& p : catalog_.entries()) if (p.file.ends_with("logicactor/bouncetarget.tpl")) { point_ = p.ref; break; }
  Vec2 p = ropeEnd(i, e->file); Value end = actor(point_.c_str(), name, i.pos + Vec2{p.x * i.scale.x * (i.flip ? -1.f : 1.f), p.y * i.scale.y}.turned(i.angle), i.z); if (end.isNull()) return end;
  c->at("Children") = Value::array({Value::object({{"Path", path(name)}, {"TagValues", Value::array({Value::object({{"Tag", 1877961231u}, {"Value", ""}})})}})}); return end;
}

bool Cook::level(const Level& l, bool play, const Vec2* from, Bytes& out, const std::string& mood) {
  signalled_.clear(); for (auto& i : l.items) if (i.motion.signals()) signalled_.insert(i.links.begin(), i.links.end());
  Value s = emptyScene(); auto &actors = s.at("ACTORS").items(), &friezes = s.at("FRISE").items(); missing_.clear(); songs_.clear();
  const Entry* startEntry = catalog_.named("Start"); bool started = false;
  // What a wheel turns hangs on an unseen middle of its own, and the wheel turns that. Things in one group turn as one.
  struct Turned { std::string by; Vec2 seat; }; std::map<int, Turned> turned; std::vector<Value> middles; std::map<std::string, size_t> middle; std::map<int, std::vector<std::string>> turns;
  auto hang = [&](int id, float angle) { const Turned& q = turned.at(id); return Value::object({{"parentPath", path(q.by)}, {"offsetPos", triple(q.seat)}, {"offsetAngle", angle}, {"type", 0}, {"typeData", 0}, {"useParentFlip", 1}, {"useParentScale", 0}, {"useParentAlpha", 0}, {"useRelativeZ", 0}, {"removeWithParent", 0}}); };
  if (play) for (const Item& w : l.items) if (const Entry* e = w.ground ? nullptr : catalog_.find(w.ref); e && Cook::wheel(e->file)) for (int id : w.links) {
    const Item* to = l.find(id); if (!to || turned.count(id)) continue; std::vector<const Item*> all; for (auto& o : l.items) if (const Entry* k = catalog_.find(o.ref); (o.id == id || (to->group && o.group == to->group)) && !turned.count(o.id) && !(k && Cook::wheel(k->file))) all.push_back(&o);
    if (all.empty()) continue; Vec2 lo{1e9f, 1e9f}, hi{-1e9f, -1e9f}; auto take = [&](Vec2 p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)}; }; for (auto* o : all) { if (o->points.empty()) take(o->pos); for (auto& p : o->points) take(p.at); }
    const Vec2 at = all.size() == 1 ? all[0]->centre() : (lo + hi) * .5f; const std::string name = liveName(w.id) + "w" + std::to_string(middles.size()); Value v = actor(GROUP, name, at); if (v.isNull()) continue; v.at("SCENE") = emptyScene();
    middle[name] = middles.size(); middles.push_back(std::move(v)); turns[w.id].push_back(name); for (auto* o : all) turned[o->id] = {name, (o->ground ? at : o->pos) - at};
  }
  // What someone attached to another thing hangs on that thing itself. Ground is no actor: it hangs on the small scene that carries it, and stays put without one.
  struct Held { std::string by; Vec2 at; float lean = 0; bool ends = false; Vec2 size{1, 1}; Vec2 seat(Vec2 v) const { v = v.turned(-lean); return {v.x / size.x, v.y / size.y}; } };
  std::function<std::optional<Held>(const Item&)> held = [&](const Item& i) -> std::optional<Held> {
    const Item* p = play && i.parent && !turned.count(i.id) && !(startEntry && i.ref == startEntry->ref) ? l.find(i.parent) : nullptr; if (!p) return {};
    if (isFrieze(p->ref)) {
      if (auto q = turned.find(p->id); q != turned.end()) { const Value& m = middles[middle[q->second.by]]["POS2D"]; return Held{q->second.by, {m[0].f(), m[1].f()}, 0, i.leaves}; }
      if (!p->motion.kind && !held(*p)) return {}; return Held{liveName(p->id) + "g", p->centre(), 0, i.leaves};
    }
    const Value t = thing(*p); if (t.isNull()) return {}; return Held{liveName(p->id), {t["POS2D"][0].f(), t["POS2D"][1].f()}, t["ANGLE"].f(), i.leaves, {std::max(.01f, std::fabs(t["SCALE"][0].f())), std::max(.01f, std::fabs(t["SCALE"][1].f()))}}; /* the game stretches the way to it by its size */
  };
  auto bindTo = [&](const Held& h, Vec2 at, float angle) { return Value::object({{"parentPath", path(h.by)}, {"offsetPos", triple(h.seat(at - h.at))}, {"offsetAngle", angle - h.lean}, {"type", 0}, {"typeData", 0}, {"useParentFlip", 0}, {"useParentScale", 0}, {"useParentAlpha", 0}, {"useRelativeZ", 0}, {"removeWithParent", h.ends ? 1 : 0} /* see also Stage::untie */}); };
  auto linkTo = [&](Value& t, const Item& i) {
    Value* c = component(t, LINKS); if (!c) return;
    if (!play) { if (Value end = ropePoint(t, i, "ropeend_" + std::to_string(i.id)); !end.isNull()) actors.push_back(std::move(end)); return; }
    auto& kids = c->at("Children").items();
    auto add = [&](const std::string& n) { kids.push_back(Value::object({{"Path", path(n)}, {"TagValues", Value::array()}})); };
    if (auto w = turns.find(i.id); w != turns.end()) for (auto& n : w->second) kids.push_back(Value::object({{"Path", path(n)}, {"TagValues", Value::array({Value::object({{"Tag", 4232938102u}, {"Value", ""}})})}}));
    if (const Entry* e = catalog_.find(i.ref); e && Cook::wheel(e->file)) return;
    if (const Entry* e = catalog_.find(i.ref); e && rope(e->file)) { // tied to the first thing it's linked to
      auto tie = [&](const std::string& n, bool cage) {
        Value tags = cage ? Value::array({Value::object({{"Tag", 2269038713u}, {"Value", ""}}), Value::object({{"Tag", 2966297576u}, {"Value", "B_Cag_Hook01"}})}) : Value::array({Value::object({{"Tag", 1877961231u}, {"Value", ""}})});
        kids.push_back(Value::object({{"Path", path(n)}, {"TagValues", std::move(tags)}}));
      };
      for (int id : i.links) if (const Item* to = l.find(id); to && !to->ground) { const Entry* k = catalog_.find(to->ref); return tie(liveName(id), k && k->file.find("/prisonercage_up.tpl") != std::string::npos); }
      if (Value end = ropePoint(t, i, liveName(i.id) + "r"); !end.isNull()) {
        if (turned.count(i.id)) { end.at("parentBind") = hang(i.id, 0); end.at("parentBind").at("offsetPos") = triple(turned[i.id].seat + (Vec2{end["POS2D"][0].f(), end["POS2D"][1].f()} - i.pos)); }
        else if (i.motion.kind) end.at("parentBind") = Value::object({{"parentPath", path(liveName(i.id) + "m")}, {"offsetPos", triple(Vec2{end["POS2D"][0].f(), end["POS2D"][1].f()} - i.pos)}, {"offsetAngle", 0}, {"type", 0}, {"typeData", 0}, {"useParentFlip", 1}, {"useParentScale", 0}, {"useParentAlpha", 0}, {"useRelativeZ", 0}, {"removeWithParent", 0}});
        else if (auto h = held(i)) end.at("parentBind") = bindTo(*h, {end["POS2D"][0].f(), end["POS2D"][1].f()}, 0);
        actors.push_back(std::move(end));
      }
      return;
    }
    const Entry* by = catalog_.find(i.ref); const bool halts = by && (by->file.find("/relay_pause.tpl") != std::string::npos || by->file.find("/relay_unpause.tpl") != std::string::npos); // what moves all the time can only be stopped and let go
    for (int id : i.links) if (const Item* to = l.find(id)) { if (to->motion.kind && !turned.count(id) && (to->motion.waits || halts)) { add(liveName(id) + "m"); if (to->motion.shapes()) add(liveName(id) + "c"); } if (!to->ground) add(liveName(id)); }
  };
  // Prize bubbles stay hidden until something hands them out: a bulb, a bush, or a trigger made for them. The usual trigger can't.
  auto file = [&](const Item& i) { const Entry* e = catalog_.find(i.ref); return e ? e->file : std::string(); };
  auto has = [](const std::string& s, const char* part) { return s.find(part) != std::string::npos; };
  auto bubble = [&](const Item& i) { return has(file(i), "/bubbleprize_"); };
  auto hand = [&](const Item& by, Vec2 size, float angle, const std::vector<int>& to) {
    Value t = actor(PRIZE, liveName(by.id) + "p", by.centre(), by.z); if (t.isNull()) return;
    t.at("SCALE") = pair(size); t.at("ANGLE") = angle; t.at("xFLIPPED") = 0; if (Value* c = component(t, "5e302a40")) c->at("mode") = 4; // also for a player who is inside from the start
    if (Value* c = component(t, LINKS)) c->at("Children").items().clear(); Item link; link.links = to; linkTo(t, link); actors.push_back(std::move(t));
  };
  // Some also come in a kind that is there from the start and stays in place.
  auto still = [&](const Item& i) { std::string f = file(i); if (has(f, "_fixed.tpl")) return i.ref; size_t dot = f.rfind(".tpl"); if (dot != std::string::npos) f.insert(dot, "_fixed"); for (auto& e : catalog_.entries()) if (e.file == f) return e.ref; return std::string(); };
  std::map<int, std::string> stay;
  if (play) {
    std::vector<int> handed;
    for (const Item& i : l.items) {
      std::vector<int> to; for (int id : i.links) if (const Item* b = l.find(id); b && bubble(*b)) to.push_back(id);
      if (to.empty()) continue; std::string f = file(i); bool box = has(f, "/trigger_box"), prize = has(f, "bubbleprize");
      if (box && !prize) hand(i, i.scale, i.angle, to);
      if (box || prize || has(f, "bulbalum") || has(f, "bubblebush") || has(f, "spirograph")) handed.insert(handed.end(), to.begin(), to.end());
    }
    for (const Item& i : l.items) if (bubble(i) && std::find(handed.begin(), handed.end(), i.id) == handed.end()) { if (std::string s = still(i); !s.empty()) stay[i.id] = s; else hand(i, {3, 3}, 0, {i.id}); } // on its own: there from the start, or when a player comes close
  }
  // Some things do nothing alone. Without a link to such a companion they get one, where the stock levels put theirs.
  static constexpr struct { const char *file, *kid, *any; Vec2 at; float z, scale; } COMPANIONS[] = {
    {"/prisonercage.tpl", "/teensy.tpl", "/teensy.tpl", {-.5f, -.1f}, .005f, .9f}, {"/prisonercage_up.tpl", "/teensy.tpl", "/teensy.tpl", {-.5f, -.1f}, .005f, .9f}, {"/flyingprisonercage.tpl", "/teensy.tpl", "/teensy.tpl", {-.4f, .5f}, .005f, .9f},
    {"/post.tpl", "/teensy.tpl", "/teensy.tpl", {0, 1.4f}, .01f, .9f}, {"/teensyrocket.tpl", "/teensy.tpl", "/teensy.tpl", {-.9f, 1.5f}, .05f, .9f},
    {"/bulbalums_bubbleprize.tpl", "/bubbleprize_lum.tpl", "/bubbleprize_", {-1.6f, 1.5f}, .01f, 1}, {"/bulbalums_bubbleprize.tpl", "/bubbleprize_lum.tpl", "/bubbleprize_", {0, 2.2f}, .01f, 1}, {"/bulbalums_bubbleprize.tpl", "/bubbleprize_lum.tpl", "/bubbleprize_", {1.6f, 1.5f}, .01f, 1},
    {"/bulb_platform_leaves.tpl", "/djembeplatform.tpl", "", {-2, 1.5f}, 0, 1}, {"/bulb_platform_leaves.tpl", "/djembeplatform.tpl", "", {2, 1.5f}, 0, 1},
    {"/waterhand_bulb.tpl", "/waterhand_hand.tpl", "/waterhand_hand.tpl", {-2.5f, 1.8f}, 0, 1}, {"/waterhand_bulb.tpl", "/waterhand_hand.tpl", "/waterhand_hand.tpl", {0, 3}, 0, 1}, {"/waterhand_bulb.tpl", "/waterhand_hand.tpl", "/waterhand_hand.tpl", {2.5f, 1.8f}, 0, 1},
    {"/chest.tpl", "/chesttrajectorynode.tpl", "/chesttrajectorynode", {0, 0}, 0, 1}};
  auto refOf = [&](const char* end) { const Entry* found = nullptr; for (auto& e : catalog_.entries()) if (has(e.file, end) && (!found || e.tested())) found = &e; return found ? found->ref : std::string(); };
  Vec2 seat; Held on; // of the thing at hand, from what it hangs on
  auto sat = [&](Vec2 by) { return triple(seat + on.seat(by)); };
  auto companions = [&](const Item& i, Value& t, const Value& bind) {
    std::string f = file(i); int n = 0;
    for (auto& p : COMPANIONS) {
      if (!has(f, p.file)) continue; Value* c = component(t, LINKS); if (!c) return;
      if (std::any_of(i.links.begin(), i.links.end(), [&](int id) { const Item* k = l.find(id); return k && !k->ground && has(file(*k), p.any); })) continue;
      Vec2 by = Vec2{p.at.x * i.scale.x * (i.flip ? -1.f : 1.f), p.at.y * i.scale.y}.turned(i.angle); std::string name = liveName(i.id) + "t" + (n ? std::to_string(n) : ""); n++;
      Value k = actor(refOf(p.kid).c_str(), name, i.pos + by, i.z + p.z); if (k.isNull()) continue;
      bool same = p.scale < 1; k.at("SCALE") = pair(same ? i.scale * p.scale : Vec2{1, 1}); k.at("ANGLE") = same ? i.angle : 0.f; k.at("xFLIPPED") = same && i.flip ? 1 : 0; dress(k, i); if (Value* q = component(k, LINKS)) q->at("Children").items().clear();
      if (!bind.isNull()) { Value b = bind; b.at("offsetPos") = sat(by); k.at("parentBind") = std::move(b); }
      component(t, LINKS)->at("Children").items().push_back(Value::object({{"Path", path(name)}, {"TagValues", Value::array()}})); actors.push_back(std::move(k));
    }
  };
  // An enemy that jumps in waits behind the players, or in front with such a depth, and needs a point to land on.
  auto arrives = [&](const Item& i, Value& t) {
    for (const char* part : {"8ddacc87", "42014318", "aeae137a", "b5aa3b09"}) if (Value* c = component(t, part)) {
      const int how = (*c)["appearType"].i(); Value* k = component(t, LINKS); if ((how != 2 && how != 4) || !k || !t["parentBind"].isNull()) return;
      Value to = actor(refOf("logicactor/bouncetarget.tpl").c_str(), liveName(i.id) + "j", i.pos); if (to.isNull()) return;
      k->at("Children").items().push_back(Value::object({{"Path", path(liveName(i.id) + "j")}, {"TagValues", Value::array({Value::object({{"Tag", 1975175726u}, {"Value", ""}})})}})); t.at("RELATIVEZ") = std::fabs(i.z) > 1 ? i.z : -9.f; actors.push_back(std::move(to)); return;
    }
  };
  // Fires and fades listen only to triggers that open and close, everything else only to the others.
  auto opens = [&](const std::string& f) { return has(f, "/firepatch.tpl") || fades(f); };
  const Entry* once = catalog_.named("Trigger, once"); std::set<int> set; for (auto& i : l.items) for (int id : i.links) set.insert(id);
  // Things that wait for something to set them off get a hidden trigger when nothing is linked to them.
  auto wake = [&](const Item& i, const Value& bind) {
    Vec2 at, size; if (!once || set.count(i.id) || !wakeArea(i, at, size, &l)) return;
    Value t = actor(has(file(i), "/trigger_fade_in_out.tpl") ? refOf("/trigger_box_openclose.tpl").c_str() : opens(file(i)) ? refOf("/trigger_box_openonce.tpl").c_str() : once->ref.c_str(), liveName(i.id) + "q", at, i.z); if (t.isNull()) return;
    t.at("SCALE") = pair(size); if (fades(file(i))) if (Value* c = component(t, "5e302a40")) c->at("mode") = 4; t.at("ANGLE") = wakes(file(i)) > 0 ? 0.f : i.angle; t.at("xFLIPPED") = 0; if (!bind.isNull()) { Value b = bind; b.at("offsetPos") = sat(at - i.pos); t.at("parentBind") = std::move(b); }
    if (Value* q = component(t, LINKS)) q->at("Children") = Value::array({Value::object({{"Path", path(liveName(i.id))}, {"TagValues", Value::array()}})}); actors.push_back(std::move(t));
  };
  // Murphy comes along when there is something for him to do. Close to it a press of his button makes him do it.
  bool murphy = false;
  auto touch = [&](const Item& i, const Value& t, const Value& bind) {
    static const Touch pet{"", 3, Touch::Poke, .2f}; const Touch* h = l.goals.murphy ? touchOf(file(i)) : nullptr; if (!h && l.goals.murphy && l.goals.critters && Cook::critter(t)) h = &pet; if (!h) return; Vec2 a, b; const bool turn = h->how == Touch::Turn, two = !turn && h->how != Touch::Poke;
    if (h->how == Touch::Slide) {
      const Value* m = nullptr; Vec2 rail; for (auto& c : t["COMPONENTS"].items()) if (const Value* q = c.find("move")) { m = q; if (const Value* p = Cook::peek(t, "fff2ff90/anchorData/pivotPos")) rail = {(*p)[0].f(), (*p)[1].f()}; break; } if (!m) return;
      float from = (*m)["initPos"].f(), lo = (*m)["minPosLimit"].f(), hi = (*m)["maxPosLimit"].f(), turn = (*m)["axisAngle"].f(), to = from - lo > hi - from ? lo : hi; Vec2 way{std::cos(turn), std::sin(turn)}; a = rail + way * from; b = rail + way * to;
    } else if (h->how == Touch::Swing) { const Entry* e = catalog_.find(i.ref); float n = e && e->sized ? -e->lo.y - 1 : 9; a = {0, -n}; b = {n * .6f, -n * .8f}; }
    else if (h->how == Touch::Slash) { a = {1.2f, 1.8f}; b = {1.2f, -1.8f}; } // across its stem
    else if (h->how == Touch::Cut) { Vec2 end = ropeEnd(i, file(i)); for (int id : i.links) if (const Item* to = l.find(id); to && !to->ground) { end = (to->pos - i.pos).turned(-i.angle); break; } float n = std::max(end.length(), .1f); Vec2 side{-end.y / n * 1.3f, end.x / n * 1.3f}, m = end * .5f; a = m - side; b = m + side; }
    const Vec2 all = digs(i); if (h->how == Touch::Eat) { // straight through at the players' height, or down through a tall one
      const Value* c = nullptr; for (auto& k : t["COMPONENTS"].items()) if (k["$class"].str() == "c4bd15d") c = &k; float hole = c ? (*c)["Brush_Radius"].f() : 1.5f;
      if (all.y > all.x * 1.5f) { a = {0, all.y / 2 + .5f}; b = {0, -all.y / 2}; } else { a = {-all.x / 2 - .5f, std::min(0.f, std::clamp(hole * .8f, .9f, 2.f) - all.y / 2)}; b = {all.x / 2 + .5f, a.y}; }
    }
    auto place = [&](Vec2 p) { if (h->how == Touch::Eat) return p; if (i.flip) p.x = -p.x; return Vec2{p.x * std::fabs(i.scale.x), p.y * std::fabs(i.scale.y)}.turned(i.angle); }; a = place(a); b = two ? place(b) : a;
    static const std::string ZONE = refOf("/trigger_box_murphyforcedaction.tpl"), NODE = refOf("/am_trajectorynode.tpl"); Vec2 mid = (a + b) * .5f; std::string name = liveName(i.id) + "u";
    Value zone = actor(ZONE.c_str(), name, i.pos + mid, 0), first = actor(NODE.c_str(), name + "a", i.pos + a, 0), second = actor(NODE.c_str(), name + "b", i.pos + b, 0); if (zone.isNull() || first.isNull() || second.isNull()) return;
    Vec2 room{std::max(13.f, std::fabs(a.x - b.x) + 10), std::max(12.f, std::fabs(a.y - b.y) + 9)};
    if (turn) { // also from anywhere on what it turns
      Vec2 lo = Vec2{-9, -6}, hi = Vec2{9, 6}; for (auto& o : l.items) if (auto q = turned.find(o.id); q != turned.end()) if (auto w = turns.find(i.id); w != turns.end() && std::find(w->second.begin(), w->second.end(), q->second.by) != w->second.end()) { auto in = [&](Vec2 p) { p = p - i.pos; lo = {std::min(lo.x, p.x - 5), std::min(lo.y, p.y - 5)}; hi = {std::max(hi.x, p.x + 5), std::max(hi.y, p.y + 5)}; }; if (o.points.empty()) in(o.pos); for (auto& p : o.points) in(p.at); }
      mid = (lo + hi) * .5f; room = hi - lo; zone.at("POS2D") = pair(i.pos + mid);
    }
    auto hold = [&](Value& v, Vec2 at) {
      if (h == &pet) { v.at("parentBind") = Value::object({{"parentPath", path(liveName(i.id))}, {"offsetPos", triple(at)}, {"offsetAngle", 0}, {"type", 0}, {"typeData", 0}, {"useParentFlip", 0}, {"useParentScale", 0}, {"useParentAlpha", 0}, {"useRelativeZ", 0}, {"removeWithParent", 0}}); return; } // it walks about, and he follows
      if (bind.isNull()) return; Value k = bind; k.at("offsetPos") = sat(at); v.at("parentBind") = std::move(k); };
    auto next = [&](Value& v, const std::string& to) { if (Value* c = component(v, LINKS)) c->at("Children") = to.empty() ? Value::array() : Value::array({Value::object({{"Path", path(to)}, {"TagValues", Value::array()}})}); };
    zone.at("SCALE") = pair(room); zone.at("xFLIPPED") = 0;
    if (Value* c = component(zone, "a38389f8")) {
      auto travel = [](float s, int accel, int speed) { return Value::object({{"duration", s}, {"accelType", accel}, {"speedType", speed}}); };
      std::vector<Value::Member> v{{"$class", "a38389f8"}, {"forcedAction", h->action}, {"autoAction", 0}, {"useToTargetTravel", 1}, {"toTargetTravel", travel(h->how == Touch::Cut || h->how == Touch::Slash ? .5f : .7f, 5, 1)}};
      if (h->action == 3) { v.push_back({"holdToggleMode", 0}); v.push_back({"holdDuringToTargetTravel", 0}); }
      bool back = two && h->how != Touch::Cut && h->how != Touch::Slash && h->how != Touch::Eat; if (!turn) v.push_back({"canBackward", back ? 1 : 0}); if (back && !turn) v.push_back({"canBackwardAnytime", 1});
      if (turn) v.push_back({"gyroData", Value::object({{"speed", 3.1415927f}, {"accel", 1.0471976f}, {"decel", 8.7266455f}, {"invertRotation", 0}})}); else v.push_back({"actionTravel", travel(h->how == Touch::Eat ? std::max(.5f, (b - a).length() * .1f) : h->seconds, 1, 0)});
      v.push_back({"activationData", Value::object({{"activationMode", 2}, {"stopOnZoneExit", h->action == 3 ? 0 : 1}, {"canRestartAction", 1}, {"cutPreviousAction", 0}, {"priority", 0}, {"saveBackward", 1}, {"saveBackwardOnActionExit", 1}})});
      *c = Value::object(std::move(v));
    }
    next(zone, turn ? liveName(i.id) : name + "a"); if (turn) { // the game's own hint says which buttons turn it
      if (Value v = actor("world/ocean/level/pal/subscene/ld/oc_rl_pal_drc_openroad_ld.isc#16", name + "h", i.pos + mid); !v.isNull()) { if (Value* c = component(v, "ccd6e553")) c->at("pos") = triple({.5f, .15f}); next(v, name); hold(v, mid); actors.push_back(std::move(v)); }
      hold(zone, mid); actors.push_back(std::move(zone)); murphy = true; return; } next(first, two ? name + "b" : ""); next(second, ""); hold(zone, mid); hold(first, a); hold(second, b);
    actors.push_back(std::move(zone)); actors.push_back(std::move(first)); if (two) actors.push_back(std::move(second)); murphy = true;
  };
  // Dark creatures pour out of a point of their own, and a dragon flies from waypoint to waypoint: here a round.
  auto rouse = [&](const Item& i, Value& t, const Value& bind) {
    std::string f = file(i), name = liveName(i.id); auto only = [&](Value& v, const std::string& to) { if (Value* c = component(v, LINKS)) c->at("Children") = Value::array({Value::object({{"Path", path(to)}, {"TagValues", Value::array()}})}); };
    if (const bool wagon = has(f, "/wagon_horizontal.tpl"); wagon || has(f, "/slidingplatform")) if (Value* c = component(t, wagon ? "fff2ff90" : "394ed704")) if (c->find("move")) if (Value* m = &c->at("move")) m->at("totalLength") = std::max((*m)["totalLength"].f(), (*m)["maxPosLimit"].f());
    if (has(f, "/darkcreature.tpl")) { Value v = actor(refOf("/darkspawn.tpl").c_str(), name + "s", i.pos, i.z + .2f); if (v.isNull()) return; only(v, name); v.at("ANGLE") = i.angle;
      Value* c = component(t, "44c66e5e"); if (!c) return; if (Value* k = component(v, "81d227c5")) k->at("MaxNumber") = c->at("MaxCreatures"), k->at("ImmediateStart") = 1;
      // They live in a field that starts at its lower left corner, and pour out of the middle of it.
      Value& sim = c->at("DarkCreatureSimulation"); Vec2 by{sim["GridWidth"].f() * -.75f, sim["GridHeight"].f() * -.75f}; sim.at("StaticCollision") = 1; t.at("POS2D") = pair(i.pos + by); t.at("ANGLE") = 0; t.at("SCALE") = pair({1, 1}); t.at("xFLIPPED") = 0;
      if (!t["parentBind"].isNull()) t.at("parentBind").at("offsetPos") = sat(by);
       if (!bind.isNull()) { Value b = bind; b.at("offsetPos") = sat({}); v.at("parentBind") = std::move(b); } actors.push_back(std::move(v)); }
    if (has(f, "/flyingdragon.tpl")) {
      // The way must have an end, or the game hangs: five rounds, then up and away.
      constexpr int N = 41; float k = std::fabs(i.scale.x) / .6f; for (int n = 0; n < N; n++) { float a = 6.2831853f * float(n) / 8; Vec2 by{(i.flip ? 1.f : -1.f) * std::sin(a) * 24 * k, (1 - std::cos(a)) * 8 * k}; if (n == N - 1) by = {(i.flip ? 1.f : -1.f) * 60 * k, 60 * k}; Value v = actor(refOf("/seadragon_wp.tpl").c_str(), name + "s" + std::to_string(n), i.pos + by, i.z); if (v.isNull()) return; if (n + 1 < N) only(v, name + "s" + std::to_string(n + 1)); else if (Value* c = component(v, LINKS)) c->at("Children") = Value::array(); actors.push_back(std::move(v)); }
      only(t, name + "s1"); Value go = actor(refOf("/slingshotenemy_switchstate_fly.tpl").c_str(), name + "q", i.pos, i.z); if (go.isNull()) return; go.at("SCALE") = pair({90, 60}); go.at("xFLIPPED") = 0; only(go, name); if (Value* c = component(go, "5e302a40")) c->at("mode") = 4; actors.push_back(std::move(go));
    }
  };
  // A relay that turns on has to start what only waits for a start too.
  auto starts = [&](const Item& i) { if (!play || !has(file(i), "/relay_open.tpl")) return false; for (int id : i.links) if (const Item* o = l.find(id); o && !opens(file(*o))) return true; return false; };
  // The other things that set something off get a relay for what only turns on and off.
  auto aid = [&](const Item& i, Value& t) {
    std::string f = file(i); if (!has(f, "/trigger_box_hit") && !has(f, "/cameradetector.tpl") && !has(f, "/lastplayertrigger_box.tpl") && !has(f, "/multipleevent_trigger.tpl") && !has(f, "/trigger_relay.tpl") && !starts(i)) return; Item to = i; std::erase_if(to.links, [&](int id) { const Item* o = l.find(id); return !o || !opens(file(*o)); }); if (to.links.empty()) return;
    Value v = actor(refOf("/relay/relay_open.tpl").c_str(), liveName(i.id) + "o", i.pos, i.z); Value* c = v.isNull() ? nullptr : component(v, LINKS); if (!c) return; c->at("Children") = Value::array(); linkTo(v, to);
    if (Value* q = component(t, LINKS)) q->at("Children").items().push_back(Value::object({{"Path", path(liveName(i.id) + "o")}, {"TagValues", Value::array()}})); actors.push_back(std::move(v));
  };
  // A trigger that is linked to things of the other kind gets a twin for them.
  auto twin = [&](const Item& i, Value& t) {
    std::string f = file(i); if (!has(f, "/trigger_box") || has(f, "/trigger_box_hit")) return aid(i, t); bool open = has(f, "_open") || has(f, "_close"); Item mine = i, other = i; mine.links.clear(); other.links.clear();
    for (int id : i.links) if (const Item* to = l.find(id)) (opens(file(*to)) == open ? mine : other).links.push_back(id);
    if (other.links.empty()) return; Value v = actor(refOf(open ? "/trigger_box_presence.tpl" : has(f, "_once") ? "/trigger_box_openonce.tpl" : "/trigger_box_openclose.tpl").c_str(), liveName(i.id) + "o", i.pos, i.z); if (v.isNull()) return;
    v.at("SCALE") = t["SCALE"]; v.at("ANGLE") = t["ANGLE"]; v.at("xFLIPPED") = t["xFLIPPED"]; if (!t["parentBind"].isNull()) v.at("parentBind") = t["parentBind"]; for (Value* q : {&v, &t}) if (Value* c = component(*q, LINKS)) c->at("Children") = Value::array(); linkTo(v, other); linkTo(t, mine); actors.push_back(std::move(v));
  };
  // A force field goes away once the enemies it is linked with are gone, whichever way the link was drawn.
  auto guards = [&](const Item& i, Value& t) {
    Value* c = has(file(i), "/forcefield") ? component(t, LINKS) : nullptr; if (!c) return; auto& kids = c->at("Children").items(); kids.clear();
    auto enemy = [&](const Item& o) { const Entry* e = catalog_.find(o.ref); return e && has(e->file, "/enemy/") ; };
    for (auto& o : l.items) if (o.id != i.id && enemy(o) && (std::find(i.links.begin(), i.links.end(), o.id) != i.links.end() || std::find(o.links.begin(), o.links.end(), i.id) != o.links.end()))
      kids.push_back(Value::object({{"Path", path(liveName(o.id))}, {"TagValues", Value::array({Value::object({{"Tag", 3199059628u}, {"Value", ""}})})}}));
  };
  // A portal is only a way back when it is linked back too.
  auto wayBack = [&](const Item& i, Value& t) {
    if (!has(file(i), "/pageportal.tpl")) return; Item back; for (auto& o : l.items) if (o.id != i.id && has(file(o), "/pageportal.tpl") && std::find(o.links.begin(), o.links.end(), i.id) != o.links.end() && std::find(i.links.begin(), i.links.end(), o.id) == i.links.end()) back.links.push_back(o.id);
    if (!back.links.empty()) linkTo(t, back);
  };
  // The lava that is seen does nothing, so the game's unseen deadly line lies on top of it.
  auto burns = [&](const Item& i) -> Value { if (!play || !has(file(i), "/lava_fluid.fcg")) return {}; Item k = i; k.ref = refOf("/ldlava_back.fcg"); k.settings.clear(); return thing(k); };
  // What a fade hides goes into a small scene of its own, which fades as one.
  std::map<int, int> cover; std::map<int, Value> covers;
  if (play) for (auto& i : l.items) if (fades(file(i))) for (int id : i.links) if (const Item* o = l.find(id); o && isFrieze(o->ref) && !o->motion.kind && !turned.count(id) && !held(*o)) cover.emplace(id, i.id);
  auto tuck = [&](const Item& i) {
    auto c = cover.find(i.id); if (c == cover.end()) return false; const Item& by = *l.find(c->second); auto g = covers.find(by.id);
    if (g == covers.end()) { Value v = actor(GROUP, liveName(by.id) + "g", by.pos, i.z); if (v.isNull()) return false; v.at("SCENE") = emptyScene(); g = covers.emplace(by.id, std::move(v)).first; }
    Item local = i; local.shift(by.pos * -1); local.z = i.z - g->second["RELATIVEZ"].f(); Value t = thing(local); if (t.isNull()) return false; auto& in = g->second.at("SCENE").at("FRISE").items(); if (Value b = burns(local); !b.isNull()) in.push_back(std::move(b)); in.push_back(std::move(t)); return true;
  };
  // Every song needs the set it is from, once.
  std::map<std::string, std::string> trees; auto tree = [&](const Song& s, Vec2 at) { if (trees.count(s.tree)) return true; std::string n = "music_tree" + (trees.empty() ? std::string() : std::to_string(trees.size())); Value v = actor(s.tree, n, at); if (v.isNull()) return false; trees[s.tree] = n; actors.push_back(std::move(v)); return true; };
  auto song = [&](const Item& i, Value& t) {
    if (!has(file(i), "/music_stop.tpl")) return; const Value* id = i.setting(SONG); if (!id) { songs_.push_back({"", "", {}}); return; }
    for (auto& s : SONGS) if (id->str() == s.id) { Value v = actor(s.trigger, liveName(i.id), i.pos, i.z); if (v.isNull() || !tree(s, i.pos)) return; for (const char* k : {"SCALE", "ANGLE", "parentBind"}) v.at(k) = t[k]; v.at("xFLIPPED") = 0; Value *c = component(v, "5e302a40"), *was = component(t, "5e302a40"); if (c && was) c->at("mode") = (*was)["mode"]; songs_.push_back({liveName(i.id), trees[s.tree], {std::fabs(i.scale.x), std::fabs(i.scale.y)}, s.tune, s.loud, s.once}); if (Value* q = component(v, LINKS)) q->at("Children") = Value::array(); t = std::move(v); return; }
  };
  for (const Item& i : l.items) {
    if (play && !l.goals.murphy && has(file(i), "/logicactor/automurphy/")) continue; // his own parts, placed by hand
    if (tuck(i)) continue; Item kind; if (auto s = stay.find(i.id); s != stay.end()) { kind = i; kind.ref = s->second; } if (play && has(file(i), "/trigger_fade_out.tpl")) { kind = i; kind.ref = refOf("/trigger_fade_in_out.tpl"); kind.settings.clear(); } else if (starts(i)) { kind = i; kind.ref = refOf("/trigger_relay.tpl"); kind.settings.clear(); } /* its own kind hides nothing; this one stays hidden when its trigger never closes */ Value t = thing(kind.ref.empty() ? i : kind); if (t.isNull()) { missing_.push_back(i.id); continue; }
    bool frieze = isFrieze(i.ref);
    if (!frieze) {
      linkTo(t, i); if (std::any_of(cover.begin(), cover.end(), [&](auto& c) { return c.second == i.id; })) if (Value* c = component(t, LINKS)) c->at("Children").items().push_back(Value::object({{"Path", path(liveName(i.id) + "g")}, {"TagValues", Value::array()}}));
      if (Value* c = component(t, CHECKPOINT)) { bool first = startEntry && i.ref == startEntry->ref && !started; started |= first; c->at("INDEX") = first ? 0u : NOBODY; if (first && play && from) { if (keepStart) { Value there = t; if (Value* s = component(there, CHECKPOINT)) s->at("INDEX") = NOBODY; there.at("USERFRIENDLY") = liveName(i.id) + "s"; actors.push_back(std::move(there)); } t.at("POS2D") = pair(*from); } }
    }
    const auto h = held(i); seat = {}; on = {}; if (auto q = turned.find(i.id); q != turned.end()) {
      if (frieze) { Value& m = middles[middle[q->second.by]]; Item local = i; local.shift(Vec2{m["POS2D"][0].f(), m["POS2D"][1].f()} * -1); t = thing(local); if (t.isNull()) continue; auto& in = m.at("SCENE").at("FRISE").items(); if (Value b = burns(local); !b.isNull()) in.push_back(std::move(b)); in.push_back(std::move(t)); continue; }
      seat = q->second.seat; t.at("parentBind") = hang(i.id, i.angle); if (const Entry* k = catalog_.find(i.ref); k && k->dig()) t.at("parentBind").at("offsetPos") = triple(seat + digs(i) * -.5f), t.at("parentBind").at("offsetAngle") = 0;
    } else if (play && i.motion.kind) if (Value m = mover(i); !m.isNull()) {
      Value bind = Value::object({{"parentPath", path(liveName(i.id) + "m")}, {"offsetPos", triple({})}, {"offsetAngle", 0}, {"type", 0}, {"typeData", 0}, {"useParentFlip", 1}, {"useParentScale", 0}, {"useParentAlpha", 0}, {"useRelativeZ", 0}, {"removeWithParent", 0}});
      if (i.motion.resizes()) bind.at("useParentScale") = 1;
      if (i.motion.signals()) if (Value* c = component(m, LINKS)) for (int id : i.links) if (const Item* to = l.find(id)) { for (const char* end : {"m", "c", ""}) if (*end ? to->motion.kind && to->motion.waits && !turned.count(id) && (*end == 'm' || to->motion.shapes()) : !to->ground) c->at("Children").items().push_back(Value::object({{"Path", path(liveName(id) + end)}, {"TagValues", Value::array()}})); }
      if (h) m.at("parentBind") = bindTo(*h, i.centre(), 0);
      actors.push_back(std::move(m));
      if (frieze && i.motion.waits && i.motion.shapes()) { Item k = i; k.motion.steps = {{Stride::Move, {i.motion.length() * CLOCK, 0}, i.motion.length(), 0, 1, 0, 0, {}}}; k.motion.after = i.motion.loops() ? Motion::Again : Motion::Stay; if (Value c = mover(k); !c.isNull()) { c.at("USERFRIENDLY") = liveName(i.id) + "c"; actors.push_back(std::move(c)); } } // tells the mod how long ago it was set off, see bends.cpp
      if (frieze) {
        // Ground rides inside a small scene of its own; its place is counted from that scene's middle.
        Vec2 c = i.centre(); Item local = i; local.shift(c * -1); local.z = 0; t = thing(local);
        Value g = actor(GROUP, liveName(i.id) + "g", c, i.z); if (g.isNull() || t.isNull()) continue;
        g.at("SCENE") = emptyScene(); g.at("SCENE").at("FRISE").items().push_back(std::move(t)); if (Value b = burns(local); !b.isNull()) g.at("SCENE").at("FRISE").items().push_back(std::move(b)); g.at("parentBind") = std::move(bind); actors.push_back(std::move(g)); continue;
      }
      bind.at("offsetAngle") = i.angle;
      if (const Entry* q = catalog_.find(i.ref); q && q->dig()) bind.at("offsetPos") = triple(digs(i) * -.5f), bind.at("offsetAngle") = 0;
      t.at("parentBind") = std::move(bind);
    }
    if (h && !i.motion.kind) {
      if (frieze) {
        Vec2 c = i.centre(); Item local = i; local.shift(c * -1); local.z = 0; t = thing(local); Value g = actor(GROUP, liveName(i.id) + "g", c, i.z); if (g.isNull() || t.isNull()) continue;
        g.at("SCENE") = emptyScene(); if (Value b = burns(local); !b.isNull()) g.at("SCENE").at("FRISE").items().push_back(std::move(b)); g.at("SCENE").at("FRISE").items().push_back(std::move(t)); g.at("parentBind") = bindTo(*h, c, 0); actors.push_back(std::move(g)); continue;
      }
      on = *h; seat = on.seat(i.pos - on.at); t.at("parentBind") = bindTo(*h, {t["POS2D"][0].f(), t["POS2D"][1].f()}, t["ANGLE"].f());
    }
    if (!play && !frieze) appear(t);
    if (play && !frieze) { Value bind = t["parentBind"]; companions(i, t, bind); if (has(file(i), "/geyser.tpl") && !set.count(i.id) && !i.setting("4890020d/startOpen")) put(t, "4890020d/startOpen", Value(1)); wayBack(i, t); wake(i, bind); touch(i, t, bind); rouse(i, t, bind); twin(i, t); guards(i, t); song(i, t); arrives(i, t); }
    if (frieze) if (Value b = burns(i); !b.isNull()) friezes.push_back(std::move(b));
    (frieze ? friezes : actors).push_back(std::move(t));
  }
  for (auto& [id, g] : covers) actors.push_back(std::move(g));
  actors.insert(actors.begin(), std::make_move_iterator(middles.begin()), std::make_move_iterator(middles.end()));
  // Enemies tell the trigger that waits for them when they are beaten; it goes off when it heard that from each.
  if (play) for (const Item& i : l.items) if (const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); e && e->defeat()) {
    auto by = [&](int id) { std::string n = liveName(id); for (auto& a : actors) if (a["USERFRIENDLY"].str() == n) return &a; return static_cast<Value*>(nullptr); };
    Value *t = by(i.id), *c = t ? component(*t, "2addce2c") : nullptr; if (!c || !c->find("eventConditionList") || !(*c)["eventConditionList"].size()) continue; Value one = (*c)["eventConditionList"][0]; std::vector<Value> list; t->at("SCALE") = pair({1, 1});
    for (int id : foes(i, l)) if (Value* f = by(id)) if (Value* k = component(*f, LINKS)) { k->at("Children").items().push_back(Value::object({{"Path", path(liveName(i.id))}, {"TagValues", Value::array()}})); list.push_back(one); }
    if (list.empty()) std::erase_if(actors, [&](const Value& a) { return a["USERFRIENDLY"].str() == liveName(i.id); }); else c->at("eventConditionList") = Value::array(std::move(list));
  }
  if (murphy) if (Value v = actor(refOf("/trigger_box_automurphyactivation.tpl").c_str(), "murphy_comes", {}); !v.isNull()) { // wherever the players start
    v.at("SCALE") = pair({4000, 4000}); v.at("xFLIPPED") = 0; if (Value* c = component(v, "28c01093")) { c->at("localOffset") = pair({}); c->at("localScale") = pair({1, 1}); } actors.push_back(std::move(v));
  }
  if (play) for (auto& song : SONGS) if (l.music == song.id) {
    Vec2 at{}; for (auto& i : l.items) if (startEntry && i.ref == startEntry->ref) { at = i.pos; break; } if (from) at = *from;
    Value trigger = actor(song.trigger, "music_start", at); if (trigger.isNull() || !tree(song, at)) break;
    trigger.at("SCALE") = pair({30, 30}); trigger.at("xFLIPPED") = 0; if (Value* t = component(trigger, "5e302a40")) t->at("mode") = 4; // starts as soon as a player is inside
    actors.push_back(std::move(trigger)); if (!songs_.empty() || song.tune) songs_.push_back({"music_start", trees[song.tree], {30, 30}, song.tune, song.loud, song.once}); break;
  }
  if (play) teensies_ = countTeensies(l, actors);
  return addMood(l.mood, mood, actors) && finish(s, out);
}

/** Every Teensy has a place of its own in the counter; two with the same place count as one. Small counters use the last three places. */
int Cook::countTeensies(const Level& l, std::vector<Value>& actors) {
  std::map<std::string, int> chosen; for (auto& i : l.items) if (const Value* v = i.setting(PLACE); v && v->isNumber()) chosen[liveName(i.id)] = chosen[liveName(i.id) + "t"] = v->i(); // "t": the one that comes with a cage
  std::vector<std::pair<float, int>> all; std::vector<Value*> who; for (auto& a : actors) if (Value* c = component(a, TEENSY)) { auto k = chosen.find(a["USERFRIENDLY"].str()); all.push_back({a["POS2D"][0].f(), k == chosen.end() ? -1 : k->second}); who.push_back(c); }
  std::vector<int> at = places(l.goals.teensies, all); for (size_t k = 0; k < who.size(); k++) who[k]->at("prisonerIndexType") = at[k];
  return int(std::set<int>(at.begin(), at.end()).size());
}
std::vector<int> Cook::places(int room, const std::vector<std::pair<float, int>>& all) {
  const int first = firstPlace(room), last = lastPlace(room); std::set<int> taken; std::vector<int> out(all.size(), -1); std::vector<size_t> rest;
  for (size_t k = 0; k < all.size(); k++) if (all[k].second >= first && all[k].second <= last) taken.insert(out[k] = all[k].second); else rest.push_back(k);
  std::stable_sort(rest.begin(), rest.end(), [&](size_t a, size_t b) { return all[a].first < all[b].first; });
  for (size_t k : rest) { int n = first; while (n < last && taken.count(n)) n++; taken.insert(out[k] = n); }
  return out;
}

bool Cook::addMood(const Mood& m, const std::string& name, std::vector<Value>& actors) {
  Value sky = actor(SKY, name + "_sky", {}, -60), light = actor(LIGHT, name + "_light", {}, Mood::MIDDLE);
  if (sky.isNull() || light.isNull()) { error_ = "the game archive has no sky or light"; return false; }
  sky.at("SCALE") = pair({4000, 4000}); light.at("SCALE") = pair({4000, 4000});
  // The colours of the sky's own part light all that is drawn before the first of these resolvers, which is the background. Each resolver then starts anew with its colours, for all that lies nearer.
  auto shine = [](Value& a, uint32_t front, uint32_t back) { if (Value* c = component(a, "93d66a6e")) { c->at("clearFrontLightBuffer") = 1; c->at("clearFrontLightColor") = colour(front); c->at("clearBackLightBuffer") = 1; c->at("clearBackLightColor") = colour(back); } };
  Value fore = light; shine(light, m.midLight, m.midBack);
  if (Value* c = component(sky, "aebb218b")) { c->at("clearColor") = colour(m.sky); c->at("clearFrontLightColor") = colour(m.light); c->at("clearBackLightColor") = colour(m.back); }
  actors.push_back(std::move(sky)); actors.push_back(std::move(light));
  if (m.split()) { fore.at("USERFRIENDLY") = name + "_fore"; fore.at("RELATIVEZ") = Mood::FORE; shine(fore, m.foreLight, m.foreBack); actors.push_back(std::move(fore)); } // only if it differs: light objects reach no further than the next resolver
  Mood plain; plain.sky = m.sky; plain.light = m.light; plain.back = m.back; plain.midLight = m.midLight; plain.midBack = m.midBack; plain.foreLight = m.foreLight; plain.foreBack = m.foreBack;
  if (!(m == plain)) if (Value p = actor(PICTURE, name + "_picture", {}, 0); !p.isNull()) {
    p.at("SCALE") = pair({4000, 4000});
    if (Value* c = component(p, "2b349e69")) {
      auto use = [&](const char* k, bool on) -> Value& { Value& v = c->at(k); v.at("use") = on ? 1 : 0; return v; };
      use("glow", m.glow > 0).at("factor") = m.glow; Value& b = use("blur", m.blur > 0); b.at("pixelSize") = int(m.blur + .5f);
      Value& k = use("colorSetting", m.saturation != 1 || m.contrast != 0 || m.brightness != 0); k.at("saturation") = m.saturation; k.at("contrast") = m.contrast; k.at("bright") = m.brightness;
      use("oldTV", m.oldTv); use("noise", m.noise).at("blendFactor") = .15f; use("eyeFish", m.fisheye); use("negatif", m.negative); use("mosaic", m.mosaic).at("pixelSize") = 6;
    }
    actors.push_back(std::move(p));
  }
  return true;
}
bool Cook::mood(const Mood& m, const std::string& name, Bytes& out) { Value s = emptyScene(); return addMood(m, name, s.at("ACTORS").items()) && finish(s, out); }
bool Cook::finish(const Value& s, Bytes& out) { if (catalog_.codec().write(s, "scene", out)) return true; error_ = catalog_.codec().error(); return false; }

bool Cook::backdrop(const std::string& scene, const std::string& name, Vec2 at, Bytes& out) {
  const Value* all = catalog_.scene(scene); const Value* found = all ? &(*all)["ACTORS"][1] : nullptr; if (!found || !(*found)["SCENE"].isObject()) { error_ = "the game files do not have this"; return false; }
  Value s = emptyScene(), t = *found; t.at("USERFRIENDLY") = name; t.at("POS2D") = pair(at); s.at("ACTORS").items().push_back(std::move(t)); return finish(s, out);
}
bool Cook::piece(const Item& i, const std::string& name, Bytes& out) {
  Value s = emptyScene(), t = thing(i); if (t.isNull()) { error_ = "the game files do not have this"; return false; }
  if (!isFrieze(i.ref)) appear(t);
  Value end = isFrieze(i.ref) ? Value() : ropePoint(t, i, "ropeend_" + std::to_string(i.id));
  t.at("USERFRIENDLY") = name; s.at(isFrieze(i.ref) ? "FRISE" : "ACTORS").items().push_back(std::move(t)); if (!end.isNull()) s.at("ACTORS").items().push_back(std::move(end));
  return finish(s, out);
}

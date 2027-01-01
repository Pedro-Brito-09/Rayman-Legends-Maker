#include "cook.h"
#include "chest.h"
#include "songs.h"
#include "effects.h"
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
constexpr const char* ZONE = "sound/common/ambiances/03_food_legends/triggerinterpolator_fo_dishes_soft.tpl"; // of a sound that goes on and on, in a form that can be read
constexpr const char* GROUP = "world/music/level/mu_rl_c1_goingdown/mu_rl_c1_goingdown.isc#6/0/14";
constexpr const char* MOVER = "world/mountain/level/mo_rl_arena/mo_rl_arena.isc#2/121";
constexpr const char *LINKS = "44376f1b", *CHECKPOINT = "5534cae2", *MOTION = "b5a9e174", *TEENSY = "2fba13a8";
constexpr uint32_t NOBODY = 0xffffffff;
/** Makes the sound of a template play the one of an asset. */
void sounds(Value& s, const Pack& p, float volume) {
  const bool wide = p.things[0].kind == 'M'; const std::string& f = p.things[0].file; const size_t cut = f.rfind('/') + 1; s.at("files") = Value::array({Value::object({{"dir", f.substr(0, cut)}, {"file", f.substr(cut)}})}); s.at("volume") = volume; s.at("limitCategory") = NOBODY; s.at("limitMode") = 0; s.at("maxInstances") = NOBODY; s.at("isStream") = wide ? 1 : 0; s.at("isPrefetched") = wide ? 1 : 0; Value& q = s.at("params"); q.at("numChannels") = wide ? 2 : 1; q.at("randomPitchMin") = 1; q.at("randomPitchMax") = 1;
}
uint32_t fxName(int id) { return 0x50000000u + uint32_t(id) * 7919u; }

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
  if (Value* c = thing.find("COMPONENTS") ? component(thing, "a38389f8") : nullptr; c && (*c)["forcedAction"].i() == 4 && !c->find("gyroData")) c->at("gyroData") = Value::object({{"speed", 3.1415927f}, {"accel", 1.0471976f}, {"decel", 8.7266455f}, {"invertRotation", 0}}); // without a speed Murphy would turn nothing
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
    offLine(p.size(), [&](size_t k) -> Vec2& { return p[k].at; }); p.push_back(p[0]);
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

namespace {
/** What Teensies wear, as the files say it: the world of the ones that get spawned, and the colour of their pictures, which is not always the one players see. */
constexpr struct { const char *world, *colour; } CLOTHES_OF[] = {{"", ""}, {"food_", "_orange"}, {"music_", "_red"}, {"mountain_", "_blue"}, {"ocean_", "_mauve"}};
constexpr const char* STEM = "teensy_pack_prisoner";
}
/** Which clothes a Teensy has on: its own choice, or those of the one it is a copy of. 0: it is none. */
int Cook::clothes(const Item& i) const {
  if (const Value* v = i.setting(CLOTHES); v && v->isNumber()) return std::clamp(v->i(), 1, int(std::size(CLOTHES_OF)));
  const std::string at = std::string(TEENSY) + "/path/file"; const Value* v = i.setting(at); const Value* own = i.ground ? nullptr : catalog_.example(i.ref); if (!v && own) v = peek(*own, at);
  if (!v) for (auto& e : catalog_.entries()) if (e.file.find("/teensy.tpl") != std::string::npos && e.tested()) { if (const Value* q = catalog_.example(e.ref)) v = peek(*q, at); break; } // the one that comes with a cage
  if (!v) return 0; const std::string file = v->str(); for (int k = 1; k < int(std::size(CLOTHES_OF)); k++) if (file.rfind(CLOTHES_OF[k].world, 0) == 0) return k + 1; return 1;
}
void Cook::dress(Value& t, const Item& i) const {
  static constexpr const char* WHO[] = {"", "baby", "fool", "princess", "prince", "queen", "king"}; Value* c = component(t, TEENSY); if (!c) return;
  const Value *look = i.setting(LOOK), *wear = i.setting(CLOTHES); if (look && !look->isNumber()) look = nullptr; if (wear && (!wear->isNumber() || wear->i() < 1 || wear->i() > int(std::size(CLOTHES_OF)))) wear = nullptr; if (!look && !wear) return;
  const int n = look ? look->i() : 0; const std::string who = n >= 0 && n < 7 ? WHO[n] : WHO[0]; if (look) c->at("prisonerVisualType") = who.empty() ? 0 : n; const auto* on = wear ? &CLOTHES_OF[wear->i() - 1] : nullptr;
  auto put = [&](Value& f, const std::string& s) { if (catalog_.has(f["dir"].str() + s)) f.at("file") = s; }; // only when the game has that file
  if (Value& f = c->at("path"); f.isObject()) { const std::string s = f["file"].str(); const size_t a = s.find("teensy"), b = s.rfind(".act"); if (a != std::string::npos && b != std::string::npos && b >= a + 6) put(f, (on ? on->world : s.substr(0, a)) + "teensy" + (!look ? s.substr(a + 6, b - a - 6) : who.empty() ? "" : "_" + who) + ".act"); }
  auto pack = [&](Value& f) { // teensy_pack_prisoner, who, the colour, and which part of the pictures
    if (!f.isObject()) return; const std::string s = f["file"].str(); size_t a = s.find(STEM); if (a == std::string::npos) return; a += strlen(STEM); const size_t b = s.find('_', a); if (b == std::string::npos) return; std::string rest = s.substr(b), colour;
    for (auto& k : CLOTHES_OF) if (*k.colour && rest.rfind(std::string(k.colour) + "_", 0) == 0) { colour = k.colour; rest = rest.substr(colour.size()); break; } put(f, s.substr(0, a) + (look ? who : s.substr(a, b - a)) + (on ? on->colour : colour) + rest); };
  auto face = [&](Value& f) { // a baby has pictures of its own here too
    if (!look || !f.isObject()) return; const std::string s = f["file"].str(); for (const char* k : {"teensy_e19", "teensy_e1"}) if (s.rfind(k, 0) == 0 && !isdigit(static_cast<unsigned char>(s[strlen(k)]))) return put(f, (who == "baby" ? "teensy_e19" : "teensy_e1") + s.substr(strlen(k))); };
  if (component(t, "62a12110")) if (const Value* bank = peek(t, "62a12110/subAnimInfo/animPackage/textureBank"); bank && bank->isArray()) for (auto& b : const_cast<Value*>(bank)->items()) { pack(b.at("patchBank")); for (const char* k : {"diffuse", "back_light"}) { pack(b.at("textureSet").at(k)); face(b.at("textureSet").at(k)); } }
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
    if (const Value* own = i.setting(TONE)) if (const Pack* p = catalog_.tone(own->str())) { Bytes b; Value v; if (catalog_.read(ZONE, b) && catalog_.codec().readTemplate(b, v)) for (auto& x : v.at("actor").at("COMPONENTS").items()) if (x["$class"].str() == "d94d6c53") { sounds(x.at("soundList").items()[0], *p, -14); if (catalog_.codec().writeTemplate(v, b)) point(t, b); break; } }
  }
  if (Value* c = isFrieze(i.ref) ? nullptr : component(t, "6c8dd66e")) { // a camera zone: a plain box that leaves the view free unless told otherwise
    if (c->find("localAABB")) { c->at("localAABB").at("MIN") = pair({-.5f, -.5f}); c->at("localAABB").at("MAX") = pair({.5f, .5f}); }
    for (const char* side : {"Left", "Right", "Top", "Bottom"}) put(t, std::string("6c8dd66e/CM/constraint") + side + "IsActive", Value(false));
  }
  if (!isFrieze(i.ref)) dress(t, i);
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
    // Each point has a thickness. Some roots end in a tip of none: that goes to the new end, or all that is added would be too thin to see. The others stay as they are in shared levels.
    const size_t had = nodes.size(); nodes.resize(at.size(), Value(nodes.back())); if (had > 1 && at.size() > had) if (const Value tip = nodes[had - 1].at("scale"), full = nodes[had - 2].at("scale"); std::fabs(tip.f()) < .1f * std::fabs(full.f())) for (size_t k = had - 1; k + 1 < at.size(); k++) nodes[k].at("scale") = full;
    Vec2 o; for (size_t k = 0; k < at.size(); k++) { nodes[k].at("pos") = triple(at[k] - o); nodes[k].at("tangent") = pair(way[k]); o = at[k]; }
  }
  if (bent && (i.setting(PATH) || rooted(i))) for (auto& n : bent->at("branch").at("nodes").items()) n.at("tween") = Value(); // a few stock ones sway; the shape someone drew stays put
  return t;
}

/** A movement that plays once can be set off again and would go on from there. Resting this long after it keeps it from hearing that. */
constexpr float FOR_GOOD = 100000;
/** The invisible thing that carries `i` along its path. */
Value Cook::mover(const Item& i, Vec2 at) {
  Value m = actor(MOVER, liveName(i.id) + "m", at, i.z); Value* c = m.isNull() ? nullptr : component(m, MOTION); if (!c) return {};
  if (i.motion.kind == Motion::Steps || (i.motion.kind == Motion::Line && i.motion.waits && signalled_.count(i.id))) return steps(i, std::move(m));
  const Motion& q = i.motion; Value& t = c->at("instanceTemplate"); Value set = t["instructionSets"][0], step = set["instructions"][0], names = c->at("instructionSets")[0], name = names["instructions"][0];
  auto shape = [&](float seconds, float ease, float angle) { step.at("duration") = seconds; step.at("startDuration") = ease; step.at("endDuration") = ease; step.at("angle") = angle; };
  std::vector<Value> steps;
  if (q.kind == Motion::Line) {
    shape(q.seconds, std::min(.6f, q.seconds * .25f), 0); step.at("movement") = triple(q.to); steps.push_back(step);
    if (!q.waits) { step.at("movement") = triple(q.to * -1); steps.push_back(step); }
  } else if (q.kind == Motion::Circle) {
    shape(q.seconds, 0, 0); step.at("$class") = "63707ac1"; step.erase("movement"); step.at("pivot") = triple(q.to); step.at("cycleCount") = 1; name.at("$class") = "2519e5b8"; steps.push_back(step);
  } else { shape(q.seconds, 0, i.flip && !q.whole ? -6.2831853f : 6.2831853f); step.at("movement") = triple({}); steps.push_back(step); }
  names.at("instructions") = Value::array(std::vector<Value>(steps.size(), name)); set.at("instructions") = Value::array(std::move(steps));
  set.at("iterationCount") = q.waits && q.kind == Motion::Line ? 1 : 0; set.at("triggable") = q.waits ? 1 : 0;
  t.at("instructionSets") = Value::array({set}); t.at("sync") = q.waits ? 0 : 1; t.at("metronome") = 2; // the clock of the run, see bridge.cpp
  c->at("instructionSets") = Value::array({names}); c->at("autoStart") = q.waits ? 0 : 1; c->at("syncOffset") = q.offset;
  return m;
}

Deed Cook::deed(const Item& i) { const Value* v = i.ground || !i.ref.starts_with("world/pictures/") ? nullptr : i.setting(DEED); return v ? Deed::of(v->str()) : Deed{}; }
static Stride stride(int kind, Vec2 to, float seconds, float turn = 0, float size = 1, float in = 0, float out = 0) { Stride s; s.kind = kind; s.to = to; s.seconds = seconds; s.turn = turn; s.size = size; s.in = in; s.out = out; return s; }
/** The steps with which something answers a hit. They end where they began. */
static std::vector<Stride> answer(int how) {
  if (how == 1) return {stride(Stride::Move, {0, .6f}, .12f, 0, 1, 0, 1), stride(Stride::Move, {}, .16f, 0, 1, 1, 0)}; if (how == 2) return {stride(Stride::Move, {}, .08f, 0, 1.25f), stride(Stride::Move, {}, .14f, 0, 1)};
  if (how == 3) return {stride(Stride::Move, {}, .5f, 360, 1, 0, 1)}; return {stride(Stride::Shake, {.14f, 0}, .25f, 16)};
}
/** Writes what players can do to things as parts that levels have anyway: a trigger, a movement it sets off, and a relay that shows the effect and passes it on to what the thing is linked to. */
bool Cook::enact(const Level& l, Level& out) {
  gives_.clear(); tough_.clear(); again_.clear(); if (std::none_of(l.items.begin(), l.items.end(), [](auto& i) { return deed(i).kind; })) return false;
  const Entry *relay = catalog_.kind("/trigger_relay.tpl"), *hit = catalog_.find("world/jungle/level/ju_rl_1_castle_am/page/subscene/ld/ju_rl_1_castle_am_page0_ld.isc#71"), *touch = catalog_.kind("/trigger_box_once.tpl"); if (!relay || !hit || !touch) return false; out = l; int next = 0; for (auto& i : l.items) next = std::max(next, i.id);
  auto wheel = [&](const Item& i) { const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); return e && Cook::wheel(e->file); }; std::vector<Item> more;
  for (size_t k = 0; k < l.items.size(); k++) {
    const Deed d = deed(l.items[k]); Item& it = out.items[k]; if (!d.kind) continue; auto part = [&](const std::string& ref) { Item p; p.id = ++next; p.ref = ref; p.pos = it.pos; p.z = it.z; return p; };
    bool carried = it.motion.kind || it.group; for (auto& w : l.items) carried |= wheel(w) && std::count(w.links.begin(), w.links.end(), it.id);
    if (carried) { // it moves already: something unseen takes that over and carries it
      Item c = part(relay->ref); c.motion = it.motion; c.group = it.group; c.parent = it.parent; c.leaves = it.leaves; c.links = it.links; const bool waits = it.motion.waits; it.motion = {}; it.group = 0; it.parent = c.id; it.leaves = false;
      for (auto& o : out.items) if (waits || wheel(o)) std::replace(o.links.begin(), o.links.end(), it.id, c.id); for (auto& o : more) if (waits) std::replace(o.links.begin(), o.links.end(), it.id, c.id); more.push_back(std::move(c));
    }
    Item burst = part(relay->ref); burst.parent = it.parent; burst.links = it.links; burst.motion.kind = Motion::Steps; burst.motion.waits = true; burst.motion.after = Motion::Stay; for (int id : {d.effect, d.sound}) if (const Effect* e = id ? effectOf(id) : nullptr; e && !e->lasts && id != OWN) burst.motion.steps.push_back(stride(Stride::Effect, {}, 0, 0, float(id))); burst.motion.steps.push_back(stride(Stride::Wait, {}, .05f));
    it.motion = {}; it.motion.kind = Motion::Steps; it.motion.waits = true; it.motion.after = Motion::Stay; auto& s = it.motion.steps; s.push_back(stride(Stride::Signal, {}, 0)); it.links = {burst.id};
    if (d.kind == Deed::Hit) { for (auto& q : answer(d.how)) s.push_back(q); again_.insert(it.id); again_.insert(burst.id); }
    else { if (d.kind == Deed::Collect) s.push_back(stride(Stride::Move, {0, .7f}, .14f, 0, .15f, 0, 1)); s.push_back(stride(Stride::Jump, {0, 3000}, 0)); if (d.lums && gifts) gives_[it.id] = d.lums; if (d.kind == Deed::Break && d.hits > 1) tough_[it.id] = d.hits - 1; }
    Item by = part(d.kind == Deed::Collect ? touch->ref : hit->ref); by.parent = it.id; by.links = {it.id}; by.angle = it.angle; const float rim = d.kind == Deed::Collect ? .1f : .3f; by.scale = {std::fabs(it.scale.x) / 2 + rim, std::fabs(it.scale.y) / 2 + rim}; /* not set off from above (triggerOnCrush): players would bounce off it and could not stand on it */
    more.push_back(std::move(burst)); more.push_back(std::move(by));
  }
  for (auto& m : more) out.items.push_back(std::move(m)); return true;
}

const Item* Cook::wakesUp(const Item& intro, const Level& l) const {
  auto box = [&](const Item& by) -> const Item* { for (int id : by.links) if (const Item* k = l.find(id)) if (const Entry* e = k->ground ? nullptr : catalog_.find(k->ref); e && chest(e->file)) return k; return nullptr; };
  if (const Item* k = box(intro)) return k; for (auto& by : l.items) if (by.id != intro.id && std::find(by.links.begin(), by.links.end(), intro.id) != by.links.end()) if (const Item* k = box(by)) return k; return nullptr;
}
/** A chest with an intro is set off by that, and by nothing that sets off the intro too. The switch the game puts between them is made for each intro, so one that is there already only passes things on. */
bool Cook::introduce(const Level& l, Level& out) {
  auto file = [&](const Item& i) { const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); return e ? e->file : std::string(); }; std::map<int, int> who; for (auto& i : l.items) if (intro(file(i))) if (const Item* c = wakesUp(i, l)) who[i.id] = c->id; if (who.empty()) return false;
  const Entry* relay = catalog_.kind("/trigger_relay.tpl"); out = l; for (auto& o : out.items) { if (auto w = who.find(o.id); w != who.end()) { o.links = {w->second}; continue; } for (auto& [i, c] : who) if (std::find(o.links.begin(), o.links.end(), i) != o.links.end()) { std::erase(o.links, c); if (relay && file(o).ends_with("/sequenceswitch.tpl")) { o.ref = relay->ref; o.settings.clear(); } } } return true;
}
/** Another name for something a template speaks of: the name itself, and its number. */
static void rename(Bytes& b, const std::string& was, const std::string& is) {
  auto four = [](uint32_t v) { return Bytes{uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)}; }; auto swap = [&](const Bytes& from, const Bytes& to) { for (auto at = std::search(b.begin(), b.end(), from.begin(), from.end()); at != b.end();) { const size_t k = size_t(at - b.begin()); b.erase(at, at + ptrdiff_t(from.size())); b.insert(b.begin() + ptrdiff_t(k), to.begin(), to.end()); at = std::search(b.begin() + ptrdiff_t(k + to.size()), b.end(), from.begin(), from.end()); } };
  auto text = [&](const std::string& s) { Bytes t = four(uint32_t(s.size())); t.insert(t.end(), s.begin(), s.end()); return t; }; swap(text(was), text(is)); swap(four(stringId(was)), four(stringId(is)));
}

/** The same for a movement made of steps. */
Value Cook::steps(const Item& i, Value m) {
  const Value* tone = i.setting(TONE); if (i.motion.effects()) equip(m, i.motion, tone ? tone->str() : ""); Value* c = component(m, MOTION); const Motion& q = i.motion; Value& t = c->at("instanceTemplate"); Value set = t["instructionSets"][0], names = c->at("instructionSets")[0]; const Value step = set["instructions"][0], name = names["instructions"][0]; std::vector<Value> go, called;
  auto plain = [&](const char* kind, float seconds) { return Value::object({{"$class", kind}, {"duration", seconds}, {"name", step["name"]}}); };
  auto add = [&](Value v, const char* as) { Value n = name; n.at("$class") = as; go.push_back(std::move(v)); called.push_back(std::move(n)); };
  for (auto& l : q.round()) {
    const Stride& s = l.s;
    if (s.kind == Stride::Wait) add(plain("44e6779d", s.seconds), "b5e28870");
    else if (s.kind == Stride::Jump) { Value v = plain("647a2951", 0); v.at("position") = triple(l.b.at); v.at("resetAngle") = l.b.turn == 0 && l.a.turn != 0 ? 1 : 0; add(std::move(v), "e51c181"); if (const float more = l.b.size - l.a.size; more != 0) { v = step; for (const char* k : {"duration", "startDuration", "endDuration", "angle"}) v.at(k) = 0; v.at("movement") = triple({}); v.at("scaleMultiplier") = pair({more, more}); add(std::move(v), "c32163ac"); } }
    else if (s.kind == Stride::Signal) { if (auto g = gives_.find(i.id); g != gives_.end()) { Value v = plain("a6179c86", 0); v.at("event") = Value::object({{"$class", "3179ccfc"}, {"sender", 0}, {"numRewards", g->second}, {"autoPickup", 1}, {"ejectionRandomForce", 100}, {"ejectionRandomAngle", 6.2831853f}, {"ejectionDuration", 0}, {"ejectionForce", 200}, {"ejectionGravityAngle", 0}, {"isRed", 0}}); for (const char* k : {"triggerSelf", "triggerChildren", "triggerBoundChildren", "triggerGameManager", "triggerBroadcast"}) v.at(k) = 0; add(std::move(v), "681f310b"); } Value v = plain("a6179c86", 0); v.at("event") = Value::object({{"$class", "500d33ce"}, {"sender", 0}, {"activated", 1}, {"activator", 0}}); v.at("triggerSelf") = 0; v.at("triggerChildren") = 1; v.at("triggerBoundChildren") = 0; v.at("triggerGameManager") = 0; v.at("triggerBroadcast") = 0; add(std::move(v), "681f310b"); }
    else if (s.kind == Stride::Effect) { if (!effectOf(int(std::round(s.size)))) continue; Value v = plain("bc2071d6", 0); v.at("fx") = fxName(int(std::round(s.size))); v.at("stop") = s.in > .5f ? 1 : 0; Value n = name; n.at("$class") = "4927cb67"; n.at("target") = Value::object({{"levels", Value::array()}, {"id", ""}, {"absolute", 0}});
      if (effectOf(int(std::round(s.size)))->lasts && s.in <= .5f) { Value end = v; end.at("stop") = 1; go.push_back(std::move(end)); called.push_back(n); } // else each round would light another one on top
      go.push_back(std::move(v)); called.push_back(std::move(n)); }
    else if (s.kind == Stride::Shake) { // it goes across the way it moves, and always moves: a hair's breadth there and back
      const float reach = s.to.length(); if (reach < .0001f) { add(plain("44e6779d", s.seconds), "b5e28870"); continue; } const Vec2 way = (s.to * (1 / reach)).turned(-1.5707963f) * .00002f; const bool up = std::fabs(s.to.x) < reach * .001f && s.to.y > 0;
      for (int k = 0; k < (up ? 1 : 2); k++) { Value v = step; for (const char* z : {"startDuration", "endDuration", "startSpeed", "endSpeed", "angle"}) v.at(z) = 0; v.at("$class") = "2d3e7d44"; v.at("duration") = up ? s.seconds : s.seconds / 2; v.at("movement") = triple(up ? Vec2{} : k ? way * -1 : way); v.at("amplitude") = k ? -reach : reach; v.at("cycleCount") = up ? Motion::shakes(s) : Motion::shakes(s) / 2; v.at("cycleOffset") = 0; add(std::move(v), "541409d3"); }
    }
    else {
      Value v = step; v.at("duration") = s.seconds; v.at("startDuration") = s.in * s.seconds / 2; v.at("endDuration") = s.out * s.seconds / 2; v.at("angle") = 0;
      if (s.kind == Stride::Circle) { v.at("$class") = "63707ac1"; v.erase("movement"); v.at("pivot") = triple(s.to - l.a.at); v.at("cycleCount") = s.turn / 360; add(std::move(v), "2519e5b8"); }
      else { v.at("angle") = (l.b.turn - l.a.turn) / 360 * 6.2831853f; v.at("movement") = triple(l.b.at - l.a.at); if (const float more = l.b.size - l.a.size; more != 0) v.at("scaleMultiplier") = pair({more, more}); /* it is added, whatever the name says */ add(std::move(v), "c32163ac"); }
    }
  }
  if (q.waits && !q.loops() && !again_.count(i.id)) add(plain("44e6779d", FOR_GOOD), "b5e28870");
  set.at("instructions") = Value::array(std::move(go)); names.at("instructions") = Value::array(std::move(called)); set.at("iterationCount") = q.loops() ? 0 : 1; set.at("triggable") = q.waits ? 1 : 0;
  std::vector<Value> sets{set}, called_{names};
  if (auto n = tough_.find(i.id); n != tough_.end()) { // the game goes on to the next set each time it is set off, and hears nothing while one plays
    Item k = i; k.id = 0; k.motion.steps = answer(0); k.motion.after = Motion::Stay; again_.insert(0); Value one = steps(k, actor(MOVER, "", {})); again_.erase(0); if (const Value* o = one.isNull() ? nullptr : component(one, MOTION)) { sets.insert(sets.begin(), size_t(n->second), (*o)["instanceTemplate"]["instructionSets"][0]); called_.insert(called_.begin(), size_t(n->second), (*o)["instructionSets"][0]); }
  }
  t.at("instructionSets") = Value::array(std::move(sets)); t.at("sync") = q.waits ? 0 : 1; t.at("metronome") = 2;
  c->at("instructionSets") = Value::array(std::move(called_)); c->at("autoStart") = q.waits ? 0 : 1; c->at("syncOffset") = q.waits ? 0 : q.offset;
  return m;
}

static constexpr const char* CHEER_EXIT = "exitritualmanager_incinematic";
std::vector<std::string> Cook::tones(const Level& l) {
  std::vector<std::string> all; auto add = [&](const std::string& s) { if (!pack::soundFile(s).empty() && std::find(all.begin(), all.end(), s) == all.end()) all.push_back(s); }; add(l.music); for (auto& i : l.items) for (const char* k : {SONG, TONE}) if (const Value* v = i.setting(k)) add(v->str()); return all;
}
Bytes Cook::songSet(const std::string& sound, double seconds, unsigned tune) { // after the set of the plant boss, the plainest the game has
  Bytes b; auto u = [&](std::initializer_list<uint32_t> l) { for (uint32_t v : l) for (int k = 24; k >= 0; k -= 8) b.push_back(uint8_t(v >> k)); }; auto s = [&](const std::string& t) { u({uint32_t(t.size())}); b.insert(b.end(), t.begin(), t.end()); }; const size_t cut = sound.rfind('/') + 1; const uint32_t part = stringId(sound), bars = uint32_t(std::max(1., std::round(seconds / 2))); // at 120 beats a minute, as most songs of the game
  u({1, 236 + 204 + 168 + 100 + 92 + 3 * 4, 0x1b857bce, 236, 0, 0, 0, 0, 0, 0, 0, 1, 0xee6355d8, 204, 20, 1, 168, part}); s(sound.substr(0, cut)); s(sound.substr(cut)); u({part, 0, bars, 4, 1, 124, 1, 0xa7def63f, 100, tune, 1, 0x6818bd48, 92, NOBODY, 0, 0, 0, part, 0, 0, 0, 1, 0, 0, 0, 0, 2, 0}); return b;
}
bool Cook::point(Value& t, const Bytes& b) {
  uint64_t h = 14695981039346656037ull; for (uint8_t c : b) h = (h ^ c) * 1099511628211ull; char name[32]; snprintf(name, 32, "t_%016llx.tpl", static_cast<unsigned long long>(h));
  files_.emplace(name, b); t.at("LUA") = Value::object({{"dir", DIR}, {"file", name}}); return true;
}
/** Numbers of a template are changed in place, so what we cannot read of it stays as it is. */
void Cook::retune(Value& t, const Item& i) {
  if (std::none_of(i.settings.begin(), i.settings.end(), [](auto& s) { return s.first[0] == '~'; })) return; const Catalog::Recipe* r = catalog_.recipe(i.ref); if (!r) return; Bytes b = r->file; bool any = false;
  for (auto& [where, v] : i.settings) {
    if (where[0] != '~' || !(v.isNumber() || v.type() == Value::Bool)) continue; auto m = r->parts.marks.find(where.substr(1)); const Value* was = catalog_.stock(i.ref, where); if (m == r->parts.marks.end() || !was || !(was->isNumber() || was->type() == Value::Bool)) continue;
    const double n = v.num(), old = was->num(); if (!std::isfinite(n) || std::fabs(n) > most(old) || std::fabs(old) > 1e9) continue; using M = SceneCodec::Mark; uint32_t u; if (m->second.as == M::Float) { const float f = float(n); memcpy(&u, &f, 4); } else { const double w = std::round(n); if (w < 0 && m->second.as != M::Signed) continue; if (m->second.as == M::Byte && w > (old > 1 ? 255 : 1)) continue; if (m->second.as == M::Short && w > 65535) continue; u = w < 0 ? uint32_t(int32_t(w)) : uint32_t(w); }
    const size_t wide = m->second.as == M::Byte ? 1 : m->second.as == M::Short ? 2 : 4; for (size_t k = 0; k < wide; k++) b[m->second.at + k] = uint8_t(u >> (8 * (wide - 1 - k))); any = true;
  }
  if (any && b != r->file) point(t, b);
}
/** Its template says which Teensy the cutscene frees, which the game turns into lums, and by name which exit opens after it. The number of lums goes along with the Teensy, see onCheer in bridge.cpp. */
void Cook::celebrate(Value& t, const Item& i, bool ends, bool others) {
  const Value* n = i.setting(CHEER_LUMS); const bool own = cheers, away = !ends && others; if (!own && !away) return; Bytes b; if (!source(t, b)) return;
  auto word = [&](size_t at) { return uint32_t(b[at]) << 24 | b[at + 1] << 16 | b[at + 2] << 8 | b[at + 3]; }; auto put = [&](size_t at, uint32_t v) { for (int k = 0; k < 4; k++) b[at + k] = uint8_t(v >> (24 - 8 * k)); };
  if (own) for (size_t p = 0; p + 16 <= b.size(); p++) if (word(p) == 0x7e1cf611 && word(p + 12) < 100) { put(p + 12, 0x10000000u | uint32_t((n && n->isNumber() ? std::clamp(n->i(), 0, CHEER_MOST) : CHEER_STOCK)) << 8 | word(p + 12)); break; }
  if (away) { // the exit belongs to another one in this level: this one asks for a name nobody has
    const std::string exit = CHEER_EXIT; std::string none = "no_" + liveName(i.id) + "_"; none.resize(exit.size(), 'x'); const auto at = std::search(b.begin(), b.end(), exit.begin(), exit.end()); if (at != b.end()) { std::copy(none.begin(), none.end(), at); for (size_t p = size_t(at - b.begin()); p + 4 <= b.size(); p++) if (word(p) == stringId(exit)) { put(p, stringId(none)); break; } }
  }
  point(t, b);
}
bool Cook::delays(const Entry& e) { return e.family && (!strcmp(e.family, "Trigger") || !strcmp(e.family, "Relay")); }
/** A recording of a song: its first long one. A set of songs lists its recordings by number, and then for each tune which of them it plays. */
std::string Cook::recording(const Song& s) {
  constexpr uint32_t ASKS = 0x8964ecd0, TUNES[] = {0xa7def63f, 0x0d375bb7}; Bytes b; auto u = [&](size_t k) { return k + 4 > b.size() ? 0u : uint32_t(b[k]) << 24 | uint32_t(b[k + 1]) << 16 | uint32_t(b[k + 2]) << 8 | b[k + 3]; }; auto one = [&](size_t k) { const uint32_t v = u(k); return v == TUNES[0] || v == TUNES[1]; };
  auto open = [&](const char* ref) { const Value* e = catalog_.example(ref); return e && !(*e)["SCENE"].isObject() && catalog_.read((*e)["LUA"]["dir"].str() + (*e)["LUA"]["file"].str(), b); };
  uint32_t tune = s.tune; if (!tune) { if (!open(s.trigger)) return {}; for (size_t k = 0; k + 24 <= b.size() && !tune; k++) if (u(k) == ASKS) tune = u(k + 20); } if (!tune || !open(s.tree)) return {};
  std::map<uint32_t, std::string> parts; const std::string all(b.begin(), b.end());
  for (size_t k = all.find("sound/"); k != std::string::npos; k = all.find("sound/", k + 4)) { if (k < 8) continue; const size_t dir = u(k - 4), name = dir < 200 ? u(k + dir) : 200; if (name >= 200 || k + dir + 4 + name > all.size()) continue; const std::string f = all.substr(k, dir) + all.substr(k + dir + 4, name); if (const uint32_t id = u(k - 8); id > 0xffff && id != NOBODY && f.ends_with(".wav")) parts.emplace(id, f); }
  size_t at = 0; for (size_t k = 8; k + 4 <= b.size() && !at; k++) if (u(k) == tune && one(k - 8)) at = k; if (!at) return {};
  std::string best; double most = 0; std::set<std::string> seen; for (size_t k = at + 4; k + 4 <= b.size() && most < 5 && seen.size() < 12 && !(one(k) && u(k + 4) < 300); k += 4) if (auto p = parts.find(u(k)); p != parts.end() && seen.insert(p->second).second) if (const double t = seconds(p->second); t > most) most = t, best = p->second;
  return best;
}
/** How long a recording of the game is. They are all alike: two channels, 16 bits, 48000 a second. */
double Cook::seconds(const std::string& file) { Bytes b; return catalog_.read(file, b) ? std::max(0., double(b.size()) - 76) / 192000 : 0; }
/** What plays as the sound of an asset: one of them, that of a sound zone of the game, given by its file, or a song of the game, after "song:". Only good until the next call. */
const Pack* Cook::voice(const std::string& tone) {
  static Pack zone; if (tone.starts_with("song:")) { for (auto& s : SONGS) if (tone.compare(5, std::string::npos, s.id) == 0) { static std::map<std::string, std::string> known; auto [k, fresh] = known.try_emplace(s.id); if (fresh) k->second = recording(s); if (k->second.empty()) return nullptr; zone.things = {PackThing{}}; zone.things[0].kind = 'M'; zone.things[0].file = k->second; return &zone; } return nullptr; }
  if (!tone.ends_with(".tpl")) return catalog_.tone(tone); Bytes b; if (!catalog_.read(tone, b)) return nullptr; const std::string all(b.begin(), b.end()); // few of these files can be read as a whole, but all name one sound
  const size_t end = all.find(".wav"), dir = all.find("sound/"); if (end == std::string::npos || dir == std::string::npos || dir < 4 || dir > end) return nullptr; const size_t cut = dir + uint8_t(all[dir - 1]), name = cut + 4; if (name >= end) return nullptr;
  zone.things = {PackThing{}}; zone.things[0].kind = 'M'; zone.things[0].file = all.substr(dir, cut - dir) + all.substr(name, end + 4 - name); return &zone;
}
/** Particles and sounds only play on a thing whose template has them, so each set of them makes a mover of its own. */
void Cook::equip(Value& m, const Motion& q, const std::string& tone) {
  std::set<int> want; for (auto& s : q.steps) if (s.kind == Stride::Effect) if (const int id = int(std::round(s.size)); effectOf(id) && (id != OWN || voice(tone))) want.insert(id); if (want.empty()) return;
  std::string key; for (int id : want) key += std::to_string(id) + (id == OWN ? tone : "") + ","; auto kit = kits_.find(key);
  if (kit == kits_.end()) {
    Bytes b; Value t; const std::string base = m["LUA"]["dir"].str() + m["LUA"]["file"].str(); if (!catalog_.read(base, b) || !catalog_.codec().readTemplate(b, t)) return; double size = t["$size"].num();
    Value control, bank, sound; auto part = [](Value& v, const char* c) { for (auto& x : v.at("actor").at("COMPONENTS").items()) if (x["$class"].str() == c) return &x; return static_cast<Value*>(nullptr); };
    for (int id : want) {
      const Effect& e = *effectOf(id); Value v; if (!catalog_.read(e.file, b) || !catalog_.codec().readTemplate(b, v)) continue; Value *c = part(v, "e355c68"), *p = part(v, "c61d05"), *s = part(v, "d94d6c53"); if (!c) continue; size += v["$size"].num();
      for (auto& x : c->at("fxControlList").items()) if (uint32_t(x["name"].num()) == e.control) {
        Value own = x; own.at("name") = fxName(id); uint32_t n = 0; // names of its own, as two effects may use the same
        auto take = [&](const char* list, Value* from, const char* in, Value& to) { std::vector<Value> kept; if (from) for (auto& k : x[list].items()) for (auto& y : from->at(in).items()) if (y["name"].num() == k.num()) { Value z = y; z.at("name") = fxName(id) + ++n; if (id == OWN) sounds(z, *voice(tone), -8); if (to.isNull()) { to = *from; to.at(in) = Value::array(); } to.at(in).items().push_back(std::move(z)); kept.push_back(fxName(id) + n); break; } own.at(list) = Value::array(std::move(kept)); };
        take("particles", p, "Fx", bank); take("sounds", s, "soundList", sound); if (control.isNull()) { control = *c; control.at("fxControlList") = Value::array(); } control.at("fxControlList").items().push_back(std::move(own)); break;
      }
    }
    if (control.isNull()) return; auto& parts = t.at("actor").at("COMPONENTS").items(); std::string has = "c"; parts.push_back(std::move(control)); if (!bank.isNull()) has += "p", parts.push_back(std::move(bank)); if (!sound.isNull()) has += "s", parts.push_back(std::move(sound)); t.at("$size") = size;
    if (!catalog_.codec().writeTemplate(t, b)) return; Value at = Value::object(); point(at, b); kit = kits_.emplace(key, has + at["LUA"]["file"].str()).first;
  }
  const std::string& k = kit->second; const size_t name = k.find("t_"); m.at("LUA") = Value::object({{"dir", DIR}, {"file", k.substr(name)}}); auto& parts = m.at("COMPONENTS").items(); auto has = [&](char c) { return k.find(c) < name; };
  parts.push_back(Value::object({{"$class", "8d4fffb6"}, {"triggerFx", NOBODY}, {"defaultFx", NOBODY}, {"allowBusMixEvents", 0}, {"allowMusicEvents", 0}}));
  if (has('p')) parts.push_back(Value::object({{"$class", "966b519d"}, {"PrimitiveParameters", Value::object({{"colorFactor", Value::array({1, 1, 1, 1})}, {"FrontLightBrightness", 0}, {"FrontLightContrast", 1}, {"BackLightBrightness", 0}, {"BackLightContrast", 1}, {"colorFog", Value::array({0, 0, 0, 0})}, {"DynamicFogFactor", 1}, {"useStaticFog", 0}, {"RenderInReflections", 1}, {"gfxOccludeInfo", 0}})}, {"colorComputerTagId", 0}, {"renderInTarget", 0}, {"disableLight", 0}, {"disableShadow", -1}, {"depthOffset", 0}}));
  if (has('s')) parts.push_back(Value::object({{"$class", "7dd8643c"}, {"soundList", Value::array()}}));
}

bool Cook::source(const Value& t, Bytes& b) { const std::string file = t["LUA"]["file"].str(); if (auto f = files_.find(file); f != files_.end()) { b = f->second; return true; } return catalog_.read(t["LUA"]["dir"].str() + file, b); }
void Cook::delay(const Item& i, float by, std::vector<Value>& actors) {
  auto named = [&](const std::string& n) { for (auto& a : actors) if (a["USERFRIENDLY"].str() == n) return &a; return static_cast<Value*>(nullptr); }; auto part = [](Value& v, const char* c) { for (auto& x : v.at("actor").at("COMPONENTS").items()) if (x["$class"].str() == c) return &x; return static_cast<Value*>(nullptr); };
  constexpr const char* RELAY = "60b7dc1"; const std::string own = liveName(i.id); Value* t = named(own); Bytes b; Value v; if (!t) return; const Entry* e = catalog_.find(i.ref);
  if (e && !strcmp(e->family, "Relay")) { // it can wait by itself
    if (!source(*t, b) || !catalog_.codec().readTemplate(b, v)) return; Value* c = part(v, RELAY); if (!c) return; for (auto& r : c->at("relays").items()) r.at("delay") = by; if (catalog_.codec().writeTemplate(v, b)) point(*t, b); return;
  }
  const Entry* relay = catalog_.kind("/trigger_relay.tpl"); if (!relay) return; bool twin = true; if (const Value* c = component(*t, LINKS)) for (auto& k : (*c)["Children"].items()) twin &= k["Path"]["id"].str() != own + "o"; // that one only hears of it through the trigger
  for (const char* end : {"", "o", "p"}) {
    if (*end == 'o' && !twin) continue; Value* at = named(own + end); Value* c = at ? component(*at, LINKS) : nullptr; if (!c || c->at("Children").items().empty()) continue;
    std::vector<Value> events, heard; Value own_; const bool known = source(*at, b) && catalog_.codec().readTemplate(b, own_); const auto signal = [](uint32_t id) { return Value::object({{"$class", "f23941df"}, {"$size", 24}, {"sender", 0}, {"id", id}}); };
    if (known) for (auto& x : own_.at("actor").at("COMPONENTS").items()) for (const char* f : {"onEnterEvent", "onExitEvent"}) if (const Value* q = x.find(f); q && q->isObject()) events.push_back(*q);
    heard = events; if (events.size() == 2) { // a relay only looks at the class of what it hears, so on and off are the same to it. The trigger calls out two that are not, and the relay passes on what they stand for
      int n = 0; heard.clear(); const Value two[] = {Value::object({{"$class", "500d33ce"}, {"$size", 28}, {"sender", 0}, {"activated", 1}, {"activator", 0}}), signal(812432275u)}; for (auto& x : own_.at("actor").at("COMPONENTS").items()) for (const char* f : {"onEnterEvent", "onExitEvent"}) if (const Value* q = x.find(f); q && q->isObject()) { x.at(f) = two[n]; heard.push_back(two[n++]); }
      if (Bytes t2; own_.at("$size") = own_["$size"].num() + 64, catalog_.codec().writeTemplate(own_, t2)) point(*at, t2); else heard = events;
    }
    Value d = actor(relay->ref.c_str(), own + end + "d", i.centre(), i.z); if (d.isNull() || !source(d, b) || !catalog_.codec().readTemplate(b, v)) continue; Value *r = part(v, RELAY), *l = component(d, LINKS); if (!r || !l || !(*r)["relays"].size()) continue; const Value one = (*r)["relays"][0];
    if (events.empty()) { events.push_back(one["eventToListen"]); events.push_back(signal(812432275u)); heard = events; } // turns on, turns off
    std::vector<Value> all; for (size_t n = 0; n < events.size(); n++) { Value x = one; x.at("eventToListen") = heard[n]; x.at("eventToRelay") = events[n]; if (events[n]["$class"].str() == "f23941df") x.at("replaceSender") = 0; x.at("delay") = by; all.push_back(std::move(x)); }
    v.at("$size") = v["$size"].num() + 200. * double(all.size()); r->at("relays") = Value::array(std::move(all)); if (!catalog_.codec().writeTemplate(v, b)) continue; point(d, b);
    l->at("Children") = c->at("Children"); c->at("Children") = Value::array({Value::object({{"Path", path(own + end + "d")}, {"TagValues", Value::array()}})}); actors.push_back(std::move(d));
  }
}

static bool fades(const std::string& file) { return file.find("/trigger_fade_in_out.tpl") != std::string::npos || file.find("/trigger_fade_out.tpl") != std::string::npos; }
float Cook::wakes(const std::string& file) {
  static constexpr struct { const char* file; float reach; } WAKES[] = {
    {"/fallingcloud_block", 0}, {"/breakableground_", 0}, {"/platform_halflemon", 0}, {"/platformbean_x1.tpl", 0}, {"/rocketplatformhoriz.tpl", 0}, {"/peppermillblack_horizontal.tpl", 0}, {"/davinciplatform.tpl", 0},
    {"/djembeplatform.tpl", 9}, {"/components/chest.tpl", 9}, {"chest_chase.tpl", 3}, {"/bulb_platform_leaves.tpl", 6}, {"/switchplatformwood.tpl", 9}, {"/switchplatformspikes.tpl", 6}, {"/friendlyroot_babel.tpl", 9}, {"/firepatch.tpl", 20}, {"/flamespawner.tpl", 14}, {"/lavaroot.tpl", 12}, {"/fireball_launcher.tpl", 14}, {"/launcher_flyingsword.tpl", 14}, {"/bullet_launcher_", 14},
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
  const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); if (!e || e->kind != Entry::Object) return 0; return STAY.count(e->name) ? 2 : e->tested() ? 0 : 1;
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
  static constexpr struct { const char *file, *text; } SAY[] = {{"/prisonercage", "A teensy sits in it"}, {"/flyingprisonercage", "A teensy sits in it"}, {"/teensyrocket.tpl", "A teensy is tied to it"}, {"/bulbalums_bubbleprize.tpl", "It gives three lums. Link bubbles to choose"},
    {"/bulb_platform_leaves.tpl", "It opens two flowers. Link others to choose"}, {"/waterhand_bulb.tpl", "Three hands reach out of it"}, {"/spikyfood_waterolive.tpl", "It floats up in water"}, {"/babypiranha.tpl", "They swim in water, under the players"}, {"/bubbleprize_lumking.tpl", "Gives ten lums. Floats up near players"}, {"/pageportal", "!Link it to another portal (L)"}, {"/trigger_fade_in_out.tpl", "!Link it to walls or scenery it should hide (L)"}, {"/trigger_fade_out.tpl", "!Link it to walls or scenery it should hide (L)"}, {"/palritual.tpl", ""}, {"/forcefield", "!Link it to the enemies that keep it up (L)"}};
  for (auto& w : SAY) if (file.find(w.file) != std::string::npos) return *w.text ? w.text : nullptr;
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
bool Cook::calls(const std::string& file) { return file.ends_with("/trigger_box_automurphyactivation.tpl") || file.ends_with("/raymantomurphy_trigger_box_leavezone.tpl"); }
bool Cook::shapes(const std::string& file) { return file.ends_with("/raymantomurphy_trigger_box_once.tpl"); }
bool Cook::mounts(const std::string& file) { return file.ends_with("/shootercheckpoint_in.tpl"); }
bool Cook::paces(const std::string& file) { return file.ends_with("/shootercameramodifier.tpl"); }
bool Cook::flies(const std::string& file) { return file.find("/shooter/checkpoint/") != std::string::npos; }
bool Cook::murphy(const Level& l) const { if (l.goals.murphy) return true; const Entry* e = catalog_.kind("/trigger_box_automurphyactivation.tpl"); return e && std::any_of(l.items.begin(), l.items.end(), [&](const Item& i) { return !i.ground && i.ref == e->ref; }); }
/** Both kinds are the stock trigger for the zone Murphy leaves, which tells the whole game something each time a player gets in. */
/** The zone around the mosquitoes: how fast they fly on from there and how far away the camera is. */
void Cook::pace(const Item& i, Value& t) const {
  auto of = [&](const char* k, float or_) { const Value* s = i.setting(k); return s ? s->f() : or_; }; Value* c = component(t, "476de974"); if (!c || !c->find("camModifier")) return;
  c->at("camModifier").at("moveSpeed") = pair({std::clamp(of(FLY_X, FLIGHT), -30.f, 30.f), std::clamp(of(FLY_Y, 0), -30.f, 30.f)}); c->at("camModifier").at("zOffset") = std::clamp(of(FLY_BACK, FLY_FAR), 5.f, 60.f);
}
void Cook::tells(const Item& i, Value& t) {
  if (const Entry* e = catalog_.find(i.ref); e && e->file.ends_with("/trigger_darkrayman.tpl")) { // it works each time someone gets in. To send him away it calls for him with a time that cannot be, see onDarkHears in bridge.cpp, and also when a trigger sets it off
    if (Value* c = component(t, "5e302a40"); c && !i.setting("5e302a40/mode")) c->at("mode") = 4; if (!i.setting(LEAVES)) return; Value own; Bytes b; if (!source(t, b) || !catalog_.codec().readTemplate(b, own)) return;
    for (auto& c : own.at("actor").at("COMPONENTS").items()) if (c["$class"].str() == "ed9d88d") c.at("onEnterEvent").at("activateDelaySec") = -1, c.at("triggerable") = 1; if (catalog_.codec().writeTemplate(own, b)) point(t, b); return;
  }
  if (const Entry* e = catalog_.find(i.ref); e && mounts(e->file)) t.at("POS2D") = pair({i.pos.x, i.pos.y - 2.1f}); // they wait that far above their object
  const Entry *e = catalog_.find(i.ref), *base = catalog_.kind("/raymantomurphy_trigger_box_leavezone.tpl"); if (!e || !base || !(calls(e->file) || shapes(e->file))) return;
  Value v = actor(base->ref.c_str(), liveName(i.id), i.pos, i.z), own; Bytes b; if (v.isNull() || !source(v, b) || !catalog_.codec().readTemplate(b, own)) return; for (const char* k : {"SCALE", "ANGLE", "parentBind"}) v.at(k) = t[k]; v.at("xFLIPPED") = 0;
  if (Value* c = component(v, "28c01093")) { c->at("localOffset") = pair({}); c->at("localScale") = pair({1, 1}); } if (Value* c = component(v, "5e302a40")) c->at("mode") = 4;
  const Value* s = i.setting(FORM); const Value say = shapes(e->file) ? Value::object({{"$class", "ac63a7a3"}, {"$size", 20}, {"sender", 0}, {"mode", s ? int(s->f()) : 2}}) : Value::object({{"$class", "f9ad72c0"}, {"$size", 28}, {"sender", 0}, {"enter", i.ref == base->ref ? 0 : 1}, {"unswapDRCPlayerIfSwapped", 0}, {"autoMurphy", 1}});
  for (auto& c : own.at("actor").at("COMPONENTS").items()) if (c["$class"].str() == "ed9d88d") c.at("onEnterEvent") = say; if (catalog_.codec().writeTemplate(own, b)) point(v, b), t = std::move(v);
}
bool Cook::bumps(const Item& i) const { if (i.ground) return false; const Entry* e = catalog_.find(i.ref); const Value* ex = e && e->file.find("bumper") != std::string::npos ? catalog_.example(i.ref) : nullptr; return ex && peek(*ex, "8e86201a/useTargetActorScenePosZ"); }
/** Every bumper can throw players to another object, but most have no part that holds a link. They get the one of the mushroom. */
void Cook::throws(const Item& i, const Level& l, Value& t) {
  if (!bumps(i)) return; auto there = [&](int id) { const Item* to = id == i.id ? nullptr : l.find(id); return to && !to->ground; }; const auto to = std::find_if(i.links.begin(), i.links.end(), there); if (to == i.links.end()) return;
  if (Value* c = component(t, "8e86201a")) c->at("useTargetActorScenePosZ") = 0; // or it goes by the depth of the scene the spot is in, which is the whole level here
  if (component(t, LINKS)) return; const Entry* like = nullptr; for (auto& e : catalog_.entries()) if (e.file.ends_with("/champibumper_back.tpl")) { like = &e; break; } const Value* ex = like ? catalog_.example(like->ref) : nullptr; if (!ex) return;
  Value own, from, part, link; Bytes b; if (!source(t, b) || !catalog_.codec().readTemplate(b, own) || !catalog_.read(like->file, b) || !catalog_.codec().readTemplate(b, from)) return;
  for (auto& c : from.at("actor").at("COMPONENTS").items()) if (c["$class"].str() == "642599b5") part = c; for (auto& c : (*ex)["COMPONENTS"].items()) if (c["$class"].str() == LINKS) link = c; if (part.isNull() || link.isNull()) return;
  own.at("actor").at("COMPONENTS").items().push_back(std::move(part)); if (!catalog_.codec().writeTemplate(own, b)) return; point(t, b);
  link.at("Children") = Value::array({Value::object({{"Path", path(liveName(*to))}, {"TagValues", Value::array()}})}); t.at("COMPONENTS").items().push_back(std::move(link));
}
bool Cook::wheel(const std::string& file) { return file.ends_with("/gyrocontroller.tpl"); }
bool Cook::critter(const Value& example) { const Value* all = example.find("COMPONENTS"); return all && std::any_of(all->items().begin(), all->items().end(), [](const Value& c) { return c["$class"].str() == "68da00b7"; }); }

/** The invisible point a rope that is linked to nothing is tied to; null for other things. */
/** The same parts as those of Gallery::scene, around the frame. */
std::vector<std::pair<Vec2, Value>> Cook::portrait(const Item& i, bool play) {
  const std::string home = "world/home/", in = home + "paintings_and_notifications/"; std::vector<std::pair<Vec2, Value>> out; const Vec2 k{std::fabs(i.scale.x) / WIDE, std::fabs(i.scale.y) / TALL}; const float even = std::min(k.x, k.y);
  auto get = [&](const std::string& scene, const char* name) { const Value* s = catalog_.scene(scene); if (s) for (auto& a : (*s)["ACTORS"].items()) if (a["USERFRIENDLY"].str() == name) return a; return Value(); };
  auto place = [&](const Value& a) { return Vec2{a["POS2D"][0].f(), a["POS2D"][1].f()}; };
  auto put = [&](Value a, const std::string& name, Vec2 at, Vec2 size, float z, float turn) { at = Vec2{at.x * (i.flip ? -1.f : 1.f), at.y}.turned(i.angle); a.at("USERFRIENDLY") = (play ? liveName(i.id) + "_" : "painted" + std::to_string(i.id) + "_") + name; a.at("POS2D") = pair(i.pos + at); a.at("SCALE") = pair(size); a.at("RELATIVEZ") = i.z + z; a.at("ANGLE") = turn; a.at("parentBind") = Value(); out.push_back({at, std::move(a)}); };
  const std::string one = in + "painting_levels/painting_deadland.isc"; Value picture = get(one, "painting"), shade = get(one, "focus"), frame = get(one, "frame_horizontal"), row = get(one, "difficulty"); if (picture.isNull() || shade.isNull() || frame.isNull()) return {};
  const Value* v = i.setting(LEADS); auto known = v ? portraits.find(v->str()) : portraits.end(); const std::string key = known == portraits.end() ? blank : known->second.key; const int hard = known == portraits.end() ? 0 : std::clamp(known->second.hard, 0, 5);
  const Vec2 middle = place(frame), rim = place(picture) - middle;
  if (Value* c = component(picture, "7b48a9ae"); c && !key.empty()) { Value& from = c->at("material").at("textureSet").at("diffuse"); from.at("dir") = "world/leveleditor/"; from.at("file") = key + ".tga"; }
  change(picture, i, catalog_); put(picture, "picture", {rim.x * k.x, rim.y * k.y}, {4.55f * k.x, 2.95f * k.y}, -.01f, i.angle);
  { const Vec2 at = place(shade) - middle; put(shade, "shade", {at.x * k.x, at.y * k.y}, {shade["SCALE"][0].f() * k.x, shade["SCALE"][1].f() * WIDE / 5.7f * k.y}, -.001f, shade["ANGLE"].f() + i.angle); }
  if (hard) if (Value skull = get(in + "dlc/dlcadventure.isc", "framesdifficultyindicator"); !skull.isNull()) { change(skull, i, catalog_); const float low = row.isNull() ? -1.7f : place(row).y - middle.y; for (int n = 0; n < hard; n++) put(skull, "skull" + std::to_string(n), {(float(n) - float(hard - 1) / 2) * .61f * even + rim.x * k.x, low * k.y}, {.6f * even, .6f * even}, .01f, i.angle); }
  if (!play) return out;
  Value node = get(in + "painting_costumes/costumes.isc", "node_h"), door = get(home + "level/challenge/challenge.isc", "homedoorznowalk"); Value *kids = node.isNull() ? nullptr : component(node, LINKS), *way = node.isNull() ? nullptr : component(node, "683bef32"), *text = node.isNull() ? nullptr : component(node, "5732e6d6"); if (door.isNull() || !kids || !way || !text || !(*kids)["Children"].size()) return out;
  Value link = (*kids)["Children"][0]; link.at("Path").at("id") = liveName(i.id) + "_shade"; kids->at("Children") = Value::array({link}); if (Value* c = component(door, LINKS)) c->at("Children") = Value::array();
  for (Value* a : {&node, &door}) if (Value* c = component(*a, "a68df4a2")) c->at("channelID") = stringId("leveleditor painting " + std::to_string(i.id));
  way->at("doorOffset") = pair({0, ABOVE * k.y}); text->at("highlightText") = 0xffffffffu;
  put(node, "node", {0, -ABOVE * k.y}, {1, 1}, 0, 0); put(door, "exit", {0, -ABOVE * k.y}, {door["SCALE"][0].f(), door["SCALE"][1].f()}, 0, 0); return out;
}
Value Cook::ropePoint(Value& t, const Item& i, const std::string& name) {
  const Entry* e = catalog_.find(i.ref); Value* c = component(t, LINKS); if (!e || !c || !rope(e->file)) return {};
  if (point_.empty()) for (auto& p : catalog_.entries()) if (p.file.ends_with("logicactor/bouncetarget.tpl")) { point_ = p.ref; break; }
  Vec2 p = ropeEnd(i, e->file); Value end = actor(point_.c_str(), name, i.pos + Vec2{p.x * i.scale.x * (i.flip ? -1.f : 1.f), p.y * i.scale.y}.turned(i.angle), i.z); if (end.isNull()) return end;
  c->at("Children") = Value::array({Value::object({{"Path", path(name)}, {"TagValues", Value::array({Value::object({{"Tag", 1877961231u}, {"Value", ""}})})}})}); return end;
}

bool Cook::level(const Level& l, bool play, const Vec2* from, Bytes& out, const std::string& mood) {
  if (play && !acted_) { if (Level more; enact(l, more)) { acted_ = true; const bool good = level(more, play, from, out, mood); acted_ = false; return good; } }
  // The sound of a trigger or relay is a thing of its own, which it sets off with the rest: a movement that only makes that sound.
  auto loud = [&](const Item& i) { const Value* v = i.ground ? nullptr : i.setting(TONE); const Entry* e = v ? catalog_.find(i.ref) : nullptr; return e && e->family && (!strcmp(e->family, "Trigger") || !strcmp(e->family, "Relay")) && catalog_.tone(v->str()); };
  if (const Entry* relay = play ? catalog_.kind("/trigger_relay.tpl") : nullptr; relay && !heard_ && std::any_of(l.items.begin(), l.items.end(), loud)) {
    Level more = l; int id = 0; for (auto& i : l.items) id = std::max(id, i.id); for (auto& i : l.items) if (loud(i)) { Item s; s.id = ++id; s.ref = relay->ref; s.pos = i.pos; s.z = i.z; s.set(TONE, *i.setting(TONE)); s.motion.kind = Motion::Steps; s.motion.waits = true; s.motion.after = Motion::Stay; Stride hear; hear.kind = Stride::Effect; hear.size = float(OWN); hear.in = hear.out = 0; Stride rest; rest.kind = Stride::Wait; rest.seconds = .05f; s.motion.steps = {hear, rest}; more.items.push_back(std::move(s)); }
    int at = int(l.items.size()); for (size_t k = 0; k < l.items.size(); k++) if (loud(l.items[k])) { more.items[k].links.push_back(more.items[size_t(at++)].id); } heard_ = true; const bool good = level(more, play, from, out, mood); heard_ = false; return good;
  }
  if (play && !led_) { if (Level more; introduce(l, more)) { led_ = true; const bool good = level(more, play, from, out, mood); led_ = false; return good; } }
  signalled_.clear(); for (auto& i : l.items) if (i.motion.signals()) signalled_.insert(i.links.begin(), i.links.end());
  Value s = emptyScene(); auto &actors = s.at("ACTORS").items(), &friezes = s.at("FRISE").items(); missing_.clear(); songs_.clear();
  const Entry* startEntry = catalog_.named("Start"); bool started = false;
  // What a wheel turns hangs on an unseen middle of its own, and the wheel turns that. Things in one group turn as one.
  struct Turned { std::string by; Vec2 seat; bool grows = false; }; std::map<int, Turned> turned; std::vector<Value> middles; std::map<std::string, size_t> middle; std::map<int, std::vector<std::string>> turns;
  auto hang = [&](int id, float angle) { const Turned& q = turned.at(id); return Value::object({{"parentPath", path(q.by)}, {"offsetPos", triple(q.seat)}, {"offsetAngle", angle}, {"type", 0}, {"typeData", 0}, {"useParentFlip", 1}, {"useParentScale", q.grows ? 1 : 0}, {"useParentAlpha", 0}, {"useRelativeZ", 0}, {"removeWithParent", 0}}); };
  if (play) for (const Item& w : l.items) if (const Entry* e = w.ground ? nullptr : catalog_.find(w.ref); e && Cook::wheel(e->file)) for (int id : w.links) {
    const Item* to = l.find(id); if (!to || turned.count(id)) continue; std::vector<const Item*> all; for (auto& o : l.items) if (const Entry* k = catalog_.find(o.ref); (o.id == id || (to->group && o.group == to->group)) && !turned.count(o.id) && !(k && Cook::wheel(k->file))) all.push_back(&o);
    if (all.empty()) continue; Vec2 lo{1e9f, 1e9f}, hi{-1e9f, -1e9f}; auto take = [&](Vec2 p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)}; }; for (auto* o : all) { if (o->points.empty()) take(o->pos); for (auto& p : o->points) take(p.at); }
    const Vec2 at = all.size() == 1 ? all[0]->centre() : (lo + hi) * .5f; const std::string name = liveName(w.id) + "w" + std::to_string(middles.size()); Value v = actor(GROUP, name, at); if (v.isNull()) continue; v.at("SCENE") = emptyScene();
    middle[name] = middles.size(); middles.push_back(std::move(v)); turns[w.id].push_back(name); for (auto* o : all) turned[o->id] = {name, (o->ground ? at : o->pos) - at};
  }
  // A group that moves as one does the same, only that a mover carries its middle.
  std::map<int, int> rides; std::vector<Value> movers;
  if (play) for (const Item& w : l.items) if (w.motion.whole && w.motion.kind && !turned.count(w.id)) if (const auto all = l.crew(w); all.size() > 1) {
    const Vec2 at = l.pivot(w); Value m = mover(w, at), v = actor(GROUP, liveName(w.id) + "w" + std::to_string(middles.size()), at); if (m.isNull() || v.isNull()) continue; const std::string name = v["USERFRIENDLY"].str(); v.at("SCENE") = emptyScene();
    v.at("parentBind") = Value::object({{"parentPath", path(liveName(w.id) + "m")}, {"offsetPos", triple({})}, {"offsetAngle", 0}, {"type", 0}, {"typeData", 0}, {"useParentFlip", 1}, {"useParentScale", w.motion.resizes() ? 1 : 0}, {"useParentAlpha", 0}, {"useRelativeZ", 0}, {"removeWithParent", 0}});
    middle[name] = middles.size(); middles.push_back(std::move(v)); for (int id : all) if (!turned.count(id)) { const Item& o = *l.find(id); turned[id] = {name, (o.ground ? at : o.pos) - at, w.motion.resizes()}; rides[id] = w.id; } movers.push_back(std::move(m));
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
  auto stops = [&](const Item& i) { const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); return e && stop(e->file); };
  auto wayTo = [&](const Item& to) { // what a chest does on the way to this stop stands on the link that leads there
    std::vector<Value> tags; auto tag = [&](unsigned id, const char* v) { tags.push_back(Value::object({{"Tag", id}, {"Value", v}})); }; if (const Value* s = to.setting(WAY); s && s->i() > 0 && s->i() < WAY_COUNT) tag(WAY_TAG, WAYS[s->i()].tag);
    for (auto& p : PACES) if (const Value* s = to.setting(p.key); s && s->f() > 0 && s->f() < 1000) { char n[24]; snprintf(n, sizeof n, "%.2f", double(s->f())); tag(p.tag, n); } for (auto& q : TURNS) if (const Value* s = to.setting(q.key); s && s->i() == q.is) tag(q.tag, "true");
    return Value::array(std::move(tags)); };
  auto has = [](const std::string& s, const char* part) { return s.find(part) != std::string::npos; };
  auto refOf = [&](const char* end) { const Entry* found = nullptr; for (auto& e : catalog_.entries()) if (has(e.file, end) && (!found || e.tested())) found = &e; return found ? found->ref : std::string(); };
  // A chest that goes left has to face left, or the game turns it upside down. So it starts on the right side, and turns around just before the stop where its way does.
  std::map<std::pair<int, int>, bool> faces; std::map<int, bool> begins;
  auto wayOf = [&](const Item& s) { const Value* v = s.setting(WAY); return v && v->i() > 0 && v->i() < WAY_COUNT ? v->i() : 0; };
  if (play) for (auto& box : l.items) if (const Entry* e = box.ground ? nullptr : catalog_.find(box.ref); e && chest(e->file)) {
    std::set<int> seen; std::vector<std::pair<const Item*, bool>> todo{{&box, false}}; const bool there = box.setting(AT_FIRST) != nullptr; // the way to its first stop is none then
    for (size_t k = 0; k < todo.size(); k++) { const Item* a = todo[k].first; const bool was = todo[k].second; if (!seen.insert(a->id).second) continue;
      for (int id : a->links) if (const Item* b = l.find(id); b && stops(*b)) { const bool none = a == &box && (there || (b->pos - a->pos).length() < SAME_PLACE), left = none ? was : leftward(a->pos, b->pos, wayOf(*b), was); if (!none) { faces[{a->id, id}] = left; begins.try_emplace(box.id, left); } todo.push_back({b, left}); } }
  }
  auto lead = [&](const Item& a, const Item& b, Value& kid) {
    Value tags = wayTo(b); auto is = faces.find({a.id, b.id}); bool turns = false; if (is != faces.end()) for (int id : b.links) if (auto next = faces.find({b.id, id}); next != faces.end()) { turns = next->second != is->second; break; }
    const Value turn = Value::object({{"Tag", TURN_TAG}, {"Value", "true"}}); const Vec2 d = b.pos - a.pos; const float far_ = d.length();
    if (turns && plain(wayOf(b)) && far_ > 2 && !b.parent && !b.motion.kind && !a.parent && !a.motion.kind) if (Value k = actor(refOf("/chesttrajectorynode.tpl").c_str(), liveName(b.id) + "u" + std::to_string(a.id), b.pos - d * (1 / far_), b.z); !k.isNull()) if (Value* q = component(k, LINKS)) {
      Value more = Value::array(); for (auto& g : tags.items()) if (unsigned(g["Tag"].num()) != TURNS[4].tag) more.items().push_back(g); more.items().push_back(turn); k.at("SCALE") = pair(Vec2{1, 1}); k.at("ANGLE") = 0; k.at("xFLIPPED") = 0;
      q->at("Children") = Value::array({Value::object({{"Path", path(liveName(b.id))}, {"TagValues", std::move(more)}})}); kid.at("Path") = path(k["USERFRIENDLY"].str()); kid.at("TagValues") = std::move(tags); actors.push_back(std::move(k)); return;
    }
    if (turns) tags.items().push_back(turn); kid.at("TagValues") = std::move(tags);
  };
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
    for (int id : i.links) if (const Item* to = l.find(id)) { if (auto r = rides.find(id); r != rides.end() && (l.find(r->second)->motion.waits || halts)) add(liveName(r->second) + "m"); if (to->motion.kind && !turned.count(id) && (to->motion.waits || halts)) { add(liveName(id) + "m"); if (to->motion.shapes()) add(liveName(id) + "c"); } if (!to->ground) add(liveName(id)); if (stops(i) && stops(*to)) lead(i, *to, kids.back()); }
  };
  // Prize bubbles stay hidden until something hands them out: a bulb, a bush, or a trigger made for them. The usual trigger can't.
  auto file = [&](const Item& i) { const Entry* e = catalog_.find(i.ref); return e ? e->file : std::string(); };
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
  Vec2 seat; Held on; // of the thing at hand, from what it hangs on
  auto sat = [&](Vec2 by) { return triple(seat + on.seat(by)); };
  auto companions = [&](const Item& i, Value& t, const Value& bind) {
    std::string f = file(i); int n = 0;
    if (plant(f) && i.setting(IN_PLANT)) { // the plant that brings nothing itself, the cage on its end and the Teensy in there
      const std::string empty = refOf("/leafscrew_nospawn.tpl"), box = refOf("/leafscrew_prisonercage.tpl"); const Entry* bare = catalog_.find(empty); Value cage = actor(box.c_str(), liveName(i.id) + "b", i.pos + Vec2{0, -.8f * i.scale.y}, i.z + .015f), who = actor(refOf("/teensy.tpl").c_str(), liveName(i.id) + "t", i.pos + Vec2{-.2f * i.scale.x, -.9f * i.scale.y}, i.z + .015f); Value *a = component(t, LINKS), *b = cage.isNull() ? nullptr : component(cage, LINKS); if (!bare || !a || !b || who.isNull()) return;
      if (Value* s = component(t, "35f701e3")) s->at("actorSpawnedPath") = Value::object({{"dir", ""}, {"file", ""}}), s->at("actorSpawnType") = 0; t.at("LUA").at("file") = "leafscrew_nospawn.tpl";
      cage.at("SCALE") = pair(i.scale * .8f); cage.at("xFLIPPED") = 0; who.at("SCALE") = pair(i.scale * .9f); who.at("xFLIPPED") = 1; dress(who, i); if (Value* q = component(who, LINKS)) q->at("Children").items().clear();
      auto kid = [&](const char* s, Value tags) { return Value::object({{"Path", path(liveName(i.id) + s)}, {"TagValues", std::move(tags)}}); }; b->at("Children").items().clear(); b->at("Children").items().push_back(kid("t", Value::array())); a->at("Children").items().push_back(kid("b", Value::array({Value::object({{"Tag", 3410631484u}, {"Value", ""}})}))); /* without the tag the plant holds nothing */ actors.push_back(std::move(cage)); actors.push_back(std::move(who)); return;
    }
    for (auto& p : COMPANIONS) {
      if (!has(f, p.file) || (post(f) && i.setting(FREE))) continue; Value* c = component(t, LINKS); if (!c) return;
      if (std::any_of(i.links.begin(), i.links.end(), [&](int id) { const Item* k = l.find(id); return k && !k->ground && has(file(*k), p.any); })) continue;
      Vec2 by = Vec2{p.at.x * i.scale.x * (i.flip ? -1.f : 1.f), p.at.y * i.scale.y}.turned(i.angle); std::string name = liveName(i.id) + "t" + (n ? std::to_string(n) : ""); n++;
      Value k = actor(refOf(p.kid).c_str(), name, i.pos + by, i.z + p.z); if (k.isNull()) continue;
      bool same = p.scale < 1; k.at("SCALE") = pair(same ? i.scale * p.scale : Vec2{1, 1}); k.at("ANGLE") = same ? i.angle : 0.f; k.at("xFLIPPED") = same && i.flip ? 1 : 0; dress(k, i); if (Value* q = component(k, LINKS)) q->at("Children").items().clear();
      if (!bind.isNull()) { Value b = bind; b.at("offsetPos") = sat(by); k.at("parentBind") = std::move(b); }
      component(t, LINKS)->at("Children").items().push_back(Value::object({{"Path", path(name)}, {"TagValues", Value::array()}})); actors.push_back(std::move(k));
    }
    if (auto b = begins.find(i.id); chest(f) && b != begins.end()) t.at("xFLIPPED") = b->second ? 1 : 0;
    if (!chest(f) || i.setting(AT_FIRST)) return; // it begins at the first stop, so there is one where it stands
    std::vector<const Item*> to; for (int id : i.links) if (const Item* k = l.find(id); k && stops(*k)) to.push_back(k); if (to.empty() || (to[0]->pos - i.pos).length() < SAME_PLACE) return; Value* c = component(t, LINKS); Value k = actor(refOf("/chesttrajectorynode.tpl").c_str(), liveName(i.id) + "t", i.pos, i.z); Value* q = k.isNull() ? nullptr : component(k, LINKS); if (!c || !q) return;
    k.at("SCALE") = pair(Vec2{1, 1}); k.at("ANGLE") = 0; k.at("xFLIPPED") = 0; q->at("Children").items().clear(); auto& kids = c->at("Children").items(); for (auto* s : to) { const std::string name = liveName(s->id); std::erase_if(kids, [&](const Value& v) { return v["Path"]["id"].str() == name; }); Value kid = Value::object({{"Path", path(name)}, {"TagValues", Value::array()}}); lead(i, *s, kid); q->at("Children").items().push_back(std::move(kid)); }
    kids.push_back(Value::object({{"Path", path(liveName(i.id) + "t")}, {"TagValues", Value::array()}})); if (!bind.isNull()) { Value b = bind; b.at("offsetPos") = sat({0, 0}); k.at("parentBind") = std::move(b); } actors.push_back(std::move(k));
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
  const bool helps = Cook::murphy(l); bool murphy = false; jobs_.clear();
  auto touch = [&](const Item& i, const Value& t, const Value& bind) {
    static const Touch pet{"", 3, Touch::Poke, .2f}; const Touch* h = helps ? touchOf(file(i)) : nullptr; if (!h && helps && l.goals.critters && Cook::critter(t)) h = &pet; if (!h) return; Vec2 a, b; const bool turn = h->how == Touch::Turn, two = !turn && h->how != Touch::Poke;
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
    if (turn || h->how == Touch::Slide) jobs_.push_back({liveName(i.id), name, liveName(i.id), liveName(i.id), false}); else jobs_.push_back({liveName(i.id), name, name + "a", name + (two ? "b" : "a"), h->how == Touch::Cut || h->how == Touch::Slash});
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
  std::map<std::string, std::string> trees; auto setOf = [](const Song& s) { return std::string(*s.id == '@' ? s.id : s.tree); }; auto tree = [&](const Song& s, Vec2 at) { if (trees.count(setOf(s))) return true; std::string n = "music_tree" + (trees.empty() ? std::string() : std::to_string(trees.size())); Value v = actor(s.tree, n, at); if (v.isNull()) return false; if (const Pack* p = catalog_.tone(s.id)) point(v, songSet(p->things[0].file, (p->bytes - 0x4c) / 192000, s.tune)); trees[setOf(s)] = n; actors.push_back(std::move(v)); return true; };
  // A song of an asset is a set of its own, and the trigger of a boss asks for it.
  std::deque<std::pair<std::string, Song>> ours; auto known = [&](const std::string& id) -> const Song* { for (auto& s : SONGS) if (id == s.id) return &s; const Pack* p = catalog_.tone(id); if (!p || p->things[0].kind != 'M') return nullptr; for (auto& o : ours) if (o.first == id) return &o.second; for (auto& s : SONGS) if (!strcmp(s.id, "ju_boss_1")) { ours.push_back({id, s}); auto& o = ours.back(); o.second.id = o.first.c_str(); o.second.tune = stringId("rl_maker/" + id); o.second.once = 0; return &o.second; } return nullptr; };
  auto song = [&](const Item& i, Value& t) {
    if (!has(file(i), "/music_stop.tpl")) return; const Value* id = i.setting(SONG); if (!id) { songs_.push_back({"", "", {}}); return; }
    if (const Song* by = known(id->str())) { const Song& s = *by; Value v = actor(s.trigger, liveName(i.id), i.pos, i.z); if (v.isNull() || !tree(s, i.pos)) return; for (const char* k : {"SCALE", "ANGLE", "parentBind"}) v.at(k) = t[k]; v.at("xFLIPPED") = 0; Value *c = component(v, "5e302a40"), *was = component(t, "5e302a40"); if (c && was) c->at("mode") = (*was)["mode"]; songs_.push_back({liveName(i.id), trees[setOf(s)], {std::fabs(i.scale.x), std::fabs(i.scale.y)}, s.tune, s.loud, s.once}); if (Value* q = component(v, LINKS)) q->at("Children") = Value::array(); t = std::move(v); return; }
  };
  // The intro of a chest is for a chest and a place for the players with names of their own. A switch of the game plays it once; after the players died the chest starts at once.
  auto opening = [&](const Item& i, Value& t) {
    const Item* box = wakesUp(i, l); Vec2 at = box ? box->pos : i.pos + Vec2{BEFORE_CHEST, 0}, stand = i.pos; if (box && box->setting(AT_FIRST)) for (int id : box->links) if (const Item* k = l.find(id); k && stop(file(*k))) { at = k->pos; break; }
    if ((stand - at).length() < 1) { stand = at + Vec2{-BEFORE_CHEST, 0}; float near_ = 15; for (auto& k : l.items) if (has(file(k), "/replace_players.tpl")) if (const float d = (k.pos - at).length(); d < near_) near_ = d, stand = k.pos; } // from a level of the game: all in one place, and another thing says where the players are
    const std::string name = liveName(i.id), place = name + "p"; Bytes b; if (!source(t, b)) return; rename(b, "Replace_Players_Chest", place); if (box) rename(b, "Chest_InGame", liveName(box->id)); point(t, b); t.at("POS2D") = pair(at); t.at("ANGLE") = 0; t.at("SCALE") = pair({1, 1}); t.at("xFLIPPED") = at.x < stand.x ? 1 : 0;
    if (Value p = actor(refOf("/chest/replace_players.tpl").c_str(), place, stand, i.z); !p.isNull()) { p.at("xFLIPPED") = t["xFLIPPED"]; actors.push_back(std::move(p)); }
    Value s = box ? actor(refOf("/logicactor/sequenceswitch.tpl").c_str(), name, i.pos, i.z) : Value(); Value* c = s.isNull() ? nullptr : component(s, LINKS); if (!c) return; t.at("USERFRIENDLY") = name + "n"; c->at("Children") = Value::array(); for (const std::string& n : {name + "n", liveName(box->id)}) c->at("Children").items().push_back(Value::object({{"Path", path(n)}, {"TagValues", Value::array()}})); actors.push_back(std::move(t)); t = std::move(s);
  };
  // What a movement sets off with a step of its own.
  auto setsOff = [&](Value& m, const Item& i) {
    Value* c = component(m, LINKS); if (!c) return; std::set<std::string> done; auto add = [&](const std::string& n) { if (done.insert(n).second) c->at("Children").items().push_back(Value::object({{"Path", path(n)}, {"TagValues", Value::array()}})); };
    for (int id : i.links) if (const Item* to = l.find(id)) { if (auto r = rides.find(id); r != rides.end() && l.find(r->second)->motion.waits) add(liveName(r->second) + "m"); for (const char* end : {"m", "c", ""}) if (*end ? to->motion.kind && to->motion.waits && !turned.count(id) && (*end == 'm' || to->motion.shapes()) : !to->ground) add(liveName(id) + end); }
  };
  // Dark Rayman needs one more object, which draws him and does what the player did. One is enough for all his zones.
  if (play) { const Item* zone = nullptr; bool there = false; for (auto& i : l.items) { if (!zone && has(file(i), "/trigger_darkrayman.tpl") && !i.setting(LEAVES)) zone = &i; there |= has(file(i), "/darkraymaneffect.tpl"); } if (zone && !there) if (Value v = actor(refOf("/darkraymaneffect.tpl").c_str(), liveName(zone->id) + "d", zone->pos, 0); !v.isNull()) actors.push_back(std::move(v)); }
  for (auto& m : movers) if (const Item* w = l.find(idOf(m["USERFRIENDLY"].str())); w && w->motion.signals()) setsOff(m, *w);
  for (const Item& i : l.items) {
    if (play && !helps && has(file(i), "/logicactor/automurphy/")) continue; // his own parts, placed by hand
    if (tuck(i)) continue; Item kind; if (auto s = stay.find(i.id); s != stay.end()) { kind = i; kind.ref = s->second; } if (play && has(file(i), "/trigger_fade_out.tpl")) { kind = i; kind.ref = refOf("/trigger_fade_in_out.tpl"); kind.settings.clear(); } else if (starts(i)) { kind = i; kind.ref = refOf("/trigger_relay.tpl"); kind.settings.clear(); } /* its own kind hides nothing; this one stays hidden when its trigger never closes */ Value t = thing(kind.ref.empty() ? i : kind); if (t.isNull()) { missing_.push_back(i.id); continue; }
    bool frieze = isFrieze(i.ref);
    if (!frieze) {
      if (play && cheer(file(i))) { // the exit stands where the cutscene is, as in the game
        auto ends = [&](const Item& k) { const Value* v = k.setting(CHEER_ENDS); return v && v->f() != 0; }; const bool end = ends(i); bool others = false; for (auto& k : l.items) others |= k.id != i.id && cheer(file(k)) && ends(k);
        celebrate(t, i, end, others); if (end && std::none_of(actors.begin(), actors.end(), [](const Value& a) { return a["USERFRIENDLY"].str() == CHEER_EXIT; })) if (Value v = actor(refOf("/exitritualmanager_incinematic.tpl").c_str(), CHEER_EXIT, i.pos, i.z - 1); !v.isNull()) { if (Value* k = component(v, LINKS)) k->at("Children") = Value::array(); actors.push_back(std::move(v)); }
      }
      if (play && intro(file(i))) opening(i, t); else { if (play && kind.ref.empty()) retune(t, i); linkTo(t, i); } if (std::any_of(cover.begin(), cover.end(), [&](auto& c) { return c.second == i.id; })) if (Value* c = component(t, LINKS)) c->at("Children").items().push_back(Value::object({{"Path", path(liveName(i.id) + "g")}, {"TagValues", Value::array()}}));
      if (Value* c = component(t, CHECKPOINT)) { bool first = startEntry && i.ref == startEntry->ref && !started; started |= first; c->at("INDEX") = first ? 0u : NOBODY; if (first && play && from) { if (keepStart) { Value there = t; if (Value* s = component(there, CHECKPOINT)) s->at("INDEX") = NOBODY; there.at("USERFRIENDLY") = liveName(i.id) + "s"; actors.push_back(std::move(there)); } t.at("POS2D") = pair(*from); } }
    }
    const auto h = held(i); seat = {}; on = {}; if (auto q = turned.find(i.id); q != turned.end()) {
      if (frieze) { Value& m = middles[middle[q->second.by]]; Item local = i; local.shift(Vec2{m["POS2D"][0].f(), m["POS2D"][1].f()} * -1); t = thing(local); if (t.isNull()) continue; auto& in = m.at("SCENE").at("FRISE").items(); if (Value b = burns(local); !b.isNull()) in.push_back(std::move(b)); in.push_back(std::move(t)); continue; }
      seat = q->second.seat; t.at("parentBind") = hang(i.id, i.angle); if (const Entry* k = catalog_.find(i.ref); k && k->dig()) t.at("parentBind").at("offsetPos") = triple(seat + digs(i) * -.5f), t.at("parentBind").at("offsetAngle") = 0;
    } else if (play && i.motion.kind) if (Value m = mover(i, i.centre()); !m.isNull()) {
      Value bind = Value::object({{"parentPath", path(liveName(i.id) + "m")}, {"offsetPos", triple({})}, {"offsetAngle", 0}, {"type", 0}, {"typeData", 0}, {"useParentFlip", 1}, {"useParentScale", 0}, {"useParentAlpha", 0}, {"useRelativeZ", 0}, {"removeWithParent", 0}});
      if (i.motion.resizes()) bind.at("useParentScale") = 1;
      if (i.motion.signals()) setsOff(m, i);
      if (h) m.at("parentBind") = bindTo(*h, i.centre(), 0);
      actors.push_back(std::move(m));
      if (frieze && i.motion.waits && i.motion.shapes()) { Item k = i; k.motion.steps = {{Stride::Move, {i.motion.length() * CLOCK, 0}, i.motion.length(), 0, 1, 0, 0, {}}}; k.motion.after = i.motion.loops() ? Motion::Again : Motion::Stay; if (Value c = mover(k, k.centre()); !c.isNull()) { c.at("USERFRIENDLY") = liveName(i.id) + "c"; actors.push_back(std::move(c)); } } // tells the mod how long ago it was set off, see bends.cpp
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
    if (!frieze && painting(i)) { const Value bind = t["parentBind"]; for (auto& [by, p] : portrait(i, play)) { if (play && !bind.isNull()) { Value b = bind; b.at("offsetPos") = sat(by); b.at("offsetPos").items()[2] = p["RELATIVEZ"].f() - i.z; /* or they would all lie at the same depth */ b.at("offsetAngle") = bind["offsetAngle"].f() + p["ANGLE"].f() - i.angle; p.at("parentBind") = std::move(b); } actors.push_back(std::move(p)); } }
    if (!play && !frieze) appear(t);
    if (play && !frieze) { Value bind = t["parentBind"]; companions(i, t, bind); if (has(file(i), "/geyser.tpl") && !set.count(i.id) && !i.setting("4890020d/startOpen")) put(t, "4890020d/startOpen", Value(1)); wayBack(i, t); wake(i, bind); touch(i, t, bind); rouse(i, t, bind); twin(i, t); guards(i, t); song(i, t); tells(i, t); throws(i, l, t); arrives(i, t); }
    if (frieze) if (Value b = burns(i); !b.isNull()) friezes.push_back(std::move(b));
    (frieze ? friezes : actors).push_back(std::move(t));
  }
  for (auto& [id, g] : covers) actors.push_back(std::move(g));
  actors.insert(actors.begin(), std::make_move_iterator(middles.begin()), std::make_move_iterator(middles.end())); actors.insert(actors.begin(), std::make_move_iterator(movers.begin()), std::make_move_iterator(movers.end()));
  // A trigger with a delay tells a relay, which passes it on later.
  if (play) for (const Item& i : l.items) if (const Value* s = i.setting(DELAY); s && s->f() >= .01f) if (const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); e && delays(*e)) delay(i, std::min(600.f, s->f()), actors);
  // Enemies tell the trigger that waits for them when they are beaten; it goes off when it heard that from each.
  if (play) for (const Item& i : l.items) if (const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); e && e->defeat()) {
    auto by = [&](int id) { std::string n = liveName(id); for (auto& a : actors) if (a["USERFRIENDLY"].str() == n) return &a; return static_cast<Value*>(nullptr); };
    Value *t = by(i.id), *c = t ? component(*t, "2addce2c") : nullptr; if (!c || !c->find("eventConditionList") || !(*c)["eventConditionList"].size()) continue; Value one = (*c)["eventConditionList"][0]; std::vector<Value> list; t->at("SCALE") = pair({1, 1});
    for (int id : foes(i, l)) if (Value* f = by(id)) if (Value* k = component(*f, LINKS)) { k->at("Children").items().push_back(Value::object({{"Path", path(liveName(i.id))}, {"TagValues", Value::array()}})); list.push_back(one); }
    if (list.empty()) std::erase_if(actors, [&](const Value& a) { return a["USERFRIENDLY"].str() == liveName(i.id); }); else c->at("eventConditionList") = Value::array(std::move(list));
  }
  if (murphy && l.goals.murphy) if (Value v = actor(refOf("/trigger_box_automurphyactivation.tpl").c_str(), "murphy_comes", {}); !v.isNull()) { // wherever the players start
    v.at("SCALE") = pair({4000, 4000}); v.at("xFLIPPED") = 0; if (Value* c = component(v, "28c01093")) { c->at("localOffset") = pair({}); c->at("localScale") = pair({1, 1}); } actors.push_back(std::move(v));
  }
  if (const Song* by = play ? known(l.music) : nullptr) for (const Song& song = *by; by; by = nullptr) {
    Vec2 at{}; for (auto& i : l.items) if (startEntry && i.ref == startEntry->ref) { at = i.pos; break; } if (from) at = *from;
    Value trigger = actor(song.trigger, "music_start", at); if (trigger.isNull() || !tree(song, at)) break;
    trigger.at("SCALE") = pair({30, 30}); trigger.at("xFLIPPED") = 0; if (Value* t = component(trigger, "5e302a40")) t->at("mode") = 4; // starts as soon as a player is inside
    actors.push_back(std::move(trigger)); if (!songs_.empty() || song.tune) songs_.push_back({"music_start", trees[setOf(song)], {30, 30}, song.tune, song.loud, song.once}); break;
  }
  // What hangs on something lies at the depth of that thing plus the third number of its seat. Without it all of them would share one depth and flicker.
  if (play) { std::map<std::string, float> deep; for (auto& a : actors) deep.emplace(a["USERFRIENDLY"].str(), a["RELATIVEZ"].f()); for (auto& a : actors) if (const Value* b = a.find("parentBind"); b && !b->isNull()) if (auto p = deep.find((*b)["parentPath"]["id"].str()); p != deep.end()) a.at("parentBind").at("offsetPos").items()[2] = a["RELATIVEZ"].f() - p->second; }
  if (play) teensies_ = countTeensies(l, actors);
  if (const Item* first = nullptr; play) { // while players fly, the camera is moved by a part of its own, at the speed of the last zone they were in
    bool has1 = false; const size_t n = l.items.size(); for (size_t k = 0; k < n; k++) { const Item& i = l.items[k]; const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); if (!e) continue; if (e->file.ends_with("/shootercameracontroller.tpl")) has1 = true; if (!mounts(e->file)) continue; if (!first) first = &i;
      if (Value v = actor(refOf("/shooter/trigger/shootercameramodifier.tpl").c_str(), ("mosquito_pace" + std::to_string(i.id)).c_str(), {i.pos.x, i.pos.y + 2}); !v.isNull()) { v.at("SCALE") = pair({6, 8}); v.at("xFLIPPED") = 0; pace(i, v); actors.push_back(std::move(v)); } }
    if (first && !has1) if (Value v = actor(refOf("/shootercameracontroller.tpl").c_str(), "mosquito_camera", first->pos); !v.isNull()) actors.push_back(std::move(v));
  }
  if (std::set<int> forms; play) { // the game only loads the mosquitoes and ducks of a level that says it has them
    for (auto& i : l.items) if (const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); e && shapes(e->file)) if (const Value* f = i.setting(FORM); !f || f->i() == 1 || f->i() == 2) forms.insert(f ? f->i() : 2);
    for (auto& i : l.items) if (const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); e && flies(e->file)) forms.insert(1);
    std::vector<Value> modes; for (int f : forms) if (f == 1) modes.push_back(Value::object({{"$class", "572e39ff"}, {"gameMode", 1}, {"activateModeOnFirstActivation", 0}})); else modes.push_back(Value::object({{"$class", "c1686e68"}, {"gameMode", f}}));
    const Value none = Value::object({{"dir", ""}, {"file", ""}}); if (!modes.empty()) s.at("sceneConfigs").at("sceneConfigs") = Value::array({Value::object({{"$class", "4e7f9966"}, {"gameModeParametersList", Value::array(std::move(modes))}, {"DRCGameplayMode", 0}, {"fade", NOBODY},
      {"packageDescriptor", Value::object({{"decorationBrickPath", none}, {"hideDecoration", 0}, {"priority", 1}, {"alternatePriority", 0}, {"mapName", ""}, {"subHubPaths", Value::array()}, {"mapPath", none}, {"hubPath", none}})}, {"istouchScreenMap", 0}})});
  }
  if (play) rescueRooms(l, actors); // last: it moves things into scenes of their own
  return addMood(l.mood, mood, actors) && finish(s, out);
}
Value Cook::bareScene() { return emptyScene(); }

float Cook::apart(Vec2 p, Vec2 a, Vec2 b) { const Vec2 d = b - a, q = p - a; const float n = d.x * d.x + d.y * d.y, t = n > 0 ? std::clamp((q.x * d.x + q.y * d.y) / n, 0.f, 1.f) : 0.f; return (q - d * t).length(); }
std::vector<unsigned> Cook::rank(const std::vector<Reach>& all) {
  auto away = [&](size_t k) { return all[k].away - (all[k].at ? 1.f : 0.f); }; std::vector<size_t> by(all.size()); for (size_t k = 0; k < by.size(); k++) by[k] = k;
  std::stable_sort(by.begin(), by.end(), [&](size_t a, size_t b) { return away(a) < away(b); }); std::vector<unsigned> out(all.size()); for (size_t k = 0; k < by.size(); k++) out[by[k]] = unsigned(by.size() - k); return out;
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
bool Cook::demo(const std::vector<int>& effects, const std::string& tone, const std::string& name, Vec2 at, Bytes& out) {
  Value s = emptyScene(); auto& all = s.at("ACTORS").items(); Item i; i.pos = at; i.motion.kind = Motion::Steps; i.motion.waits = true; i.motion.after = Motion::Stay; for (int id : effects) if (effectOf(id) && id != OWN) i.motion.steps.push_back(stride(Stride::Effect, {}, 0, 0, float(id))); if (!tone.empty()) { i.set(TONE, Value(tone)); i.motion.steps.push_back(stride(Stride::Effect, {}, 0, 0, float(OWN))); }
  lasts = 0; if (const Pack* p = tone.empty() ? nullptr : voice(tone); p && p->things[0].kind == 'M') lasts = p->own || p->bytes > 0 ? (p->bytes - 76) / 192000 : seconds(p->things[0].file);
  if (!i.motion.steps.empty()) { Value m = mover(i, at); Value* c = m.isNull() ? nullptr : component(m, MOTION); if (!c) { error_ = "the game files do not have this"; return false; } c->at("autoStart") = 1; m.at("USERFRIENDLY") = name; all.push_back(std::move(m)); }
  if (all.empty()) { error_ = "there is nothing to show"; return false; }
  std::vector<Value> round; Mood m; m.sky = 0xff4a78a8; if (addMood(m, name, round)) for (auto& a : round) { a.at("POS2D") = pair(at); a.at("SCALE") = pair({300, 300}); all.push_back(std::move(a)); } // the level's own sky does not reach this far
  return finish(s, out);
}
bool Cook::piece(const Item& i, const std::string& name, Bytes& out) {
  Value s = emptyScene(), t = thing(i); if (t.isNull()) { error_ = catalog_.trouble().empty() ? "the game files do not have this" : "the game files do not have this; last trouble: " + catalog_.trouble(); return false; }
  if (!isFrieze(i.ref)) appear(t);
  Value end = isFrieze(i.ref) ? Value() : ropePoint(t, i, "ropeend_" + std::to_string(i.id));
  t.at("USERFRIENDLY") = name; s.at(isFrieze(i.ref) ? "FRISE" : "ACTORS").items().push_back(std::move(t)); if (!end.isNull()) s.at("ACTORS").items().push_back(std::move(end));
  if (painting(i)) for (auto& p : portrait(i, false)) s.at("ACTORS").items().push_back(std::move(p.second));
  return finish(s, out);
}

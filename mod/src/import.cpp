#include "import.h"
#include "chest.h"
#include "effects.h"
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <thread>

namespace {
constexpr const char *LINKS = "44376f1b", *CHECKPOINT = "5534cae2", *MOTION = "b5a9e174", *SKY = "aebb218b", *PICTURE = "2b349e69", *BRANCH = "760b164e", *LINE = "6a97a07e", *CIRCLE = "63707ac1", *SINE = "2d3e7d44", *WAIT = "44e6779d", *JUMP = "647a2951", *EVENT = "a6179c86";
constexpr float TURN = 6.2831853f;
const Value* part(const Value& a, const char* hash) { for (auto& c : a["COMPONENTS"].items()) if (c["$class"].str() == hash) return &c; return nullptr; }
std::string file(const Value& p) { return p["dir"].str() + p["file"].str(); }
Vec2 vec(const Value& v) { return {v[0].f(), v[1].f()}; }
bool ends(const std::string& s, const char* e) { size_t n = strlen(e); return s.size() >= n && s.compare(s.size() - n, n, e) == 0; }
bool same(double a, double b) { return std::fabs(a - b) <= 1e-4 * std::max({1., std::fabs(a), std::fabs(b)}); }
std::string lower(std::string s) { for (char& c : s) c = c == '\\' ? '/' : char(tolower(uint8_t(c))); return s; }
std::string narrow(const std::wstring& w) { std::string s; for (wchar_t c : w) s += c < 127 ? char(c) : '?'; return s; }
uint32_t rgb(const Value& c) { auto b = [&](int k) { return uint32_t(std::clamp(c[k].f(), 0.f, 1.f) * 255 + .5f); }; return 0xff000000 | b(0) << 16 | b(1) << 8 | b(2); }
constexpr const char* COOKED = "cache/itf_cooked/pc/";
/** From a file's place on the disk or in an archive to the scene's name in the game; empty if it is no scene. */
std::string sceneOf(std::string p) {
  p = lower(p); if (!ends(p, ".isc.ckd") && !ends(p, ".tsc.ckd")) return {}; p.resize(p.size() - 4);
  size_t c = p.find("itf_cooked/"); if (c != std::string::npos) { size_t e = p.find('/', c + 11); if (e != std::string::npos) return p.substr(e + 1); }
  c = p.rfind("world/", 0) == 0 ? 0 : p.find("/world/"); return c == std::string::npos ? p : p.substr(c ? c + 1 : 0);
}
bool slurp(const std::wstring& f, Bytes& out) {
  FILE* h = _wfopen(f.c_str(), L"rb"); if (!h) return false; _fseeki64(h, 0, SEEK_END); int64_t n = _ftelli64(h); bool ok = n > 0 && n < (256 << 20); if (ok) { out.resize(size_t(n)); fseek(h, 0, SEEK_SET); ok = fread(out.data(), 1, out.size(), h) == out.size(); } fclose(h); return ok;
}
void files(const std::wstring& folder, const std::wstring& inside, int depth, std::vector<std::wstring>& out) {
  WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((folder + inside + L"*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return;
  do { std::wstring n = f.cFileName; if (n == L"." || n == L"..") continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
    if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth < 16) files(folder, inside + n + L"\\", depth + 1, out); } else if (out.size() < 20000) out.push_back(inside + n);
  } while (FindNextFileW(h, &f)); FindClose(h);
}
}

bool ImportSource::open(const std::wstring& path) {
  DWORD a = GetFileAttributesW(path.c_str()); if (a == INVALID_FILE_ATTRIBUTES) return false;
  if (a & FILE_ATTRIBUTE_DIRECTORY) { std::vector<std::wstring> all; files(path + L"\\", L"", 0, all); for (auto& f : all) if (std::string s = sceneOf(narrow(f)); !s.empty()) files_[s] = path + L"\\" + f; for (auto& [s, f] : files_) scenes_.push_back(s); return true; }
  std::string n = lower(narrow(path));
  if (ends(n, ".ipk")) { if (!archive_.open(path)) return false; packed_ = true; for (auto& [p, e] : archive_.entries()) if (std::string s = sceneOf(p); !s.empty()) { scenes_.push_back(s); files_[s] = std::wstring(p.begin(), p.end()); } std::sort(scenes_.begin(), scenes_.end()); return true; }
  std::string s = sceneOf(n.substr(n.rfind('\\') + 1)); if (s.empty()) return false; files_[s] = path; scenes_ = {s}; return true;
}
bool ImportSource::read(const std::string& path, Bytes& out) { auto f = files_.find(lower(path)); if (f == files_.end()) return false; return packed_ ? archive_.read(std::string(f->second.begin(), f->second.end()), out) : slurp(f->second, out); }

Vec2 Importer::Place::point(Vec2 p) const { return at + Vec2{(flip ? -p.x : p.x) * scale.x, p.y * scale.y}.turned(angle); }
Importer::Scope* Importer::scope(Scope* up) { scopes_.push_back(std::make_unique<Scope>()); scopes_.back()->up = up; return scopes_.back().get(); }
const Entry* Importer::entry(const std::string& f) {
  if (byFile_.empty()) for (auto& e : catalog_.entries()) { auto& at = byFile_[lower(e.file)]; if (!at || (e.tested() && !at->tested())) at = &e; }
  auto i = byFile_.find(lower(f)); return i == byFile_.end() ? nullptr : i->second;
}

bool Importer::open(ImportSource& from, const std::string& name, Level& out, std::string& error) {
  Bytes b; auto v = std::make_unique<Value>();
  if (!from.read(name, b)) { error = "the file cannot be read"; return false; }
  if (!catalog_.codec().read(b, "scene", *v)) { error = "it is not a scene of Rayman Legends for PC"; return false; }
  loaded_.push_back(std::move(v));
  if (!convert(*loaded_.back(), &from, out)) { error = "there is nothing in it that the editor knows"; return false; }
  size_t a = name.rfind('/') + 1; out.name = name.substr(a, name.rfind('.') - a).substr(0, 60); for (char& c : out.name) if (c == '_') c = ' '; if (!out.name.empty()) out.name[0] = char(toupper(uint8_t(out.name[0])));
  std::string why, text = out.save(); Level back; if (!back.load(text, why)) { error = why; return false; } // the same checks as for any other level
  out = std::move(back); return true;
}
bool Importer::convert(const Value& scene, ImportSource* from, Level& out) {
  from_ = from; level_ = {}; report_ = {}; wishes_.clear(); knots_.clear(); scopes_.clear(); starts_.clear(); lamps_.clear();
  walk(scene, {}, *scope(nullptr), nullptr, 0);
  // The last lamp behind the players lights them; the nearest one in front of that the foreground. One without colours of its own takes those of the sky.
  { Mood& m = level_.mood; const Lamp *mid = nullptr, *fore = nullptr; for (auto& l : lamps_) if (l.z <= Mood::FORE) { if (!mid || l.z > mid->z) mid = &l; } else if (!fore || l.z < fore->z) fore = &l;
    if (mid) m.midLight = mid->ownFront ? mid->front : m.light, m.midBack = mid->ownBack ? mid->back : m.back; m.foreLight = m.midLight; m.foreBack = m.midBack;
    if (fore) m.foreLight = fore->ownFront ? fore->front : m.light, m.foreBack = fore->ownBack ? fore->back : m.back; }
  // Players begin at the checkpoint with the lowest number.
  if (const Entry* s = catalog_.named("Start"); s && !starts_.empty()) { std::stable_sort(starts_.begin(), starts_.end(), [](auto& a, auto& b) { return a.first < b.first; }); if (Item* i = level_.find(starts_[0].second)) { i->ref = s->ref; i->name = s->name; report_.start = true; } }
  for (auto& w : wishes_) {
    Scope* at = w.scope; for (auto& l : (*w.path)["levels"].items()) { if (!at) break; if (l["parent"].truthy()) at = at->up; else { auto k = at->inside.find(l["name"].str()); at = k == at->inside.end() ? nullptr : k->second; } }
    if (!at) continue; auto t = at->things.find((*w.path)["id"].str()); if (t == at->things.end()) continue;
    route(w, t->second);
    if (Item* i = level_.find(w.from)) for (int id : t->second) if (id != w.from && i->links.size() < 200 && std::find(i->links.begin(), i->links.end(), id) == i->links.end()) i->links.push_back(id);
  }
  for (auto& k : knots_) if (Item* i = level_.find(k.id); i && !i->parent) { auto t = k.scope->things.find(k.to); if (t == k.scope->things.end() || t->second.empty() || level_.hangs(t->second[0], k.id)) { report_.still++; report_.why["tied to " + k.to]++; continue; } i->parent = t->second[0]; i->leaves = k.leaves; }
  if (level_.items.size() > 5000) { // the farthest scenery goes first
    std::vector<std::pair<float, int>> distant; for (auto& i : level_.items) if (const Entry* e = catalog_.find(i.ref); e && (e->kind == Entry::Scenery || e->stretch)) distant.push_back({-std::fabs(i.z), i.id}); std::sort(distant.begin(), distant.end());
    size_t n = level_.items.size() - 5000; std::vector<int> gone; for (size_t k = 0; k < distant.size() && k < n; k++) gone.push_back(distant[k].second); std::sort(gone.begin(), gone.end());
    std::erase_if(level_.items, [&](auto& i) { return std::binary_search(gone.begin(), gone.end(), i.id); }); report_.cut = int(gone.size()); if (level_.items.size() > 5000) { report_.cut += int(level_.items.size() - 5000); level_.items.resize(5000); }
  }
  std::erase_if(level_.items, [&](Item& i) { // what a level file allows
    auto fine = [](Vec2 v) { return std::fabs(v.x) < 90000 && std::fabs(v.y) < 90000; }; bool ok = fine(i.pos) && fine(i.scale) && fine(i.motion.to) && std::all_of(i.motion.steps.begin(), i.motion.steps.end(), [&](const Stride& s) { return fine(s.to) && std::isfinite(s.turn); }) && std::isfinite(i.z) && std::isfinite(i.angle); for (auto& p : i.points) ok = ok && fine(p.at);
    if (!ok) { report_.unknown++; return true; }
    i.z = std::clamp(i.z, -1000.f, 1000.f); i.angle = std::remainder(i.angle, TURN);
    // A tenth of a millimetre is fine enough, and makes the file a good deal smaller.
    auto r = [](float& v) { v = float(std::round(double(v) * 1e4) / 1e4); }; auto both = [&](Vec2& v) { r(v.x); r(v.y); }; both(i.pos); both(i.scale); both(i.motion.to); for (auto& s : i.motion.steps) { both(s.to); for (float* v : {&s.seconds, &s.turn, &s.size, &s.in, &s.out}) r(*v); } r(i.z); r(i.angle); for (auto& p : i.points) { p.at.x = float(std::round(double(p.at.x) * 1e3) / 1e3); p.at.y = float(std::round(double(p.at.y) * 1e3) / 1e3); }
    return false;
  });
  bool any = !level_.items.empty(); out = std::move(level_); return any;
}

void Importer::walk(const Value& scene, const Place& p, Scope& s, const Motion* moved, int depth) {
  if (depth > 12) return;
  for (auto& a : scene["ACTORS"].items()) s.actors.emplace(a["USERFRIENDLY"].str(), &a);
  for (auto& a : scene["ACTORS"].items()) {
    std::string f = file(a["LUA"]); bool nested = a["SCENE"].isObject() || !a["RELATIVEPATH"]["file"].str().empty();
    if (!nested) { object(a, p, s, moved); continue; }
    const Value* in = a["SCENE"].isObject() ? &a["SCENE"] : nullptr;
    if (!in) { // kept in a file of its own
      std::string path = file(a["RELATIVEPATH"]); Bytes b; auto v = std::make_unique<Value>();
      if (from_ && from_->read(path, b) && catalog_.codec().read(b, "scene", *v)) { loaded_.push_back(std::move(v)); in = loaded_.back().get(); }
      else if (const Value* own = catalog_.scene(path)) { loaded_.push_back(std::make_unique<Value>(*own)); in = loaded_.back().get(); }
      else { report_.unknown++; report_.missing[path]++; continue; }
    }
    Place q; q.at = p.point(vec(a["POS2D"])); q.z = p.z + a["RELATIVEZ"].f(); q.flip = p.flip != a["xFLIPPED"].truthy(); q.angle = p.turn(a["ANGLE"].f()); Vec2 k = vec(a["SCALE"]); q.scale = {p.scale.x * k.x, p.scale.y * k.y};
    Tie t = tie(a, p, s, q.at); Scope* inner = scope(&s); s.inside[a["USERFRIENDLY"].str()] = inner; size_t before = level_.items.size();
    if (t.kind == 1) std::erase_if(t.motion.steps, [](const Stride& q2) { return q2.kind == Stride::Signal; }); // which of the things inside would do it?
    walk(*in, q, *inner, t.kind == 1 ? &t.motion : moved, depth + 1);
    int made = int(level_.items.size() - before); if (t.kind == 2) report_.still += made; else if (t.kind == 1) if (auto& at = s.things[a["parentBind"]["parentPath"]["id"].str()]; t.motion.waits) for (size_t n = before; n < level_.items.size(); n++) at.push_back(level_.items[n].id);
    if (t.kind == 3) for (size_t n = before; n < level_.items.size(); n++) knots_.push_back({level_.items[n].id, a["parentBind"]["parentPath"]["id"].str(), &s, a["parentBind"]["removeWithParent"].truthy()});
  }
  for (auto& f : scene["FRISE"].items()) frieze(f, p, s, moved);
}

/** What moves a thing that is tied to another. */
Importer::Tie Importer::tie(const Value& t, const Place& p, Scope& scope_, Vec2 where) {
  const Value& b = t["parentBind"]; if (!b.isObject()) return {};
  if (!b["parentPath"]["levels"].items().empty()) { report_.why["tied to another scene"]++; return {2, {}}; }
  auto f = scope_.actors.find(b["parentPath"]["id"].str()); if (f == scope_.actors.end()) { report_.why["tied to nothing"]++; return {2, {}}; }
  const Value* m = part(*f->second, MOTION); if (!m) return {3, {}};
  const Value& set = (*m)["instanceTemplate"]["instructionSets"][0]; auto& steps = set["instructions"].items(); if (steps.empty()) { report_.why["movement of the kind " + (*f->second)["LUA"]["file"].str()]++; return {2, {}}; }
  struct Note { ImportReport& r; const Value& set; bool ok = false; ~Note() { if (!ok) { std::string t = "steps"; for (auto& i : set["instructions"].items()) t += " " + i["$class"].str().substr(0, 4); r.why[t]++; } } } note{report_, set};
  auto many = [&]() -> Tie { // anything else becomes steps, if each of its parts is one the editor has
    if ((*m)["instanceTemplate"]["instructionSets"].size() > 1) return {2, {}}; Motion q; q.kind = Motion::Steps; q.waits = !(*m)["autoStart"].truthy(); const float off = (*m)["syncOffset"].f(); q.offset = off - std::floor(off); Vec2 at, been; float turned = 0, size = 1, all = 0; bool turns = false; const float way = p.flip ? -1.f : 1.f;
    auto world = [&](Vec2 v) { return p.point(v) - p.point({}); }; const int laps = set["iterationCount"].i();
    for (int lap = 0; lap < std::max(1, laps); lap++) for (auto& i : steps) {
      const std::string& c = i["$class"].str(); Stride s; s.seconds = i["duration"].f(); const bool quick = s.seconds < .01f;
      if (c == LINE || c == CIRCLE || c == SINE) {
        s.in = quick ? 0 : std::clamp(i["startDuration"].f() * 2 / s.seconds, 0.f, 1.f); s.out = quick ? 0 : std::clamp(i["endDuration"].f() * 2 / s.seconds, 0.f, 1.f); const float turn = i["angle"].f() * 360 / TURN; size += i["scaleMultiplier"][0].f(); if (size < .01f || size > 100) return {2, {}};
        if (const float far_ = i["amplitude"].f() * p.scale.y; c == SINE && !quick && std::fabs(far_) > .001f && vec(i["movement"]).length() < std::fabs(far_)) { // it only trembles there
          const Vec2 by = vec(i["movement"]); s.kind = Stride::Shake; s.in = s.out = 0; const Vec2 up = by.length() > 0 ? by.turned(1.5707963f) * (1 / by.length()) : Vec2{0, 1}; const Vec2 to = world(up); s.to = to.length() > 0 ? to * (std::fabs(far_) / to.length()) : Vec2{0, std::fabs(far_)}; s.turn = std::clamp(std::fabs(i["cycleCount"].f(1)) / s.seconds, .1f, 60.f); at = at + by; been.x = 1;
        } else if (c == CIRCLE) { if (quick) return {2, {}}; const Vec2 middle = at + vec(i["pivot"]); s.kind = Stride::Circle; s.turn = i["cycleCount"].f() * 360; at = middle + (at - middle).turned(s.turn * TURN / 360); s.turn *= way; s.to = world(middle); if (std::fabs(turn) > .1f) return {2, {}}; }
        else { at = at + vec(i["movement"]); s.kind = quick ? Stride::Jump : Stride::Move; s.to = world(at); if (quick && std::fabs(turn) > .1f) return {2, {}}; s.turn = turn * way; turned += turn; turns |= std::fabs(turn) > .1f || size != 1; s.size = size; }
      } else if (c == WAIT) { if (quick) continue; s.kind = Stride::Wait; }
      else if (c == JUMP) { at = vec(i["position"]); s.kind = Stride::Jump; s.to = world(at); if (i["resetAngle"].truthy()) { if (std::fabs(std::remainder(turned, 360.f)) > .1f) return {2, {}}; turned = 0; } }
      else if (c == EVENT) { if (i["event"]["$class"].str() != "500d33ce" || !i["event"]["activated"].truthy() || !i["triggerChildren"].truthy()) continue; s.kind = Stride::Signal; }
      else if (c == "bc2071d6") { const std::string by = (*f->second)["LUA"]["dir"].str() + (*f->second)["LUA"]["file"].str(); const Effect* found = nullptr; for (auto& e : EFFECTS) if (e.control == uint32_t(i["fx"].num()) && by == e.file) found = &e; if (!found) continue; s.kind = Stride::Effect; s.size = float(found->id); s.in = i["stop"].truthy() ? 1.f : 0.f; s.out = 0; }
      else if (quick) continue; else return {2, {}};
      if (!s.quick()) { s.seconds = std::clamp(s.seconds, .05f, 600.f); all += s.seconds; } else s.seconds = 0; if (s.placed()) been = {std::max(been.x, std::fabs(s.to.x)), std::max(been.y, std::fabs(s.to.y))}; q.steps.push_back(s); if (q.steps.size() > Motion::MOST) return {2, {}};
    }
    if (q.steps.empty() || all < .1f || (been.length() < .01f && !turns) || (turns && (p.point(vec((*f->second)["POS2D"])) - where).length() > .1f)) return {2, {}};
    if (!laps && (at.length() > .1f || std::fabs(std::remainder(turned, 360.f)) > .5f || std::fabs(size - 1) > .01f)) return {2, {}}; // it wanders off for ever
    q.after = laps ? Motion::Stay : Motion::Again; note.ok = true; report_.stepped++; return {1, q, part(*f->second, LINKS)};
  };
  std::vector<const Value*> go; for (auto& i : steps) { const std::string& c = i["$class"].str(); if (c == LINE || c == CIRCLE) go.push_back(&i); else if (i["duration"].f() > .01f) return many(); }
  if (go.empty() || (*m)["instanceTemplate"]["instructionSets"].size() > 1) return many();
  auto world = [&](Vec2 v) { return p.point(v) - p.point({}); }; bool waits = !(*m)["autoStart"].truthy(); const Value& a = *go[0]; Motion q; q.waits = waits; q.seconds = std::clamp(a["duration"].f(3), .1f, 600.f); float off = (*m)["syncOffset"].f(); q.offset = off - std::floor(off);
  if (a["$class"].str() == CIRCLE) { if (go.size() > 1 || waits) return many(); q.kind = Motion::Circle; q.to = world(vec(a["pivot"])); note.ok = true; return {1, q}; }
  Vec2 to = vec(a["movement"]); float angle = a["angle"].f();
  if (to.length() < .01f && go.size() == 1 && std::fabs(std::fabs(angle) - TURN) < .05f && !waits && (p.point(vec((*f->second)["POS2D"])) - where).length() < .1f) { q.kind = Motion::Spin; note.ok = true; return {1, q}; }
  if (std::fabs(angle) > .01f || to.length() < .01f) return many();
  q.kind = Motion::Line; q.to = world(to);
  if (go.size() == 1 && waits) { note.ok = true; return {1, q}; }
  if (go.size() == 2 && !waits && (*go[1])["$class"].str() == LINE && (vec((*go[1])["movement"]) + to).length() < .05f * to.length() + .02f && std::fabs((*go[1])["angle"].f()) < .01f) { note.ok = true; return {1, q}; }
  return many();
}

/** A chest's stop: what its links say about the way to the next one is kept on that next one. */
void Importer::route(const Wish& w, const std::vector<int>& to) {
  const Item* from = level_.find(w.from); const Entry* e = from ? catalog_.find(from->ref) : nullptr; if (!e || !w.tags) return; const bool chest = Cook::chest(e->file); if (!chest && !Cook::stop(e->file)) return;
  for (int id : to) { Item* i = level_.find(id); const Entry* k = i ? catalog_.find(i->ref) : nullptr; if (!k || id == w.from || !Cook::stop(k->file)) continue;
    if (chest) { if ((i->pos - from->pos).length() >= SAME_PLACE) level_.find(w.from)->set(AT_FIRST, 1); continue; }
    for (auto& t : w.tags->items()) { const double tag = t["Tag"].num(); const std::string& v = t["Value"].str(); if (tag == WAY_TAG) { for (int n = 1; n < WAY_COUNT; n++) if (v == WAYS[n].tag) i->set(WAY, n); }
      for (auto& p : PACES) if (tag == p.tag) if (const float f = strtof(v.c_str(), nullptr); f > 0 && f < 1000) i->set(p.key, Value(std::round(double(f) * 100) / 100)); for (auto& q : TURNS) if (tag == q.tag && v == "true") i->set(q.key, q.is); } }
}
void Importer::object(const Value& a, const Place& p, Scope& s, const Motion* moved) {
  std::string f = file(a["LUA"]);
  if (const Value* c = part(a, SKY)) { level_.mood.sky = rgb((*c)["clearColor"]); level_.mood.light = rgb((*c)["clearFrontLightColor"]); level_.mood.back = rgb((*c)["clearBackLightColor"]); return; }
  if (const Value* c = part(a, "93d66a6e")) { lamps_.push_back({p.z + a["RELATIVEZ"].f(), (*c)["clearFrontLightBuffer"].truthy(), (*c)["clearBackLightBuffer"].truthy(), rgb((*c)["clearFrontLightColor"]), rgb((*c)["clearBackLightColor"])}); return; }
  if (part(a, PICTURE) || ends(f, "resolvebothmask.tpl") || f.empty()) return; // every level gets these from its mood
  if (part(a, MOTION) && f.find("tween") != std::string::npos) return;          // what it carries takes the movement along
  const Entry* e = entry(f); if (!e) { report_.unknown++; report_.missing[f]++; return; }
  const Value* check = part(a, CHECKPOINT); if (check && e->name == "Start") if (const Entry* c = catalog_.named("Checkpoint")) e = c;
  Item i; i.ref = e->ref; i.name = e->name.substr(0, 60); if (Cook::post(e->file)) i.set(Cook::FREE, 1); i.pos = p.point(vec(a["POS2D"])); i.z = p.z + a["RELATIVEZ"].f(); i.angle = p.turn(a["ANGLE"].f()); i.flip = p.flip != a["xFLIPPED"].truthy(); Vec2 k = vec(a["SCALE"]); i.scale = {p.scale.x * k.x, p.scale.y * k.y};
  if (e->dig()) if (const Value* c = part(a, "c4bd15d")) { i.scale = {(*c)["Grid_Width"].f(), (*c)["Grid_Heigth"].f()}; i.pos = p.point(vec(a["POS2D"]) + i.scale * .5f); i.angle = 0; i.flip = false; }
  Tie t = tie(a, p, s, i.pos); if (t.kind == 1) i.motion = t.motion; else if (moved) i.motion = *moved; if (t.kind == 2) report_.still++; if (i.motion.kind) report_.moving++;
  if (!cook_.thing(i).isNull()) differences(i, a); else { report_.unknown++; report_.missing[f]++; return; }
  report_.objects++; if (Cook::ending(f)) report_.exit = true;
  int id = level_.add(std::move(i)).id; s.things[a["USERFRIENDLY"].str()].push_back(id); if (t.kind == 3) knots_.push_back({id, a["parentBind"]["parentPath"]["id"].str(), &s, a["parentBind"]["removeWithParent"].truthy()}); if (t.kind == 1 && t.motion.waits) s.things[a["parentBind"]["parentPath"]["id"].str()].push_back(id);
  if (t.kind == 1 && t.motion.signals() && t.kids) for (auto& c : (*t.kids)["Children"].items()) wishes_.push_back({id, &c["Path"], &s});
  if (check) starts_.push_back({(*check)["INDEX"].num(), id});
  if (const Value* l = part(a, LINKS)) for (auto& c : (*l)["Children"].items()) wishes_.push_back({id, &c["Path"], &s, &c["TagValues"]});
}

/** Notes every setting that is not as on the stock example. */
void Importer::differences(Item& i, const Value& want) {
  bool lost = false; Value base = cook_.thing(i); bool line = !want["ConfigName"].isNull();
  auto note = [&](const std::string& at, const Value& v) { if (i.settings.size() < 199 && at.size() <= 200) i.set(at, v.isNumber() && v.num() != std::floor(v.num()) && std::fabs(v.num()) > .01 && std::fabs(v.num()) < 1e5 ? Value(std::round(v.num() * 1e4) / 1e4) : v); else lost = true; };
  auto walk = [&](auto& self, const Value& a, const Value& b, const std::string& at) -> void { // a: stock, b: wanted
    if (b.isNull() && a.isNull()) return;
    if (a.type() != b.type()) { lost = true; return; }
    if (a.isObject()) {
      // Which fields a part has can hang on one of its numbers. If they are not the same ones, its numbers stay as they are.
      bool alike = a.size() == b.size(); for (auto& [k, v] : b.members()) if (!a.find(k)) alike = false; if (!alike) lost = true;
      for (auto& [k, v] : b.members()) if (const Value* o = a.find(k)) { if (k != "$class") { if (alike || v.isObject() || v.isArray()) self(self, *o, v, at + "/" + k); } else if (!(v == *o)) { lost = true; return; } } }
    else if (a.isArray()) { if (a.size() != b.size()) { lost = true; return; } for (size_t n = 0; n < a.size(); n++) self(self, a[n], b[n], at + "/" + std::to_string(n)); }
    else if (a.isNumber() ? !same(a.num(), b.num()) : !(a == b)) { if (b.isString() && b.str().size() > 200) lost = true; else note(at, b); }
  };
  if (line) { for (const char* k : {"PrimitiveParameters", "AtlasIndex", "AtlasTessellationIndex", "Thickness", "UvX_Offset", "UvY_Offset", "UvX_Flip", "UvY_Flip", "uvY_Tile", "Filling_OffSetUv", "SwitchTexturePipeExtremity", "SwitchExtremityStart", "SwitchExtremityStop", "DepthOffset", "UseMovingCollision", "LockTexture", "UseTemplatePrimitiveParams"}) if (base.find(k) && want.find(k)) walk(walk, base[k], want[k], std::string("/") + k); }
  else for (auto& c : want["COMPONENTS"].items()) {
    const std::string& h = c["$class"].str(); if (h == LINKS || h == CHECKPOINT) continue;
    if (&c != part(want, h.c_str())) { const Value* first = part(want, h.c_str()); if (!(*first == c)) lost = true; continue; }
    const Value* b = part(base, h.c_str()); if (!b) { lost = true; continue; }
    if (h == BRANCH) { // a curve is kept as text
      std::vector<Vec2> at, way, own, ownWay; Cook::pathOf(want, at, way); Cook::pathOf(base, own, ownWay); bool differs = at.size() != own.size(); for (size_t n = 0; !differs && n < at.size(); n++) differs = (at[n] - own[n]).length() > .001f || (way[n] - ownWay[n]).length() > .001f;
      if (differs) { std::string t; for (size_t n = 0; n < at.size(); n++) { char w[100]; snprintf(w, 100, "%s%.4g,%.4g,%.3g,%.3g", n ? ";" : "", double(at[n].x), double(at[n].y), double(way[n].x), double(way[n].y)); t += w; } if (at.size() > 1 && at.size() <= Cook::PATH_MOST && t.size() < 300) i.set(Cook::PATH, Value(t)); else lost = true; }
      Value x = *b, y = c; x.erase("branch"); y.erase("branch"); walk(walk, x, y, h); continue;
    }
    walk(walk, *b, c, h);
  }
  if (lost) report_.simplified++;
}

void Importer::frieze(const Value& f, const Place& p, Scope& s, const Motion* moved) {
  std::string kind = file(f["ConfigName"]); const Entry* e = entry(kind); if (!e) { report_.unknown++; report_.missing[kind]++; return; }
  Item i; i.ref = e->ref; i.name = e->name.substr(0, 60); i.z = p.z + f["RELATIVEZ"].f();
  Place q; q.at = p.point(vec(f["POS2D"])); q.flip = p.flip != f["xFLIPPED"].truthy(); q.angle = p.turn(f["ANGLE"].f()); Vec2 k = vec(f["SCALE"]); q.scale = {p.scale.x * k.x, p.scale.y * k.y};
  if (f["PreComputedForCook"].truthy()) { report_.checked++; if ((vec(f["XfForCook"]["Pos"]) - q.at).length() > .05f) report_.astray++; }
  auto& list = f["PointsList"]["LocalPoints"].items(); const Value* own = catalog_.example(i.ref); if (!own || list.empty()) { report_.unknown++; return; }
  bool as = e->kind == Entry::Scenery && list.size() == (*own)["PointsList"]["LocalPoints"].size(); for (size_t n = 0; as && n < list.size(); n++) as = (vec(list[n]["POS"]) - vec((*own)["PointsList"]["LocalPoints"][n]["POS"])).length() < .01f;
  if (as) { i.pos = q.at; i.angle = q.angle; i.flip = q.flip; i.scale = q.scale; }
  else {
    i.ground = true; i.closed = f["PointsList"]["Loop"].truthy(); for (auto& v : list) i.points.push_back({q.point(vec(v["POS"])), std::clamp(v["HoleMode"].i(), 0, 4)});
    if (i.closed) while (i.points.size() > 1 && (i.points.front().at - i.points.back().at).length() < .01f) i.points.pop_back();
    if (i.closed && i.points.size() < 3) i.closed = false;
    if (q.flip != (q.scale.x * q.scale.y < 0) && !i.closed) { std::vector<GroundPoint> r; for (size_t n = i.points.size(); n--;) r.push_back({i.points[n].at, n ? i.points[n - 1].edge : 0}); i.points = std::move(r); } // mirrored: keeps its upper side up
    if (i.points.size() < 2 || i.points.size() > 1000) { report_.unknown++; report_.missing[kind]++; return; }
  }
  Tie t = tie(f, p, s, q.at); if (t.kind == 1) i.motion = t.motion; else if (moved) i.motion = *moved; if (t.kind == 2) report_.still++; if (i.motion.kind) report_.moving++;
  if (cook_.thing(i).isNull()) { report_.unknown++; report_.missing[kind]++; return; }
  differences(i, f); if (i.ground && !i.closed) { const float was = f["Thickness"].f(), t = was * Item::girth(vec(list.back()["POS"]) - vec(list.front()["POS"]), q.scale); if (std::fabs(t - was) > .01f && t > 0) i.set("/Thickness", std::round(t * 100) / 100); } report_.grounds++; int id = level_.add(std::move(i)).id; s.things[f["USERFRIENDLY"].str()].push_back(id); if (t.kind == 1 && t.motion.waits) s.things[f["parentBind"]["parentPath"]["id"].str()].push_back(id);
  if (t.kind == 1 && t.motion.signals() && t.kids) for (auto& c : (*t.kids)["Children"].items()) wishes_.push_back({id, &c["Path"], &s});
}

void ImportJob::look(const std::wstring& game) {
  { std::lock_guard g(s_->lock); if (s_->busy) return; s_->busy = true; s_->done = false; s_->error.clear(); }
  std::thread([s = s_, game] {
    std::vector<Found> out; Archive stock; stock.open(game + L"\\Bundle_PC.ipk"); std::wstring folder = game + L"\\LevelEditor\\import\\"; CreateDirectoryW(folder.c_str(), nullptr);
    auto add = [&](const std::wstring& path, const std::string& from) {
      ImportSource src; if (!src.open(path)) return;
      for (auto& n : src.scenes()) {
        if (n.rfind("world/common/ui/", 0) == 0 || n.rfind("enginedata/", 0) == 0) continue;
        auto o = stock.entries().find(COOKED + n + ".ckd"); bool fresh = o == stock.entries().end();
        if (!fresh) { Bytes a, b; if (!src.read(n, a) || (a.size() == o->second.size && stock.read(o->first, b) && a == b)) continue; } // just as the game has it
        if (out.size() < 5000) out.push_back({path, n, from, fresh});
      }
    };
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((folder + L"*").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE) { do { std::wstring n = f.cFileName; if (n[0] != L'.') add(folder + n, narrow(n)); } while (FindNextFileW(h, &f)); FindClose(h); }
    add(game + L"\\patch_PC.ipk", "patch_PC.ipk of the game");
    std::lock_guard g(s->lock); s->found = std::move(out); s->busy = false; s->listed = true;
  }).detach();
}
void ImportJob::open(const std::wstring& game, const Found& f) {
  { std::lock_guard g(s_->lock); if (s_->busy) return; s_->busy = true; s_->done = false; s_->error.clear(); }
  std::thread([s = s_, game, f] {
    Catalog c; ImportSource src; Level l; ImportReport r; std::string why;
    if (!c.open(game)) why = "the game's archive cannot be read"; else if (!src.open(f.file)) why = "the file cannot be read"; else { Importer i(c); i.open(src, f.scene, l, why); r = i.report(); }
    std::lock_guard g(s->lock); s->level = std::move(l); s->report = std::move(r); s->error = why; s->busy = false; s->done = true;
  }).detach();
}

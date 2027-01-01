#include "editor.h"
#include "chest.h"
#include "sign.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>
#include "sketch.h"
#include "themes.h"
#include "recaps.h"

namespace {
constexpr float PI = 3.14159265f;
/** True while the game window has the keyboard. */
bool active() { DWORD p = 0; GetWindowThreadProcessId(GetForegroundWindow(), &p); return p == GetCurrentProcessId(); }
float segment(Vec2 p, Vec2 a, Vec2 b) { Vec2 d = b - a; float n = d.x * d.x + d.y * d.y, t = n ? std::clamp(((p.x - a.x) * d.x + (p.y - a.y) * d.y) / n, 0.f, 1.f) : 0; return (p - (a + d * t)).length(); }
}
bool inside(const std::vector<GroundPoint>& p, Vec2 w) { bool in = false; for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) if ((p[i].at.y > w.y) != (p[j].at.y > w.y) && w.x < (p[j].at.x - p[i].at.x) * (w.y - p[i].at.y) / (p[j].at.y - p[i].at.y) + p[i].at.x) in = !in; return in; }

Editor::Editor(const std::wstring& folder) : folder_(folder), gfx_(files_), ui_(gfx_), store_(folder), pictures_(folder) { ui_.sounds = &sounds_; files_.open(folder); }

bool Editor::ready() {
  if (stage_) return true;
  if (!catalog_.open(folder_)) { logf("cannot read Bundle_PC.ipk"); return false; }
  pack::tidy(folder_); catalog_.openPacks(folder_); cook_ = std::make_unique<Cook>(catalog_); stage_ = std::make_unique<Stage>(*cook_, folder_); settings_ = store_.settings(); online_.refused = [this] { forgetAccount(); };
  sounds_.load(files_);
  if (settings_.find("snap")) snap_ = settings_["snap"].truthy(); grips_ = Grips(std::clamp(settings_["grips"].i(), 0, 3)); if (settings_.find("grid")) grid_ = settings_["grid"].truthy(); if (settings_.find("names")) names_ = settings_["names"].truthy(); if (settings_["step"].f() > 0) step_ = settings_["step"].f();
  for (auto& c : settings_["colours"].items()) if (c.isNumber() && ui_.recent.size() < 10) ui_.recent.push_back(uint32_t(std::clamp(c.num(), 0., 16777215.)));
  readPresets(); readWall(); readyPortraits();
  return true;
}
std::string Editor::clock(double s) { long long ms = std::llround(s * 1000); char b[32]; snprintf(b, 32, "%lld:%02lld.%03lld", ms / 60000, ms / 1000 % 60, ms % 1000); return b; }
void Editor::toggle() {
  if (!ready()) return; if (watching_) return stopWatching(); if (framing_ != Page::None) return endFraming();
  if (awaiting_) return;
  if (!open_ && stage_->state() == Stage::Off) if (auto t = bridge::title(); t == bridge::Title::No ? !bridge::saveLoaded() && bridge::players().empty() : t != bridge::Title::NoSave) { awaiting_ = true; continued_ = false; awaited_ = 0; say("Loading your save first. The editor opens right after"); messageTime_ = 12; return; }
  if (!open_) { open_ = true; levels_ = store_.list(); if (stage_->state() == Stage::Playing || stage_->state() == Stage::Starting) { fromWall_.clear(); throughAt_ = 0; later_ = nullptr; hubs_.clear(); if (endTrip()) return; startEditing(); if (guest_) { endVisit(); say("Its maker does not let others open this level in the editor"); } else if (visiting_) { visiting_ = false; dirty_ = true; page_ = Page::None; if (!mineOnline(level_.online)) ownHub(level_); say("Yours to change. Save it to keep it"); } } else if (stage_->state() == Stage::Off) { const bool was = offered_; if (wallPage()) offered_ = true; goBrowse(); if (!was) offered_ = false; } }
  else if (stage_->state() == Stage::Editing) { if (guest_) fetchLevel(level_.online, true); else play(false); }
  else if (stage_->state() == Stage::Off) open_ = false;
}
bool Editor::editing() const { return stage_->state() == Stage::Editing && !guest_; }
/** Back from a level of the browser, to where it was picked. */
void Editor::endVisit() { visiting_ = false; backToList(); if (detail_["id"].str() == level_.online) page_ = Page::Details; }
void Editor::welcome(float dt) {
  if (const bool off = !stage_ || stage_->state() == Stage::Off; ready()) { if (!off) gallery_.away(true); if (off || bridge::level() != Gallery::LEVEL) gallery_.away(false); }
  atPainting_ = false; bool asked = doors_.pressed(); if (open() || shooting_) return;
  if (!stage_ || stage_->state() == Stage::Off) { doors_.frame(); if (ready()) { wallFrame(dt); atPainting_ = wallTags() && !gallery_.standing().empty(); } }
  if (asked | doors_.entered()) toggle();
}
void Editor::startEditing() { open_ = true; glide_.reset(); zoomTo_ = 0; if (stage_->state() == Stage::Off) home_ = bridge::level(); if (!stage_->edit(level_)) nowhere("Cannot open the level: " + stage_->error()); }
/** The next level does not open. After a run nobody may stay in the old one: its end is over, so there is no way out of it. */
void Editor::nowhere(const std::string& why) { const bool out = over_; over_ = false; logf("%s", why.c_str()); if (out) { hubs_.clear(); fromWall_.clear(); restoreTrip(); backToGame(); } say(why, true); }
void Editor::mindSave(float dt) {
  pressing_ = false;
  if (awaiting_) {
    const auto t = bridge::title(); if (t == bridge::Title::NoSave) { awaiting_ = false; return toggle(); }
    if (t == bridge::Title::Press) { awaited_ += dt; pressing_ = awaited_ > .5f && std::fmod(awaited_, 1.f) < .15f; return; }
    if (t == bridge::Title::Choice && !continued_) { if ((awaited_ += dt) > .4f) { continued_ = true; awaited_ = 0; bridge::pressContinue(); } return; } // the menu has just come up
    if (t == bridge::Title::No && bridge::saveLoaded() && !bridge::players().empty()) { if (!continued_) { continued_ = true; awaited_ = 0; } if ((awaited_ += dt) > 1) { awaiting_ = false; toggle(); } return; }
    if (t == bridge::Title::No && !bridge::players().empty() && (awaited_ += dt) > 10) { awaiting_ = false; return toggle(); } // a new game, which has no save yet
    if (continued_ && (awaited_ += dt) > 60) { awaiting_ = false; say("Your save did not load. Press Continue, then open the editor", true); }
    return;
  }
  if (!returning_) return; if (stage_->state() != Stage::Off) { returning_ = false; return; }
  if ((awaited_ += dt) > 6 && bridge::level().rfind("world/leveleditor/", 0) != 0 && !bridge::players().empty()) { returning_ = false; bridge::allowSaving(true); }
}
void Editor::backToGame() {
  cancel(); remember(); if (dirty_) store_.autosave(level_);
  stage_->leave(); open_ = false; page_ = Page::Browse; returning_ = bridge::reloadSave(); awaited_ = 0; bridge::loadLevel(home_.empty() || home_.rfind("world/leveleditor/", 0) == 0 ? "world/home/level/home.isc" : home_); say(returning_ ? "Back in the game, with your own progress" : "Start the game again to get your progress back. Until then nothing is saved"); if (!returning_) messageTime_ = 12;
}
/** Things that stand are set with their feet on the ground when that is near. Enemies that start inside it would be crushed at once, so they come out on top. */
void Editor::settle(Item& i) {
  if (Cook::painting(i)) { if (!snap_ || ui_.in.ctrl || std::fabs(i.angle) > .05f || i.z < -1 || i.z > 1) return; const float high = Cook::ABOVE * std::fabs(i.scale.y) / Cook::TALL; float deck = -1e9f; for (float y : floors(i.pos.x)) if (y < i.pos.y + .5f && y > deck) deck = y; if (std::fabs(i.pos.y - deck - high) < 1.5f) i.pos.y = deck + high; return; } // as high as those of the game, so that one jump gets in
  const Entry* e = catalog_.find(i.ref); if (!e || i.ground) return; bool plant = e->group == "Scenery";
  if (e->kind == Entry::Scenery) { const Value* v = i.setting("/AtlasIndex"); if (!plant || (e->pictures > 1 && (!v || v->i() != e->first))) return; } else if (e->kind != Entry::Object) return;
  bool enemy = e->group == "Enemies"; if (!enemy && (!snap_ || ui_.in.ctrl || std::fabs(i.angle) > .05f || !e->sized || i.z < -1 || i.z > 1)) return;
  if (!enemy && !plant && e->group != "Basics" && e->group != "Breakables" && e->group != "Platforms" && e->group != "Hazards" && e->group != "Collectibles") return;
  if (e->file.find("bubbleprize") != std::string::npos || e->file.find("lum") != std::string::npos || e->file.find("force/") != std::string::npos) return; // these hang in the air
  float feet = e->sized ? std::max(-e->lo.y * std::fabs(i.scale.y), enemy ? .5f : -2.f) : 1.2f, at = i.pos.y - feet, best = -1e9f; bool in = false;
  if (enemy) for (auto& g : level_.items) in = in || (g.closed && floor(g) && inside(g.points, i.pos));
  for (float y : floors(i.pos.x)) if (in ? y >= i.pos.y && y - i.pos.y < 4 : std::fabs(y - at) < (enemy ? 1.2f : .7f)) if (best < -1e8f || std::fabs(y - at) < std::fabs(best - at)) best = y;
  if (best > -1e8f) i.pos.y = best + feet + (enemy ? .05f : plant ? -.12f : 0);
}
Vec2 Editor::heart(const Item& i) const {
  const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); if (!e || e->kind != Entry::Scenery || e->group != "Scenery") return {};
  Vec2 mid, half; if (!stage_ || !stage_->box(i, mid, half)) { if (!e->sized) return {}; mid = (e->lo + e->hi) * .5f; mid = {mid.x * std::fabs(i.scale.x) * (i.flip ? -1.f : 1.f), mid.y * std::fabs(i.scale.y)}; }
  return mid.turned(i.angle);
}
/** Ground something can stand on. */
bool Editor::floor(const Item& g) const {
  if (!g.ground || g.points.size() < 2 || g.z <= -1 || g.z >= 1) return false; const Entry* e = catalog_.find(g.ref); if (!e) return true;
  static const std::set<std::string> NOT{"Deadly zone", "Swimming water", "Sea with waves", "Forest water", "Lava", "ldlava back", "Swamp water", "Red soda"}; return e->group != "Light and fog" && e->group != "Walls behind" && !NOT.count(e->name);
}
/** How high the floors are at this place. */
std::vector<float> Editor::floors(float x) const {
  std::vector<float> v;
  for (auto& g : level_.items) if (floor(g) && !falling_.count(g.id)) for (size_t k = 0, n = g.points.size(); k < n - (g.closed ? 0 : 1); k++) {
    Vec2 a = g.points[k].at, b = g.points[(k + 1) % n].at; if ((a.x > x) == (b.x > x)) continue; float y = a.y + (b.y - a.y) * (x - a.x) / (b.x - a.x); if (!g.closed || !inside(g.points, {x, y + .05f})) v.push_back(y);
  }
  return v;
}
/** Sets the selected things on the floor below them, or on top of the ground they are in. Things of one group stay together. */
void Editor::drop() {
  std::map<int, std::vector<Item*>> sets; int alone = 0, moved = 0; falling_.clear();
  for (int id : chosen_) if (Item* i = level_.find(id); i && !i->locked) { sets[i->group ? i->group : --alone].push_back(i); falling_.insert(id); }
  for (auto& [g, v] : sets) {
    float by = 1e9f; for (Item* i : v) {
      Bounds b = bounds(*i); float x = (b.lo.x + b.hi.x) / 2, feet = b.lo.y, mine = 1e9f; if (!i->ground && std::fabs(i->angle) < .05f) x = i->pos.x;
      bool in = false; for (auto& k : level_.items) in = in || (k.closed && floor(k) && !falling_.count(k.id) && inside(k.points, {x, feet + .05f}));
      for (float y : floors(x)) if (in ? y > feet : y <= feet + .02f) if (std::fabs(y - feet) < std::fabs(mine)) mine = y - feet;
      if (std::fabs(mine) < std::fabs(by)) by = mine;
    }
    if (by < 1e8f) { for (Item* i : v) i->shift({0, by}); moved++; }
  }
  falling_.clear(); if (moved) ui_.noise(Sound::Place); else if (!chosen_.empty()) say("There is no ground below");
}
void Editor::play(bool here, bool watch) {
  cancel(); remember(); if (dirty_ && !visiting_) store_.autosave(level_);
  if (stage_->state() == Stage::Off) home_ = bridge::level();
  Vec2 at = under(world(ui_.in.x, ui_.in.y), 0); if (here && ui_.overPanel()) at = {cam_.x, cam_.y}; if (startAt_) at = *startAt_, startAt_.reset();
  if (!visiting_) raceNobody();
  fromHere_ = here; std::vector<int> exits; for (auto& i : level_.items) if (auto* e = catalog_.find(i.ref); e && Cook::ending(e->file)) exits.push_back(i.id);
  if (!stage_->play(level_, here ? &at : nullptr, exits, watch, visiting_ && !here && level_.hub.empty())) return nowhere("Cannot play the level: " + stage_->error());
  open_ = false; messageTime_ = 0; ui_.noise(Sound::Go);
}
void Editor::remember() {
  for (auto& i : level_.items) if (!i.ground) if (const Entry* e = catalog_.find(i.ref); e && e->dig()) { i.scale = Cook::digs(i); i.angle = 0; i.flip = false; }
  for (auto& i : level_.items) if (i.ground && i.motion.shapes() && std::any_of(i.motion.steps.begin(), i.motion.steps.end(), [&](const Stride& s) { return !s.shape.empty() && s.shape.size() != i.points.size(); })) { if (const Item* was = kept_.find(i.id)) i.motion.refit(was->points, i.points, i.closed); }
  if (level_ == kept_) { keptChosen_ = chosen_; return; }
  undo_.push_back(std::move(kept_)); if (undo_.size() > std::clamp<size_t>(150000 / (level_.items.size() + 1), 20, 200)) undo_.erase(undo_.begin()); // fewer for a huge level: each is a copy of it
  redo_.clear(); kept_ = level_; keptChosen_ = chosen_; dirty_ = true; checked_ = 0;
}
void Editor::undo(bool redo) {
  cancel(); remember(); auto &a = redo ? redo_ : undo_, &b = redo ? undo_ : redo_; if (a.empty()) return say(redo ? "Nothing to redo" : "Nothing to undo");
  b.push_back(std::move(level_)); level_ = std::move(a.back()); a.pop_back(); ui_.noise(Sound::Tick, redo ? 1.1f : .9f); kept_ = level_; dirty_ = true; checked_ = 0; rest_.clear();
  std::erase_if(chosen_, [&](int id) { return !level_.find(id); }); point_ = -1;
}

Level Editor::themed(int n) {
  const Theme& t = THEMES[n]; Level l; l.mood.sky = t.sky; l.mood.light = t.light; l.music = t.music;
  auto add = [&](const char* what, Vec2 at, float scale = 1) -> Item* { const Entry* e = catalog_.named(what); if (!e) return nullptr; Item i = make(*e, at); i.scale = i.scale * scale; return &l.add(i); };
  auto floor = [&](std::vector<Vec2> p) { if (Item* i = add(t.ground, {})) { i->ground = true; i->closed = true; i->points.clear(); for (Vec2 q : p) i->points.push_back({q}); } };
  floor({{-44, 0}, {-34, 0}, {-22, 0}, {-10, 0}, {2, 0}, {14, 0}, {26, 0}, {36, 0}, {44, 0}, {44, -10}, {-44, -10}});
  if (n != std::size(THEMES) - 1) {
    floor({{-6, 5}, {0, 5}, {6, 5}, {6, 3}, {-6, 3}});
    for (int k = 0; k < 6; k++) add(t.scenery, {-38.f + 15 * float(k), 1.2f});
    for (int k = 0; k < 5; k++) add(t.second, {-31.f + 15 * float(k), .8f});
    for (int k = 0; k < 7; k++) add("Lum", {-6.f + 2 * float(k), 6.6f + 1.2f * std::sin(float(k) / 6 * PI)});
  }
  add("Start", {-32, 2}); add("Exit door", {30, .4f}); return l;
}
void Editor::newLevel(int n, const std::string& name) {
  cancel(); Level l = themed(n); l.goals.murphy = false; l.name = name.empty() ? "My level" : name;
  level_ = kept_ = l; forget(); chosen_.clear(); file_.clear(); dirty_ = true; visiting_ = false; page_ = Page::None; cam_ = {-20, 5, 34}; startEditing();
  for (auto& i : level_.items) if (stands(i)) rooting_.push_back({i.id, {i.pos.x, 0}, 0}); // they stand on the floor
}
void Editor::findStart() { cam_ = {0, 5, 34}; if (auto* e = catalog_.named("Start")) for (auto& i : level_.items) if (i.ref == e->ref) { cam_ = {i.pos.x + 8, i.pos.y + 3, 34}; break; } }
bool Editor::openLevel(const std::wstring& file, bool anyway) {
  Level l; std::string why; if (!store_.open(file, l, why)) { say("Cannot open it: " + why, true); return false; }
  if (auto m = missing(l); !m.empty() && !anyway) { askPacks(m, [this, file] { openLevel(file, true); }, true); return false; }
  cancel(); level_ = kept_ = l; forget(); chosen_.clear(); file_ = file; dirty_ = false; page_ = Page::None;
  findStart(); visiting_ = false;
  startEditing(); return true;
}
/** Every few minutes, into the level's own file. What the player saved last stays as an older version; the ones in between do not, or they would push out the rest. */
void Editor::saveItself() {
  unsaved_ = 0; if (visiting_ || guest_ || (file_.empty() && undo_.empty())) return; // nothing was done to it yet
  if (!store_.save(level_, file_, false, !itself_)) return say("Could not save by itself. Is the disk full or the folder protected?", true);
  itself_ = true; dirty_ = false; sinceSave_ = 0; store_.clearAutosave(); say("Saved \"" + level_.name + "\" by itself");
}
void Editor::keepSaved(float dt) {
  if (!dirty_) { unsaved_ = 0; return; } unsaved_ += dt; if (unsaved_ > 180 && !ui_.in.down && !ui_.typing() && editing() && drag_ == Drag::None) saveItself();
  if (dirty_ && (sinceSave_ += dt) > 60) { sinceSave_ = 0; store_.autosave(level_); } // in case the game crashes
}
void Editor::save(bool copy) {
  remember(); itself_ = false; if (copy) { file_.clear(); level_.online.clear(); kept_ = level_; }
  if (store_.save(level_, file_)) { dirty_ = false; sinceSave_ = unsaved_ = 0; store_.clearAutosave(); say("Saved \"" + level_.name + "\""); } else say("Could not save. Is the disk full or the folder protected?", true);
}

// The view.
float Editor::unit() const { return 360 / (bridge::viewSlope() * cam_.z); }
bridge::Camera Editor::eye() const { float c = std::cos(cam_.tilt); return {cam_.x + std::sin(cam_.turn) * c * cam_.z, cam_.y + std::sin(cam_.tilt) * cam_.z, cam_.depth + std::cos(cam_.turn) * c * cam_.z, cam_.turn, cam_.tilt}; }
Vec2 Editor::world(float x, float y) const {
  float u = unit(), st = std::sin(cam_.turn), ct = std::cos(cam_.turn), sp = std::sin(cam_.tilt), cp = std::cos(cam_.tilt), a = (x - ui_.w() / 2) / u, b = (360 - y) / u; if (!cam_.turn && !cam_.tilt) return {cam_.x + a, cam_.y + b};
  // The ray through that spot, from the eye to the main plane. One that never gets there ends far away.
  Vec2 d{-st * cp * cam_.z + ct * a - st * sp * b, -sp * cam_.z + cp * b}; float dz = std::min(-ct * cp * cam_.z - st * a - ct * sp * b, -.05f * cam_.z); bridge::Camera e = eye(); return Vec2{e.x, e.y} + d * ((cam_.depth - e.z) / dz);
}
float Editor::ahead(Vec2 p, float z) const { float c = std::cos(cam_.tilt); return cam_.z - std::sin(cam_.turn) * c * (p.x - cam_.x) - std::sin(cam_.tilt) * (p.y - cam_.y) - std::cos(cam_.turn) * c * (z - cam_.depth); }
void Editor::edge(Vec2 a, Vec2 b, float z, float width, uint32_t c) {
  constexpr float NEAREST = 1; float p = ahead(a, z), q = ahead(b, z); if (p < NEAREST && q < NEAREST) return;
  if (p < NEAREST) a = b + (a - b) * ((q - NEAREST) / (q - p)); else if (q < NEAREST) b = a + (b - a) * ((p - NEAREST) / (p - q));
  gfx_.line(screen(a, z) * ui_.s, screen(b, z) * ui_.s, width, c);
}
Vec2 Editor::screen(Vec2 p, float z) const {
  z -= cam_.depth;
  float st = std::sin(cam_.turn), ct = std::cos(cam_.turn), sp = std::sin(cam_.tilt), cp = std::cos(cam_.tilt), x = p.x - cam_.x, y = p.y - cam_.y; // from the middle of the view: right, up and towards the eye
  float right = ct * x - st * z, up = -st * sp * x + cp * y - ct * sp * z, close = st * cp * x + sp * y + ct * cp * z, u = unit() * cam_.z / std::max(1.f, cam_.z - close); return {ui_.w() / 2 + right * u, 360 - up * u};
}
void Editor::aside(bool on) {
  solid_ = on; turnTo_ = on ? -.6f : 0; tiltTo_ = on ? .3f : 0; if (drag_ == Drag::Orbit || drag_ == Drag::Depth) drag_ = Drag::None;
  say(on ? "3D view: right button looks around, WASD flies, E and Q go up and down. C goes back" : "The normal view");
}
bool Editor::depthHandle(Vec2& from, Vec2& to) const {
  if (!solid_ || tool_ != Tool::Select || chosen_.empty()) return false; const Item* i = level_.find(chosen_[0]); if (!i || i->locked || ahead(i->centre(), i->z) < 1.5f) return false;
  if (grips_ == Grips::Turn || grips_ == Grips::Size) return false; Vec2 at = i->centre(); if (Gizmo g; grips_ == Grips::Move && gizmo(g)) at = g.at;
  from = screen(at, i->z); Vec2 d = screen(at, i->z + 1) - from; float n = d.length(); if (n < unit() * .12f || n < .01f) return false; to = from + d * (70 / n); return true;
}
Vec2 Editor::snap(Vec2 p) const { if (!snap_ || ui_.in.ctrl) return p; return {std::round(p.x / step_) * step_, std::round(p.y / step_) * step_}; }
void Editor::look(Bounds b, float z) {
  Vec2 c = (b.lo + b.hi) * .5f, d = b.hi - b.lo; float a = ui_.w() / 720;
  zoomTo_ = 0; glide_ = bridge::Camera{c.x, c.y, std::clamp(std::max(d.y * .8f, d.x * .8f / a) / bridge::viewSlope() + 6, 8.f, 400.f), 0, 0, solid_ ? z : 0};
}
Editor::Box Editor::box(const Item& i) const { Box b = home(i); if (stage_ && !i.ground) b.at = b.at + stage_->drift(i); return b; }
Editor::Box Editor::home(const Item& i) const {
  if (i.ground) { Bounds b = bounds(i); return {(b.lo + b.hi) * .5f, (b.hi - b.lo) * .5f, 0}; }
  Vec2 mid, half; const Entry* e = catalog_.find(i.ref); Vec2 k{std::fabs(i.scale.x), std::fabs(i.scale.y)};
  if (e && e->area) { Vec2 c = (e->from + e->to) * .5f, h = (e->to - e->from) * .5f; if (i.flip) c.x = -c.x; return {i.pos + Vec2{c.x * k.x, c.y * k.y}.turned(i.angle), {h.x * k.x, h.y * k.y}, i.angle}; }
  if (e && e->dig()) return {i.pos, Cook::digs(i) * .5f, 0}; if (e && e->metres()) return {i.pos, k * .5f, 0};
  if (Chain c; const_cast<Editor*>(this)->chain(i, c)) { Vec2 lo{1e9f, 1e9f}, hi{-1e9f, -1e9f}; for (Vec2 p : c.line) { p = (p - i.pos).turned(-i.angle); lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)}; } return {i.pos + ((lo + hi) * .5f).turned(i.angle), (hi - lo) * .5f + Vec2{.6f, .6f}, i.angle}; }
  if (e && e->family && !strcmp(e->family, "Hide when close")) return {i.pos, {.75f, .75f}, 0};
  // The game counts reach and effects in; for these the body is what one means.
  auto body = [&](float w, float down, float up) { return Box{i.pos + Vec2{0, (up - down) / 2 * k.y}.turned(i.angle), {w * k.x, (up + down) / 2 * k.y}, i.angle}; };
  if (e && e->flat() && stage_ && stage_->box(i, mid, half)) return {i.pos + mid.turned(i.angle), {std::max(half.x, .3f), std::max(half.y, .3f)}, i.angle}; // its picture can be another than the measured one
  if (e && e->sized) { Vec2 lo = e->lo, hi = e->hi; if (i.flip && !e->oneWay()) { std::swap(lo.x, hi.x); lo.x = -lo.x; hi.x = -hi.x; } Vec2 c = (lo + hi) * .5f, h = (hi - lo) * .5f; return {i.pos + Vec2{c.x * k.x, c.y * k.y}.turned(i.angle), {std::max(h.x * k.x, .3f), std::max(h.y * k.y, .3f)}, i.angle}; }
  if (e && e->group == "Enemies") return body(1.1f, .3f, 2.3f);
  if (e && e->file.find("exitritualmanager") != std::string::npos) return body(5, 0, 8);
  if (e && e->name == "Lum") return body(.7f, .7f, .7f);
  if (stage_ && stage_->box(i, mid, half) && ((half.x < 7 && half.y < 7) || !e || e->group == "Logic" || e->group == "Effects" || e->group == "Light and fog" || e->file.find("force/") != std::string::npos || i.scale.x > 4)) return {i.pos + mid.turned(i.angle), {std::max(half.x, .5f), std::max(half.y, .5f)}, i.angle};
  return body(1.2f, 1.2f, 1.2f);
}
Editor::Bounds Editor::bounds(const Item& i) const {
  if (i.ground) { Bounds b{i.points[0].at, i.points[0].at}; for (auto& p : i.points) { b.lo = {std::min(b.lo.x, p.at.x), std::min(b.lo.y, p.at.y)}; b.hi = {std::max(b.hi.x, p.at.x), std::max(b.hi.y, p.at.y)}; } return b; }
  Box b = box(i); float c = std::fabs(std::cos(b.angle)), n = std::fabs(std::sin(b.angle)); Vec2 h{b.half.x * c + b.half.y * n, b.half.x * n + b.half.y * c}; return {b.at - h, b.at + h};
}
Vec2 Editor::turner(const Box& b, float z) const { Vec2 t = screen(b.point(0, 1), z), up = Vec2{0, 1}.turned(b.angle); return {t.x + up.x * 26, t.y - up.y * 26}; }
int Editor::covers(const Item& i, Vec2 w, float reach) const {
  static Gfx* gfx = nullptr; gfx = const_cast<Gfx*>(&gfx_); return stage_ ? stage_->covers(i, w, reach, [](const std::string& path, Vec2 uv) { return gfx->solid(path, uv); }) : -1;
}
/** Whether an object itself shows at `w`, not only its box: 1 it does, 0 it does not, -1 when nobody can tell. */
int Editor::shows(const Item& i, const Box& b, Vec2 w, float reach) const {
  const Entry* e = catalog_.find(i.ref); if (e && (e->dig() || e->metres())) return -1;
  if (e && e->flat()) return covers(i, w, reach);
  if (Chain c; const_cast<Editor*>(this)->chain(i, c) && c.line.size() > 1) { for (size_t k = 0; k + 1 < c.line.size(); k++) if (segment(w, c.line[k], c.line[k + 1]) < std::max(.7f, reach)) return 1; return 0; }
  return sketchHit(pictures_, i, i.pos + (stage_ ? stage_->drift(i) : Vec2{}), w, reach, b.at, std::max(b.half.x, b.half.y) * .5f + .3f);
}
bool Editor::hits(const Item& i, Vec2 w, float& size) const {
  if (i.z > eye().z - .5f) return false; w = under(w, i.z); // that lies behind the eye
  Box b = box(i); size = 4 * b.half.x * b.half.y; float reach = 6 / unit(); Vec2 q = (w - b.at).turned(-b.angle); q = {std::fabs(q.x), std::fabs(q.y)}; // q: from the middle, along its sides
  if (i.ground) {
    if (i.closed && inside(i.points, w)) return true;
    for (size_t k = 0; k + (i.closed ? 0 : 1) < i.points.size(); k++) if (segment(w, i.points[k].at, i.points[(k + 1) % i.points.size()].at) < reach) { size *= .5f; return true; }
    return covers(i, w, reach * .5f) == 1; // grass along the top, and the whole thickness of pipes and planks
  }
  const Entry* e = catalog_.find(i.ref);
  if (const float icon = badge(i); std::min((w - i.pos).length(), (w - b.at).length()) < 9 / unit() || (icon > 0 && (w - i.centre()).length() < icon / unit())) { size = 0; return true; } // its middle dot, or its symbol
  const bool boxed = q.x < b.half.x && q.y < b.half.y; const int seen = shows(i, b, w, reach);
  const bool large = size > 300 || (size > 40 && badge(i) > 0), rim = q.x < b.half.x + reach && q.y < b.half.y + reach, within = q.x < b.half.x - reach && q.y < b.half.y - reach;
  if (large && seen == 1) { size += VAST; return true; }
  if (e && (e->zone() || e->noise() || e->defeat() || large)) { if (within || seen == 0) size += ROOM; return rim; } // large zones: their border, and their inside when nothing else is there
  if (seen == 1) return true; if (seen == 0) size += LOOSE; // where it shows comes first, the rest of its box after everything else
  if (Vec2 mid, half; !boxed && seen < 0 && !(e && (e->sized || e->group == "Enemies" || e->group == "Logic")) && stage_ && stage_->box(i, mid, half) && half.x < 25 && half.y < 25) { // its box is only a guess: all the game says it takes up
    const Vec2 p = (w - i.pos - stage_->drift(i) - mid.turned(i.angle)).turned(-i.angle); if (std::fabs(p.x) < half.x && std::fabs(p.y) < half.y) { size = 4 * half.x * half.y + LOOSE; return true; } }
  return boxed;
}
int Editor::pick(Vec2 w, bool next) {
  struct Found { int rank; float size; int id; }; std::vector<Found> all; float s; const int named = nameAt();
  for (auto& i : level_.items) if ((!i.locked || reaching()) && !tucked(i)) { bool hit = hits(i, w, s); if (i.id == named) { s = hit ? std::min(s, 40.f) : 40; hit = true; } if (hit) all.push_back({i.locked && !(s >= ROOM && s < VAST) ? -1 : s >= VAST ? 1 : s >= ROOM ? 3 : s >= LOOSE ? 2 : 0, s, i.id}); }
  std::sort(all.begin(), all.end(), [](const Found& a, const Found& b) { return std::tie(a.rank, a.size, a.id) < std::tie(b.rank, b.size, b.id); }); if (all.empty()) return 0;
  if (all[0].rank < 3) std::erase_if(all, [](const Found& f) { return f.rank == 3; });
  if (next) for (size_t k = 0; k < all.size(); k++) if (selected(all[k].id)) return all[(k + 1) % all.size()].id;
  return all[0].id;
}

// The selection.
bool Editor::selected(int id) const { return std::find(chosen_.begin(), chosen_.end(), id) != chosen_.end(); }
Item* Editor::only() { return chosen_.size() == 1 ? level_.find(chosen_[0]) : nullptr; }
int Editor::crowd() const {
  const Item* i = chosen_.size() < 2 ? nullptr : level_.find(chosen_[0]); if (!i || !i->group) return 0; size_t n = 0; for (auto& o : level_.items) if (o.group == i->group) { n++; if (!selected(o.id)) return 0; } return n == chosen_.size() ? i->group : 0;
}
const Item* Editor::rider() const { if (chosen_.size() == 1) return level_.find(chosen_[0]); const int g = crowd(); return g ? level_.leader(g) : nullptr; }
void Editor::select(int id, bool add) {
  point_ = -1; restyle_ = false; std::vector<int> set; const Item* i = level_.find(id);
  if (i) { if (i->group) { for (auto& k : level_.items) if (k.group == i->group) set.push_back(k.id); } else set.push_back(id); }
  if (!add) { chosen_ = set; return; }
  bool had = id && selected(id); for (int k : set) { std::erase(chosen_, k); if (!had) chosen_.push_back(k); }
}
void Editor::eraseSelected() {
  if (Item* i = only(); i && i->ground && point_ >= 0 && i->points.size() > (i->closed ? 3u : 2u)) { i->points.erase(i->points.begin() + point_); point_ = -1; return; }
  if (Item* i = only(); i && !i->ground && point_ > 0 && dropPathPoint(*i, point_)) { point_ = -1; return; }
  if (chosen_.empty()) return;
  std::erase_if(chosen_, [&](int id) { const Item* i = level_.find(id); return i && i->locked; }); if (chosen_.empty()) return say("It is locked. Untick Locked first");
  for (size_t k = 0; k < chosen_.size() && k < 12; k++) if (Item* i = level_.find(chosen_[k])) { Vec2 p = screen(i->centre(), i->z); ui_.ring(p.x, p.y, 0xffff8060, 50); }
  mendRoutes(chosen_); ui_.noise(Sound::Erase); size_t n = chosen_.size(); std::erase_if(level_.items, [&](const Item& i) { return selected(i.id); });
  for (auto& i : level_.items) { std::erase_if(i.links, [&](int id) { return selected(id); }); if (selected(i.parent)) i.parent = 0, i.leaves = false; }
  chosen_.clear(); point_ = -1; say(n == 1 ? "Deleted. Ctrl+Z brings it back" : "Deleted " + std::to_string(n) + " objects. Ctrl+Z brings them back");
}
bool Editor::copyText(const std::string& t) { if (!OpenClipboard(nullptr)) return false; EmptyClipboard(); if (HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, t.size() + 1)) { memcpy(GlobalLock(g), t.c_str(), t.size() + 1); GlobalUnlock(g); if (!SetClipboardData(CF_TEXT, g)) GlobalFree(g); } CloseClipboard(); return true; }
void Editor::copy() {
  if (chosen_.empty()) return;
  Level l; l.name = "copy"; l.items = taken();
  std::string t = l.save();
  if (copyText(t)) { say("Copied " + std::to_string(l.items.size()) + (l.items.size() == 1 ? " object" : " objects")); }
}
std::vector<int> insert(Level& level, const std::vector<Item>& items, Vec2 by) {
  std::map<int, int> ids, groups; std::vector<int> out; int top = 0; for (auto& i : level.items) top = std::max(top, i.group);
  for (Item i : items) { int old = i.id; i.locked = false; i.shift(by); if (i.group) { int& g = groups[i.group]; if (!g) g = ++top; i.group = g; } ids[old] = level.add(i).id; out.push_back(ids[old]); }
  for (int id : out) { Item* i = level.find(id); std::vector<int> l; for (int k : i->links) if (ids.count(k)) l.push_back(ids[k]); else if (level.find(k)) l.push_back(k); i->links = l; if (ids.count(i->parent)) i->parent = ids[i->parent]; else if (!level.find(i->parent)) i->parent = 0, i->leaves = false; }
  return out;
}
void Editor::paste() {
  std::string t, why; if (OpenClipboard(nullptr)) { if (auto* p = static_cast<const char*>(GetClipboardData(CF_TEXT))) t.assign(p, strnlen(p, 8u << 20)); CloseClipboard(); }
  Level l; if (t.empty() || !l.load(t, why) || l.items.empty()) return say("Nothing to paste. Copy something first with Ctrl+C");
  Vec2 c{}; for (auto& i : l.items) c = c + i.centre() * (1 / float(l.items.size()));
  Vec2 to = ui_.overPanel() ? Vec2{cam_.x, cam_.y} : under(world(ui_.in.x, ui_.in.y), 0); chosen_ = insert(level_, l.items, snap(to - c)); numberTeensies(chosen_); point_ = -1; noTeensies(chosen_);
}
void Editor::group(bool on) { int top = 0; bool led = false; /* only one can take the rest along */ for (auto& i : level_.items) top = std::max(top, i.group); for (int id : chosen_) if (Item* i = level_.find(id)) { if (!on || std::exchange(led, led || i->motion.whole)) i->motion.whole = false; i->group = on ? top + 1 : 0; } say(on ? "Grouped: they now move as one" : "Ungrouped"); }
void Editor::align(int how) {
  if (chosen_.size() < 2) return; std::vector<Item*> v; for (int id : chosen_) if (Item* i = level_.find(id)) v.push_back(i);
  Vec2 c = v[0]->centre();
  if (how == 0) for (Item* i : v) { if (!i->locked) i->shift({0, c.y - i->centre().y}); } else if (how == 1) { for (Item* i : v) if (!i->locked) i->shift({c.x - i->centre().x, 0}); }
  else { bool wide; { float lx = 1e9f, hx = -1e9f, ly = 1e9f, hy = -1e9f; for (Item* i : v) { Vec2 p = i->centre(); lx = std::min(lx, p.x); hx = std::max(hx, p.x); ly = std::min(ly, p.y); hy = std::max(hy, p.y); } wide = hx - lx >= hy - ly; }
    std::sort(v.begin(), v.end(), [&](Item* a, Item* b) { return wide ? a->centre().x < b->centre().x : a->centre().y < b->centre().y; });
    Vec2 a = v.front()->centre(), b = v.back()->centre(); for (size_t k = 1; k + 1 < v.size(); k++) { float t = float(k) / float(v.size() - 1); Vec2 p = v[k]->centre(), q = a + (b - a) * t; if (!v[k]->locked) v[k]->shift(wide ? Vec2{q.x - p.x, 0} : Vec2{0, q.y - p.y}); } }
}

Vec2 Editor::middle() const {
  Vec2 c{}; float n = 0; for (int id : chosen_) if (const Item* i = level_.find(id)) { if (i->ground) for (auto& p : i->points) { c = c + p.at; n++; } else { c = c + i->pos; n++; } }
  return n < 1 ? c : c * (1 / n);
}
void Editor::whole(bool mirror, float turn, float size) {
  const Vec2 c = middle(); std::vector<Item*> v; for (int id : chosen_) if (Item* i = level_.find(id); i && !i->locked) v.push_back(i);
  auto way = [&](Vec2 d) { if (mirror) d.x = -d.x; return d.turned(turn) * size; };
  for (Item* i : v) {
    i->motion.bend(way, mirror);
    if (i->ground) { for (auto& p : i->points) p.at = c + way(p.at - c); if (mirror && !i->closed) { std::vector<GroundPoint> r; for (size_t k = i->points.size(); k--;) r.push_back({i->points[k].at, k ? i->points[k - 1].edge : 0}); i->points = std::move(r); } continue; } // a line keeps its upper side
    i->pos = c + way(i->pos - c); if (mirror) { i->flip = !i->flip; i->angle = -i->angle; } i->angle = std::remainder(i->angle + turn, 2 * PI); if (size != 1) resize(*i, {size, size});
  }
}
void Editor::alike() {
  Item* one = only(); if (!one) return; std::string ref = one->ref; int n = 0; chosen_.clear(); for (auto& i : level_.items) if (i.ref == ref) { if (i.locked) continue; chosen_.push_back(i.id); n++; }
  ui_.noise(Sound::Tick); say(n == 1 ? "This is the only one" : std::to_string(n) + " selected");
}

// Making new things.
Motion motionOf(const Moving& w) {
  Motion m; m.seconds = w.seconds; if (w.kind == Moving::Line) { m.kind = Motion::Line; m.to = {w.x, w.y}; } else if (w.kind == Moving::Circle) { m.kind = Motion::Circle; m.to = {w.x, 0}; } else if (w.kind == Moving::Spin) m.kind = Motion::Spin;
  else if (w.kind == Moving::Swing) { m.kind = Motion::Steps; m.after = Motion::Again; for (int k = 0; k < 3; k++) { Stride s; s.to = {}; s.turn = k == 1 ? -2 * w.x : w.x; s.seconds = w.seconds / (k == 1 ? 2 : 4); s.in = k ? 1.f : 0.f; s.out = k < 2 ? 1.f : 0.f; m.steps.push_back(s); } } return m;
}
Item Editor::make(const Entry& e, Vec2 at) {
  Item i; i.ref = e.ref; i.name = e.title(); i.pos = at;
  if (e.kind == Entry::Ground || e.kind == Entry::Line) { i.ground = true; i.closed = e.kind == Entry::Ground; i.z = e.group == "Walls behind" ? -1.5f : e.group == "Light and fog" ? .3f : 0; }
  if (!i.ground && e.group == "Light and fog") i.z = .3f;
  if (e.group == "Scenery") { i.z = e.name.rfind("Far", 0) == 0 ? -20.f : e.name.rfind("Blurred", 0) == 0 ? 4.f : -.3f; }
  if (!i.ground && e.kind != Entry::Scenery && e.size > .05f && e.size < 30) i.scale = {e.size, e.size};
  if (!i.ground && e.kind == Entry::Object && e.ref.starts_with("world/pictures/")) if (const Value* was = catalog_.example(e.ref)) if (const Value& k = (*was)["SCALE"]; k.size() == 2 && k[0].f() > 0 && k[1].f() > 0) i.scale = {k[0].f(), k[1].f()}; // as wide and tall as its picture
  if (e.kind == Entry::Scenery) i.scale = {e.start, e.start};
  if (i.ref == Cook::PAINTING) i.scale = {Cook::WIDE, Cook::TALL}; if (e.zone() || e.noise()) i.scale = {24, 14}; if (e.family && !strcmp(e.family, "Music trigger")) i.scale = {4, 4}; if (Cook::calls(e.file) || Cook::shapes(e.file)) i.scale = {3, 3}; if (e.dig()) i.scale = {8, 5}; if (Cook::paces(e.file)) i.scale = {8, 10};
  static const std::map<std::string, float> TURNED{{"Wind up", 90.f}, {"Wind zone", 90.f}, {"Blowing whistle", 90.f}, {"Wind monster", 90.f}, {"Cut plant", 90.f}, {"Turning pepper mill", 90.f}, {"Waterfall", 180.f}}; // the way the stock levels have them
  if (auto t = TURNED.find(e.name); t != TURNED.end() && !i.ground) i.angle = t->second * PI / 180;
  freshen(i, e); if (!e.pack.empty()) if (const Pack* p = catalog_.pack(e.ref.substr(0, e.ref.find('#')))) if (const Moving w = Moving::of(p->moves); w.kind) i.motion = motionOf(w); if (!e.pack.empty() && !i.ground) if (const Pack* p = catalog_.pack(e.ref.substr(0, e.ref.find('#'))); p && !p->does.empty()) i.set(Cook::DEED, Value(p->does));
  return i;
}
void Editor::freshen(Item& i, const Entry& e) { i.settings.clear(); if (Cook::post(e.file)) i.set(Cook::FREE, 1); if (Cook::cheer(e.file)) i.set(Cook::CHEER_ENDS, 1); if (e.first >= 0) i.set("/AtlasIndex", e.first); if (Cook::paces(e.file)) { i.set("476de974/camModifier/moveSpeed/0", Cook::FLIGHT); i.set("476de974/camModifier/moveSpeed/1", 0.f); i.set("476de974/camModifier/zOffset", Cook::FLY_FAR); } if (e.name == "Laser") i.set("d6ae6b90/LaserSendPafAlone", 1); if (e.name == "Geyser") i.set("4890020d/startOpen", 1); if (e.name == "Wagon") for (auto& [k, v] : {std::pair{"anchorData/pivotPos/0", 0.f}, {"move/initPos", 0.f}, {"move/minPosLimit", 0.f}, {"move/maxPosLimit", 8.f}}) i.set(std::string("fff2ff90/") + k, v); if (e.name == "Murphy's wheel") { i.set("9b9ee530/angleMin", -70); i.set("9b9ee530/angleMax", 70); } if (e.name == "Lum chain") if (Chain c; chain(i, c)) lengthen(i, c.need + 4);
  static const std::map<std::string, float> THIN{{"Fog", .45f}, {"Shadow", .5f}, {"Dark shade", .5f}, {"Light rays", .6f}}; if (auto t = THIN.find(e.name); t != THIN.end()) i.set("/PrimitiveParameters/colorFactor/3", t->second); // at full strength nothing is seen through them
  if (e.dig()) { i.set("c4bd15d/Brush_Radius", 1.6f); i.set("c4bd15d/Regeneration_Speed", 0.f); i.set("c4bd15d/Regeneration_StartDelay", 1.5f); i.set("c4bd15d/Brush_ActionFill", 0); } // one stock example is filled by Murphy instead
  if (e.name == "Rising platform") i.set("394ed704/move/initPos", 0); // stands low until Murphy lifts it
  if (e.name == "Thorn root" || e.name == "Green thorn root") { Chain c; c.at = {{0, 0}, {4, 1.6f}, {8, 0}}; c.way = {{1.33f, .7f}, {1.33f, 0}, {1.33f, -.7f}}; setPath(i, c); }
  if (e.name == "Friendly root" || e.name == "Root on a trigger") i.set("760b164e/branch/components/1/polylineMode", 3);
  if (e.name == "Friendly root") { Chain c; c.at = {{0, 0}, {4, 1.2f}, {8, 0}}; c.way = {{1.33f, .5f}, {1.33f, 0}, {1.33f, -.5f}}; setPath(i, c); } } // the game's own laser only changes colour, and hurts nobody
void Editor::usePalette(const Entry& e) {
  if (restyle_) {
    bool shape = e.kind == Entry::Ground || e.kind == Entry::Line; int n = 0;
    for (int id : chosen_) if (Item* i = level_.find(id); i && i->ground == shape) { i->ref = e.ref; i->name = e.title(); freshen(*i, e); n++; }
    restyle_ = false; if (noTeensies(chosen_)) return; if (!n) say(shape ? "Pick an object: this is not ground" : "Pick a ground style: this is ground"); return;
  }
  if (!level_.hub.empty() && e.kind == Entry::Object && holdsTeensy(make(e, {}))) { cancel(); return say("A hub cannot have Teensies", true); }
  cancel(); chosen_.clear(); brush_ = &e; usedNow(e);
  if (e.kind == Entry::Ground || e.kind == Entry::Line) { tool_ = Tool::Draw; say("Drag for a box, or click point after point. Enter or a click on the first point ends it"); }
  else { tool_ = Tool::Place; ghost_ = make(e, world(ui_.in.x, ui_.in.y)); ghost_->id = level_.nextId; say("Click to place it. Right click or Esc when done"); }
}
void Editor::finishDrawing() {
  if (!ghost_ || !ghost_->ground) return;
  auto& p = ghost_->points; for (size_t k = 1; k < p.size();) if ((p[k].at - p[k - 1].at).length() < .05f) p.erase(p.begin() + int(k)); else k++;
  bool ok = p.size() >= (ghost_->closed ? 3u : 2u);
  if (ok) { ghost_->id = 0; int id = level_.add(*ghost_).id; chosen_ = {id}; tool_ = Tool::Select; ui_.noise(Sound::Place, .85f); say("Drag its points to shape it. Double click an edge to add a point"); }
  ghost_.reset();
}
void Editor::cancel() { if (message_.rfind("Click to place", 0) == 0) messageTime_ = std::min(messageTime_, .3f); ghost_.reset(); stamp_.clear(); brush_ = nullptr; tool_ = Tool::Select; restyle_ = false; drag_ = Drag::None; }

std::vector<std::string> Editor::problems() {
  std::vector<std::string> out; const Entry *s = catalog_.named("Start"); int starts = 0, exits = 0, gone = 0; float low = 1e9f; Vec2 at{}; bool floor = false;
  for (auto& i : level_.items) { const Entry* e = catalog_.find(i.ref); if (!e && !catalog_.knows(i.ref)) gone++; else if (e) { if (s && e == s) { starts++; at = i.pos; } if (Cook::ending(e->file) || (Cook::cheer(e->file) && i.setting(Cook::CHEER_ENDS)) || (Cook::painting(i) && level_.hub.empty() && i.setting(Cook::COMPLETES) && !portraitOf(i).empty())) exits++; } if (i.ground) for (auto& p : i.points) low = std::min(low, p.at.y); }
  for (auto& i : level_.items) if (i.ground && i.closed) { Bounds b = bounds(i); floor |= at.x > b.lo.x && at.x < b.hi.x && b.lo.y < at.y && b.hi.y > at.y - 25; }
  if (!starts) out.push_back("No Start: add one from Basics"); if (starts > 1) out.push_back("More than one Start: only the first is used");
  if (starts && !floor) out.push_back("No ground under the Start");
  if (!exits) out.push_back(level_.hub.empty() ? "No exit: add an Exit door from Basics, or a Painting that counts as completion" : "No exit: add an Exit door from Basics"); if (!level_.hub.empty()) if (auto n = std::count_if(level_.items.begin(), level_.items.end(), [&](const Item& i) { return holdsTeensy(i); })) out.push_back("A hub cannot have Teensies: delete " + (n == 1 ? std::string("the one") : "the " + std::to_string(n)) + " in it"); if (gone) { const bool assets = !missing(level_).empty(); out.push_back(std::to_string(gone) + (gone == 1 ? (assets ? " object needs assets that are not on this PC" : " object is unknown to this version and will be missing") : assets ? " objects need assets that are not on this PC" : " objects are unknown to this version and will be missing")); }
  return out;
}

bool Editor::holdsTeensy(const Item& i) {
  auto is = [&](const Item& i) { const Value* e = i.ground ? nullptr : catalog_.example(i.ref); return e && Cook::peek(*e, Cook::PLACE); };
  if (is(i)) return true; const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); if (!e || (Cook::post(e->file) && i.setting(Cook::FREE))) return false; bool brings = Cook::plant(e->file) && i.setting(Cook::IN_PLANT);
  for (const char* f : {"/prisonercage.tpl", "/prisonercage_up.tpl", "/flyingprisonercage.tpl", "/post.tpl", "/teensyrocket.tpl"}) brings |= e->file.find(f) != std::string::npos;
  return brings && std::none_of(i.links.begin(), i.links.end(), [&](int id) { const Item* k = level_.find(id); return k && is(*k); });
}
std::map<int, int> Editor::teensyPlaces() {
  std::vector<std::pair<float, int>> all; std::vector<int> ids; for (auto& i : level_.items) if (holdsTeensy(i)) { const Value* v = i.setting(Cook::PLACE); all.push_back({i.pos.x, v && v->isNumber() ? v->i() : -1}); ids.push_back(i.id); }
  std::vector<int> at = Cook::places(level_.goals.teensies, all); std::map<int, int> out; for (size_t k = 0; k < ids.size(); k++) out[ids[k]] = at[k]; return out;
}
void Editor::numberTeensies(const std::vector<int>& fresh) {
  std::vector<int> mine; for (int id : fresh) if (Item* i = level_.find(id)) if (unset(*i, Cook::PLACE); holdsTeensy(*i)) mine.push_back(id); if (mine.empty()) return;
  const int first = Cook::firstPlace(level_.goals.teensies), last = Cook::lastPlace(level_.goals.teensies); std::set<int> taken; for (auto& [id, n] : teensyPlaces()) if (std::find(mine.begin(), mine.end(), id) == mine.end()) taken.insert(n);
  for (int id : mine) { int n = taken.empty() ? first : *taken.rbegin() + 1; if (n > last) { n = first; while (n < last && taken.count(n)) n++; if (taken.count(n)) say("The Teensy counter is full. This one counts as one that is there already"); } taken.insert(n); level_.find(id)->set(Cook::PLACE, Value(n)); }
}
void Editor::roomFor(int teensies) {
  if (level_.goals.teensies == teensies) return; std::vector<std::pair<int, int>> order; for (auto& [id, n] : teensyPlaces()) order.push_back({n, id}); std::sort(order.begin(), order.end());
  level_.goals.teensies = teensies; int n = Cook::firstPlace(teensies); for (auto& [was, id] : order) level_.find(id)->set(Cook::PLACE, Value(std::min(n++, Cook::lastPlace(teensies))));
}
void Editor::teensyRow(Item& i, float x, float& y, float w) {
  auto all = teensyPlaces(); auto at = all.find(i.id); if (at == all.end()) return; const int first = Cook::firstPlace(level_.goals.teensies); float v = float(at->second);
  ui_.label("Prisoner index", x, y + 13, 13); if (ui_.number("teensyplace", {x + w - 90, y, 90, 24}, v, .05f, float(first), 9, "%.0f")) i.set(Cook::PLACE, Value(int(std::lround(v))));
  if (ui_.hover({x, y, w, 24})) ui_.tip("Its place in the Teensy counter, set when you place it. Every Teensy needs its own"); y += 30;
  int same = 0; for (auto& [id, n] : all) same += id != i.id && n == at->second; if (same) { ui_.label("Another Teensy has this one too: they count as one", x, y + 6, 12, 0xffa02818); y += 20; }
}

std::vector<Editor::Doubt> Editor::doubts() {
  std::vector<Doubt> out; const bool helps = cook_ && cook_->murphy(level_); std::set<int> hit; for (auto& i : level_.items) hit.insert(i.links.begin(), i.links.end());
  std::map<std::tuple<std::string, int, int, int, int>, int> places; const bool small = level_.items.size() <= 3000; std::vector<Bounds> all; if (small) for (auto& i : level_.items) all.push_back(bounds(i));
  auto name = [&](const Item& i) { const Entry* e = catalog_.find(i.ref); return !i.name.empty() ? i.name : e ? e->name : std::string("An object"); };
  for (size_t k = 0; k < level_.items.size() && out.size() < 50; k++) {
    const Item& i = level_.items[k]; const Entry* e = catalog_.find(i.ref); if (!e) continue; const bool sets = (e->file.find("logicactor/trigger/") != std::string::npos && !Cook::calls(e->file) && !Cook::shapes(e->file)) || e->file.find("/cameradetector") != std::string::npos;
    if (!helps && Cook::forMurphy(e->file)) out.push_back({name(i) + " needs Murphy: add a Murphy trigger", i.id});
    if (Cook::painting(i) && portraitOf(i).empty()) out.push_back({name(i) + " leads nowhere: give it the id of a level", i.id});
    if (Cook::intro(e->file) && cook_ && !cook_->wakesUp(i, level_)) out.push_back({name(i) + " needs a Treasure chest: link it with L", i.id});
    if (sets && i.links.empty()) out.push_back({name(i) + " sets nothing off: link it with L", i.id});
    if (e->file.find("components/pageportal") != std::string::npos && i.links.empty() && !hit.count(i.id)) out.push_back({name(i) + " leads nowhere: link it to another one with L", i.id});
    if (!hit.count(i.id)) {
      const std::string at = placeOf(i, "8ddacc87/useTrigger");
      if (i.motion.kind && i.motion.waits && !level_.rests(i) && !triggered(i.id)) out.push_back({name(i) + " waits for a trigger to move, but none is linked to it", i.id});
      else if (!at.empty() && valueOf(i, at) != 0) out.push_back({name(i) + " stays hidden: no trigger is linked to it", i.id});
    }
    if (!i.ground) {
      Vec2 c = i.pos; int& first = places[{i.ref, int(std::lround(c.x * 20)), int(std::lround(c.y * 20)), int(std::lround(i.angle * 50)), int(std::lround(i.z * 20))}];
      if (first && level_.find(first)->scale == i.scale && level_.find(first)->flip == i.flip) out.push_back({"Two of " + name(i) + " in the same place", i.id}); first = i.id;
      if ((Cook::ending(e->file) || (Cook::ritual(e->file) && valueOf(i, "73231736/ritualType") == 0)) || e->file.find("checkpoint_innovisual") != std::string::npos) { bool floor = false; for (float y : floors(c.x)) floor |= y < c.y + 2 && y > c.y - 12; if (!floor) out.push_back({name(i) + " has no ground below it", i.id}); }
    }
    if (small && all.size() > 1) { float best = 1e9f; for (size_t q = 0; q < all.size() && best > 60; q++) if (q != k) best = std::min(best, std::max({all[q].lo.x - all[k].hi.x, all[k].lo.x - all[q].hi.x, all[q].lo.y - all[k].hi.y, all[k].lo.y - all[q].hi.y})); if (best > 60) out.push_back({name(i) + " is far away from everything else", i.id}); }
  }
  rescueDoubts(out); return out;
}

// One frame.
void Editor::frame(IDirect3DDevice9* dev, const Input& raw, float cw, float ch) {
#ifdef EDITOR_TEST
  LARGE_INTEGER a, b, f; QueryPerformanceCounter(&a);
#endif
  step(dev, raw, cw, ch);
#ifdef EDITOR_TEST
  QueryPerformanceCounter(&b); QueryPerformanceFrequency(&f); double ms = double(b.QuadPart - a.QuadPart) * 1000 / double(f.QuadPart); cost_ += ms; costMost_ = std::max(costMost_, ms); costN_++;
  takeShot(dev);
#endif
}
void Editor::step(IDirect3DDevice9* dev, const Input& raw, float cw, float ch) {
  Input now = raw; gfx_.on(dev);
#ifdef EDITOR_TEST
  cw_ = cw; ch_ = ch; testCommands(dev);
  if (faking_) { now = fake_; now.x *= cw / gfx_.width(); now.y *= ch / gfx_.height(); fake_.pressed = fake_.released = fake_.rpressed = fake_.dbl = false; fake_.wheel = 0; fake_.keys.clear(); fake_.typed.clear(); }
#endif
  LARGE_INTEGER t, each; QueryPerformanceCounter(&t); QueryPerformanceFrequency(&each); float dt = std::min(.1f, float(double(t.QuadPart - last_.QuadPart) / double(each.QuadPart))); last_ = t; // the tick count moves in steps too big for smooth motion
#ifdef EDITOR_TEST
  bool heard = true;
#else
  bool heard = active();
#endif
  sounds_.volume = heard && !(settings_.find("sounds") && !settings_["sounds"].truthy()) ? bridge::effectsVolume() : 0;
  online_.poll(); watchLink(); tellUpdate(); tellDiscord(); mindPacks();
  if (wantPictures_ || wantRecaps_) { startPictures(dev); wantPictures_ = wantRecaps_ = false; }
  photos_.tidy(); if (sharing_) { sharing_ = false; send(takePhoto(dev)); } if (frameShot_) { frameShot_ = false; sendPicture(takePhoto(dev)); } // now, before anything of the editor is drawn over the level
  if (ui_.dropping()) { if (dropper_.came()) ui_.dropped(dropper_.x, dropper_.y, dropper_.pixels); Vec2 at = ui_.dropAt(); if (ui_.dropping()) dropper_.ask(dev, int(at.x), int(at.y)); }
  if (shooting_) { if (now.key(VK_ESCAPE)) stopPictures(false); else shootNext(dev); now = Input{}; }
  if (now.key(VK_F2)) { std::erase(now.keys, VK_F2); toggle(); }
  if (now.pad) byPad_ = true; else if (now.board) byPad_ = false;
  if (atPainting_ && !open_ && (now.key(SUITCASE) || (now.pad & ~padWas_ & SUITCASE_PAD))) { std::erase(now.keys, SUITCASE); atPainting_ = false; toggle(); }
  padWas_ = now.pad;
  mindSave(dt); welcome(dt); follow(dt); root(dt);
  portraitFrame(dt); if (stage_) mindReturn(); over_ = false; if (stage_ && watching_ && stage_->finished()) stopWatching();
  if (stage_ && stage_->finished()) { open_ = over_ = true; Replay run; if (stage_->reachedExit() && !fromHere_) run = stage_->race.taken(stage_->playTime()); bool won = stage_->reachedExit(), proof = won && !fromHere_ && !visiting_; std::string b = (won ? "Finished in " : "Left after ") + clock(stage_->playTime());
    if (!level_.hub.empty()) won = proof = false, b = "Left \"" + level_.name + "\"";
    if (proof) { bool saved = !file_.empty() && !dirty_; keepRun(level_.cleared, {}); level_.cleared = kept_.cleared = level_.fingerprint(); level_.time = kept_.time = stage_->playTime(); level_.lums = kept_.lums = stage_->haul().lums; level_.all = kept_.all = stage_->haul().all; keepRun(level_.cleared, run); if (saved) save(); b += ". You can share it now"; cheer("You did it!", stage_->playTime()); } else if (won && !visiting_ && !level_.proven()) b += ". Finish it from the start to share it";
    auto quiet = [this] { if (cheer_.empty()) return; say(cheer_ + " " + clock(cheerTime_)); cheer_.clear(); }; // the players are on their way already: a line instead of the banner, which waits for the menu
    throughAt_ = 0; if (onward_) { auto go = std::move(onward_); onward_ = nullptr; say(b); if (visiting_ && won && !fromHere_) finishedOnline(level_.online, stage_->playTime(), visitRev_, run, stage_->haul()); go(); quiet(); return; }
    if (!hubs_.empty()) { const std::string id = level_.online; const float took = stage_->playTime(); const auto got = stage_->haul(); const bool counts = visiting_ && won && !fromHere_; const int rev = visitRev_; if (backToHub()) { say(b); if (counts) finishedOnline(id, took, rev, run, got), quiet(); return; } }
    if (visiting_ && !fromWall_.empty()) { const std::string id = level_.online; const float took = stage_->playTime(); const auto got = stage_->haul(); backToWall(); say(b); if (won && !fromHere_) finishedOnline(id, took, visitRev_, run, got); return; }
    if (trip_) { const std::string id = level_.online; const float took = stage_->playTime(); const auto got = stage_->haul(); const bool counts = won && !fromHere_; endTrip(); say(b + ". Back in your own level"); if (counts) finishedOnline(id, took, visitRev_, run, got); return; }
    startEditing(); say(b); if (visiting_) { endVisit(); if (won && !fromHere_) finishedOnline(level_.online, stage_->playTime(), visitRev_, run, stage_->haul()); } }
  if (stage_) {
    const Item* extra = ghost_ && (!ghost_->ground || ghost_->points.size() >= (ghost_->closed ? 3u : 2u)) ? &*ghost_ : nullptr;
    numberStamp(); std::vector<const Item*> extras; if (!shooting_) { if (extra) extras.push_back(extra); for (auto& i : stamp_) extras.push_back(&i); }
    stage_->hidden.clear(); if (!shooting_ && framing_ == Page::None && (veils_ || !veiled_.empty())) for (auto& i : level_.items) if (tucked(i)) stage_->hidden.insert(i.id);
    watchStep(dt); Level reeled; const bool reel = !shooting_ && framing_ == Page::None && previewed(reeled); stage_->reeling = reel && (reel_.going || reel_.grab != Reel::Grab::None); stage_->frame(shooting_ ? studio_ : reel ? reeled : level_, extras, now.down && !ui_.picking()); // a tint shows while it is being chosen
    if (stage_->state() == Stage::Editing || stage_->state() == Stage::Loading || watching_) { bridge::holdCamera(demo_.going ? bridge::Camera{Stage::DEMO.x, Stage::DEMO.y, 18} : eye()); held_.push_back(cam_); if (held_.size() > 8) held_.erase(held_.begin()); }
  }
  const bool tags = !open() && racing_.size() > 1 && stage_ && stage_->state() == Stage::Playing && !stage_->reachedExit() && !bridge::paused();
  if (cw <= 0 || (!(int(countTeensies(dt)) | int(countIn(dt))) && !open() && !tags && !wallTags() && messageTime_ <= 0 && !ui_.moving()) || !gfx_.begin(dev)) return;
  now.x *= gfx_.width() / cw; now.y *= gfx_.height() / ch; ui_.begin(now, dt); demoStep(dt);
  if (open_) {
    if (shooting_) {
      gfx_.fill({0, 0, gfx_.width(), gfx_.height()}, 0xff14233c); float done = wantLooks_ ? float(shot_n_ + size_t(look_n_)) / float(shots_.size() + LOOKS) : float(recap_n_) / float(std::size(RECAPS)), x = ui_.w() / 2 - 200; ui_.label("Taking pictures in your game. This happens once", ui_.w() / 2, 330, 22, WHITE, .5f);
      gfx_.fill({x * ui_.s, 366 * ui_.s, 400 * ui_.s, 14 * ui_.s}, 0xff2c4468); gfx_.fill({x * ui_.s, 366 * ui_.s, 400 * done * ui_.s, 14 * ui_.s}, GOLD); ui_.label("Esc: not now", ui_.w() / 2, 402, 14, 0xffd8e8ff, .5f);
    } else if (stage_->state() == Stage::Loading) ui_.layer("loading", {}, 1, [&] { gfx_.fill({0, 0, gfx_.width(), gfx_.height()}, 0xff14233c); ui_.note("Opening the editor...", ui_.w() / 2, 360, 24, WHITE); return true; });
    else {
      const bool framing = framing_ != Page::None && stage_->state() == Stage::Editing; if (framing) framePicture();
      if (!framing && guest_ && page_ == Page::None && stage_->state() == Stage::Editing) goBrowse(); // nothing to see behind the pages
      if (editing() && !framing) {
        camera(); auto now_at = cam_; if (held_.size() > late_) cam_ = held_[held_.size() - 1 - late_]; overlay(); cam_ = now_at; // the marks must fit the picture that is on the screen
        ui_.layer("top", {0, -70}, 1, [&] { topBar(); return open_; });
        if (page_ == Page::None && open_) { ui_.layer("palette", {-250, 0}, 1, [&] { palette(); return true; }); if (!chosen_.empty()) ui_.layer("inspector", {275, 0}, 1, [&] { auto was = chosen_; inspector(); return was == chosen_; }); }
        if (page_ != Page::None || !open_) gridList_ = false; if (gridList_) ui_.layer("gridlist", {0, -24}, 1, [&] { gridList(); return true; });
        if (timed() && open_) ui_.layer("timeline", {0, 170}, 1, [&] { timeline(); return true; }); else reel_ = {};
        ui_.layer("status", {0, 34}, 1, [&] { statusBar(); return true; });
      }
      pages(); demoBox(); if (ui_.picker()) { Value all = Value::array(); for (uint32_t c : ui_.recent) all.items().push_back(c); settings_.at("colours") = all; store_.saveSettings(settings_); }
      if (!framing) keys();
      if (!framing && editing() && page_ == Page::None) mouse();
      if (editing()) carry();
      if (!ui_.in.down && !ui_.typing() && editing()) remember();
      keepSaved(dt);
    }
  }
  if (watching_) watchBar(); else if (tags) { const auto was = cam_; cam_ = bridge::camera(); cam_.turn = cam_.tilt = cam_.depth = 0; nameGhosts(stage_->clock()); cam_ = was; }
  if (wallTags()) drawWallTags();
  if (teensyIn_ > 0) teensyCount(teensySeen_, level_.goals.teensies, outBack(teensyIn_), teensyHop_);
  if (countAge_ < float(Stage::COUNT)) drawCount(); ui_.rest(); drawCheer(dt); if (flash_ > 0) { gfx_.fill({0, 0, gfx_.width(), gfx_.height()}, fade(WHITE, flash_ * flash_ * .8f)); flash_ -= dt * 3; } toast(dt);
  ui_.end(); gfx_.end();
  if (wallShot_.isObject()) { const float s = ui_.s; const RECT part{LONG(wallAt_.x * s), LONG(wallAt_.y * s), LONG((wallAt_.x + wallAt_.w) * s), LONG((wallAt_.y + wallAt_.h) * s)}; const Value l = std::exchange(wallShot_, Value()); hangUp(l, takePhoto(dev, &part)); }
}

/** Before a run of an online level: which number of 3, 2, 1, GO is due. True while one shows. */
bool Editor::countIn(float dt) {
  countAge_ += dt; if (!stage_ || open() || stage_->state() != Stage::Playing) { counted_ = 0; countAge_ = 9; return false; }
  const int n = int(std::ceil(stage_->countdown())); if (n == counted_) return countAge_ < float(Stage::COUNT);
  if (!n && stage_->holding()) { counted_ = 0; countAge_ = 9; return false; } // the pause menu came in between
  if (!n && bridge::paused()) { counted_ = 0; countAge_ = 9; return false; }
  counted_ = n; countAge_ = 0; ui_.noise(n == 3 ? Sound::Three : n == 2 ? Sound::Two : n == 1 ? Sound::One : Sound::Start); return true;
}
/** The number, with the picture the game has for its challenges. 1 and 3 lie on their side there. */
void Editor::drawCount() {
  static constexpr struct { Rect at; bool lies; } PARTS[] = {{{6, 12, 560, 350}, false}, {{402, 354, 306, 148}, true}, {{798, 4, 222, 300}, false}, {{724, 318, 298, 188}, true}};
  const Texture& t = gfx_.texture("world/adversarial/soccerpunch/actor/countdown/animation/countdown_pack_basic_001_0.tga"); const auto& p = PARTS[counted_]; constexpr float ALL = float(Stage::COUNT), LEAVES = .07f; const float out = std::clamp((countAge_ - (ALL - LEAVES)) / LEAVES, 0.f, 1.f), s = ui_.s; if (out >= 1) return;
  gfx_.push(Pose::of({ui_.w() / 2 * s, 250 * s}, (.35f + .65f * outBack(countAge_ / .1f)) * (1 + .35f * out), {}, std::min(1.f, countAge_ * 25) * (1 - out)));
  if (t.t) { const float k = t.w / 1024.f, w = p.at.w * .6f, h = p.at.h * .6f; gfx_.image(t, {(ui_.w() / 2 - w / 2) * s, (250 - h / 2) * s, w * s, h * s}, {p.at.x * k, p.at.y * k, p.at.w * k, p.at.h * k}, WHITE, p.lies ? -1.5707963f : 0); }
  else ui_.label(counted_ ? std::to_string(counted_) : "GO!", ui_.w() / 2, 250, 120, WHITE, .5f);
  gfx_.pop();
}

/** In a level with another number of Teensies than the game's own counter knows: when to show ours. True while it is on the screen. */
bool Editor::countTeensies(float dt) {
  const bool playing = stage_ && stage_->state() == Stage::Playing; const auto t = playing ? bridge::teensies() : bridge::Teensies{};
  if (!playing) teensyIn_ = 0, teensySeen_ = 0; else teensyIn_ = std::clamp(teensyIn_ + (t.show ? dt : -dt) / .3f, 0.f, 1.f);
  teensyHop_ = std::max(0.f, teensyHop_ - dt / .35f); const int n = std::min(t.freed, level_.goals.teensies);
  if (n < teensySeen_) teensySeen_ = n; else if (n > teensySeen_ && teensyIn_ >= 1) { teensySeen_ = n; teensyHop_ = 1; ui_.noise(Sound::Like); } // first it comes in, then it counts
  return teensyIn_ > 0;
}
/** A Teensy and how many are free, with the game's own picture and numbers, where its counter would be. */
void Editor::teensyCount(int n, int of, float in, float hop) {
  static constexpr struct { float x, y, w, h, ox, oy, step; } SHAPES[] = {{0, 0, 104, 156, -14, 19, 75}, {256, 154, 152, 150, -17, 23, 119}, {394, 0, 93, 148, -19, 25, 57}, {257, 0, 136, 151, -19, 22, 98}, {0, 309, 131, 150, -18, 23, 96}, {132, 306, 127, 150, -17, 23, 92}, {0, 157, 131, 151, -19, 22, 94}, {381, 305, 121, 149, -18, 24, 86}, {105, 0, 151, 153, -18, 21, 116}, {132, 154, 123, 151, -19, 22, 85}, {260, 305, 120, 150, -19, 23, 84}}; // "/" and then 0 to 9, on a sheet of 512
  const Texture &face = gfx_.texture("world/common/ui/medal/animation/medal_f1.tga"), &sheet = gfx_.texture("enginedata/misc/fonts/rlnumbers_teensy.tga");
  const std::string t = std::to_string(n) + "/" + std::to_string(of); const float s = ui_.s, k = .34f, sheetScale = sheet.w / 512.f; float w = 0; for (char c : t) w += SHAPES[c - '/'].step * k;
  const float x = ui_.w() - 34 - w, y = 22 - (1 - in) * 130, jump = std::sin(hop * 3.14159265f);
  if (face.t) gfx_.image(face, {(x - 76 - 6 * jump) * s, (y + 13 - 15 * jump) * s, (66 + 12 * jump) * s, (66 + 12 * jump) * s}, {0, 0, face.w, face.h}); else ui_.label("Teensies", x - 10, y + 46, 20, WHITE, 1);
  if (!sheet.t) return ui_.label(t, x, y + 46, 34, WHITE);
  float at = x; bool first = true; for (char c : t) { const auto& g = SHAPES[c - '/']; if (c == '/') first = false; const float up = first ? 9 * jump : 0; gfx_.image(sheet, {(at + g.ox * k) * s, (y + 12 + g.oy * k - up) * s, g.w * k * s, g.h * k * s}, {g.x * sheetScale, g.y * sheetScale, g.w * sheetScale, g.h * sheetScale}); at += g.step * k; }
}
void Editor::toast(float dt) {
  if (messageTime_ <= 0) return;
  messageTime_ -= dt; messageAge_ += dt; float in = messageAge_ / .32f, out = std::min(1.f, messageTime_ * 4), w = std::min(gfx_.textWidth(message_, 16 * .78f) + 40, ui_.w() - 30), s = ui_.s, x = ui_.w() / 2;
  float shake = messageBad_ ? std::sin(messageAge_ * 48) * 10 * std::exp(-messageAge_ * 7) : 0;
  const float up = timelineHeight(), y = 666 - up; gfx_.push(Pose::of({x * s, y * s}, .8f + .2f * outBack(in), {shake * s, ((1 - outBack(in)) * 60 + (1 - out) * 30) * s}, std::min(std::min(1.f, in * 2), out)));
  gfx_.fill({(x - w / 2) * s, (y - 16) * s, w * s, 32 * s}, messageBad_ ? 0xf0a02818 : 0xe0162a48); gfx_.fill({(x - w / 2) * s, (y - 16) * s, 4 * s, 32 * s}, messageBad_ ? 0xffffa890 : GOLD); ui_.labelFit(message_, x, y, w - 38, 16, WHITE, .5f); gfx_.pop();
}
void Editor::drawCheer(float dt) {
  if (cheer_.empty() || !open_ || !stage_ || stage_->state() != Stage::Editing) return;
  constexpr float STAY = 3; float was = cheerAge_, s = ui_.s, m = ui_.w() / 2; cheerAge_ += dt; if (cheerAge_ > .5f && cheerAge_ < STAY && (ui_.in.pressed || !ui_.in.keys.empty())) cheerAge_ = STAY;
  float out = std::clamp((cheerAge_ - STAY) / .3f, 0.f, 1.f); if (out >= 1) { cheer_.clear(); return; }
  if (was < .12f && cheerAge_ >= .12f) { ui_.noise(Sound::Confetti); ui_.burst(m - 170, 190, 60, 1.2f); ui_.burst(m + 170, 190, 60, 1.2f); }
  if (was < 1.05f && cheerAge_ >= 1.05f) { ui_.noise(Sound::Land); ui_.noise(cheer_ == "You did it!" ? Sound::Cheers : Sound::Yeah); ui_.burst(m, 215, 50, .9f); }
  if (cheerAge_ > .35f && cheerAge_ < 1 && int(was * 14) != int(cheerAge_ * 14)) ui_.noise(Sound::Count, .8f + .5f * cheerAge_);
  float open = outBack(cheerAge_ / .35f) * (1 - out), y = 180; gfx_.fill({0, (y - 62 * open) * s, gfx_.width(), 124 * open * s}, fade(0xe814233c, 1 - out)); for (float e : {-1.f, 1.f}) gfx_.fill({0, (y + e * 62 * open - 2) * s, gfx_.width(), 4 * s}, fade(GOLD, 1 - out));
  float x = m - gfx_.textWidth(cheer_, 46 * .78f) / 2; for (size_t k = 0; k < cheer_.size(); k++) {
    std::string c(1, cheer_[k]); float w = gfx_.textWidth(c, 46 * .78f), t = (cheerAge_ - .1f - .035f * float(k)) / .3f, hop = std::sin(cheerAge_ * 5 - float(k) * .5f) * 2.5f; x += w; if (t <= 0) continue;
    gfx_.push(Pose::of({(x - w / 2) * s, (y - 18) * s}, .2f + .8f * outBack(t), {0, hop * s}, std::min(1.f, t * 2) * (1 - out))); ui_.label(c, x - w + 2, y - 15, 46, 0xa0000000); ui_.label(c, x - w, y - 18, 46, GOLD); gfx_.pop();
  }
  float t = (cheerAge_ - .35f) / .7f; if (t <= 0) return; float land = (cheerAge_ - 1.05f) / .25f, big = land > 0 && land < 1 ? 1 + .25f * (1 - land) : 1;
  gfx_.push(Pose::of({m * s, (y + 34) * s}, big, {}, std::min(1.f, t * 4) * (1 - out))); ui_.label(clock(cheerTime_ * outCubic(t)), m, y + 34, 32, WHITE, .5f); gfx_.pop();
}

void Editor::camera() {
  const Input& in = ui_.in; float d = ui_.dt * cam_.z * (in.shift ? 1.8f : .7f);
  auto down = [&](int k) { return (GetAsyncKeyState(k) & 0x8000) != 0; };
  if (!ui_.typing() && !in.ctrl && page_ == Page::None && active()) {
    const bool none = chosen_.empty() && !ghost_ && stamp_.empty(); auto way = [&](int more, int less) { return (down(more) ? 1.f : 0.f) - (down(less) ? 1.f : 0.f); };
    float side = way('D', 'A') + (chosen_.empty() ? way(VK_RIGHT, VK_LEFT) : 0), on = way('W', 'S') + (chosen_.empty() ? way(VK_UP, VK_DOWN) : 0);
    if (!solid_) cam_.x += side * d, cam_.y += on * d;
    else { float st = std::sin(cam_.turn), ct = std::cos(cam_.turn), c = std::cos(cam_.tilt); cam_.x += (side * ct - on * st * c) * d; cam_.y += ((none ? way('E', 'Q') : 0) - on * std::sin(cam_.tilt)) * d; cam_.depth = std::clamp(cam_.depth - (side * st + on * ct * c) * d, -1100.f, 1100.f); } // flies the way it looks
  }
  float soft = 1 - std::exp(-ui_.dt * 11);
  if (glide_) {
    if (in.wheel || in.rdown || in.mdown || drag_ != Drag::None || GetAsyncKeyState('W') < 0 || GetAsyncKeyState('A') < 0 || GetAsyncKeyState('S') < 0 || GetAsyncKeyState('D') < 0) glide_.reset();
    else { cam_.x += (glide_->x - cam_.x) * soft; cam_.y += (glide_->y - cam_.y) * soft; cam_.depth += (glide_->depth - cam_.depth) * soft; cam_.z *= std::pow(glide_->z / cam_.z, soft); if (std::fabs(glide_->x - cam_.x) + std::fabs(glide_->y - cam_.y) + std::fabs(glide_->z - cam_.z) + std::fabs(glide_->depth - cam_.depth) < .02f) { cam_.depth = glide_->depth; cam_.x = glide_->x; cam_.y = glide_->y; cam_.z = glide_->z; glide_.reset(); } }
  }
  if (zoomTo_ > 0) { Vec2 a = world(zoomAt_.x, zoomAt_.y); cam_.z *= std::pow(zoomTo_ / cam_.z, 1 - std::exp(-ui_.dt * 18)); if (std::fabs(cam_.z / zoomTo_ - 1) < .002f) { cam_.z = zoomTo_; zoomTo_ = 0; } Vec2 b = world(zoomAt_.x, zoomAt_.y); if (!solid_) cam_.x += a.x - b.x, cam_.y += a.y - b.y; }
  cam_.z = std::clamp(cam_.z, 4.f, 500.f);
  if (!solid_ && cam_.depth) { cam_.depth *= std::exp(-ui_.dt * 14); if (std::fabs(cam_.depth) < .01f) cam_.depth = 0; }
  float swing = 1 - std::exp(-ui_.dt * 14); for (auto [now, to] : {std::pair{&cam_.turn, turnTo_}, {&cam_.tilt, tiltTo_}}) { *now += (to - *now) * swing; if (std::fabs(to - *now) < .0005f) *now = to; }
}

void Editor::keys() {
  const Input& in = ui_.in; if (ui_.typing()) return;
  if (page_ == Page::Mood && in.ctrl && stage_->state() == Stage::Editing) { if (in.key('Z')) undo(in.shift); if (in.key('Y')) undo(true); }
  if (page_ != Page::None) { if (in.key(VK_ESCAPE) && stage_->state() == Stage::Editing) page_ = page_ == Page::Rate ? Page::Details : page_ == Page::Changes ? newsFrom_ : page_ == Page::Recap ? Page::Level : page_ == Page::Settings ? Page::Pause : page_ == Page::Confirm && other_ ? asked_ : Page::None; return; }
  if (!editing()) return;
  if (in.key(VK_ESCAPE)) { if (gridList_) gridList_ = false; else if (tool_ != Tool::Select || ghost_ || !stamp_.empty() || restyle_) cancel(); else if (point_ >= 0) point_ = -1; else if (!chosen_.empty()) chosen_.clear(); else pauseMenu(); }
  if (in.key(VK_RETURN)) finishDrawing();
  if (in.key(VK_SPACE) && timed()) playReel();
  if (Item* i = rider(); i && reel_.mine && timed()) { if (in.key(VK_DELETE) || in.key(VK_BACK)) return dropStep(*i); if (in.ctrl && in.key('D')) return copyStep(*i); }
  if (in.key(VK_DELETE) || in.key(VK_BACK)) { if (ghost_ && ghost_->ground && ghost_->points.size() > 1) ghost_->points.erase(ghost_->points.end() - 2); else eraseSelected(); }
  if (in.key(VK_F5)) return play(in.shift);
  if (in.key(VK_F1)) page_ = Page::Help;
  if (in.ctrl) {
    if (in.key('Z')) undo(in.shift); if (in.key('Y')) undo(true); if (in.key('S')) save(); if (in.key('C')) copy(); if (in.key('X')) { copy(); eraseSelected(); } if (in.key('V')) paste(); if (in.key('D')) duplicate();
    if (in.key('A')) { chosen_.clear(); for (auto& i : level_.items) if (!i.locked && !tucked(i)) chosen_.push_back(i.id); } if (in.key('G')) group(!in.shift); if (in.key('F')) { advanced_ = !inLevel_; ui_.focus("search"); }
    return;
  }
  if (in.key('P')) return play(true); hiding();
  if (in.key('C')) aside(!solid_); if (in.key('V')) cancel(); if (in.key('L') && !chosen_.empty()) tool_ = tool_ == Tool::Link ? Tool::Select : Tool::Link; if (in.key('U') && !chosen_.empty()) tool_ = tool_ == Tool::Attach ? Tool::Select : Tool::Attach;
  if (in.key('B')) if (auto* e = catalog_.named(settings_["ground"].str().empty() ? "Enchanted forest" : settings_["ground"].str().c_str())) usePalette(*e);
  if (in.key('O')) { inLevel_ = !inLevel_; listSeen_.clear(); }
  if (in.key('M')) setGrips(Grips((int(grips_) + 1) % 4));
  if (in.key('K')) alike(); if (in.key('I')) return pickUp(); if (in.key(VK_OEM_COMMA)) flick(-1); if (in.key(VK_OEM_PERIOD)) flick(1);
  if (in.key('H') && chosen_.size() > 1) whole(true, 0, 1); else if (in.key('H')) for (int id : chosen_) if (Item* i = level_.find(id); i && !i->ground && !i->locked) { if (const Entry* e = catalog_.find(i->ref); e && e->oneWay()) say(e->name + " cannot face the other way. The game always draws it like this"); else steady(*i, [&] { i->flip = !i->flip; }); }
  if (in.key('G')) showGrid(!grid_); if (in.key('T')) drop(); if (in.key('J')) { showWay_ = !showWay_; say(steps_.empty() ? "Play the level first. Then this shows the way you took" : showWay_ ? "Showing the way you took" : "Hiding the way you took"); }
  if (in.key('F')) { if (chosen_.empty()) { if (!level_.items.empty()) { Bounds b = bounds(level_.items[0]); for (auto& i : level_.items) { Bounds c = bounds(i); b.lo = {std::min(b.lo.x, c.lo.x), std::min(b.lo.y, c.lo.y)}; b.hi = {std::max(b.hi.x, c.hi.x), std::max(b.hi.y, c.hi.y)}; } look(b); } } else if (Item* i = level_.find(chosen_[0])) look(bounds(*i), i->z); }
  auto jump = [&](const char* what) { for (auto& i : level_.items) if (auto* e = catalog_.find(i.ref); e && e->file.find(what) != std::string::npos) { zoomTo_ = 0; glide_ = bridge::Camera{i.pos.x, i.pos.y + 3, cam_.z}; return; } };
  if (in.key(VK_HOME)) jump("checkpoint_innovisual"); if (in.key(VK_END)) jump("exitritual");
  float n = in.shift ? step_ * 5 : in.alt ? .1f : step_; Vec2 by{};
  if (in.key(VK_LEFT)) by.x -= n; if (in.key(VK_RIGHT)) by.x += n; if (in.key(VK_UP)) by.y += n; if (in.key(VK_DOWN)) by.y -= n;
  float turn = (in.key('Q') ? 1.f : 0.f) - (in.key('E') ? 1.f : 0.f), bigger = (in.key(VK_OEM_PLUS) ? 1.1f : 1.f) / (in.key(VK_OEM_MINUS) ? 1.1f : 1.f), deeper = (in.key(VK_NEXT) ? -.1f : 0.f) + (in.key(VK_PRIOR) ? .1f : 0.f);
  const bool many = chosen_.size() > 1 && !ghost_;
  auto change = [&](Item& i) { i.shift(by); if (!i.ground && !many && (turn || bigger != 1)) steady(i, [&] { i.angle += turn * (in.shift ? 1.f : 15.f) * PI / 180; if (bigger != 1) resize(i, {bigger, bigger}); }); i.z += deeper; };
  const bool in_ = (by != Vec2{} || turn != 0 || bigger != 1 || deeper != 0) && poseIn(); if (many && (turn != 0 || bigger != 1)) whole(false, turn * (in.shift ? 1.f : 15.f) * PI / 180, bigger);
  if (ghost_ && !ghost_->ground) { change(*ghost_); if (in.key('H')) ghost_->flip = !ghost_->flip; }
  if (Item* i = only(); i && i->ground && !i->locked && point_ >= 0) i->points[size_t(point_)].at = i->points[size_t(point_)].at + by;
  else for (int id : chosen_) if (Item* k = level_.find(id); k && !k->locked) change(*k);
  if (in_) poseOut(true);
}

void Editor::handle() {
  const Input& in = ui_.in; Vec2 w = world(in.x, in.y), s = snap(w); bool over = ui_.overPanel(); float u = unit();
  // Wheel: zoom towards the cursor.
  if (!over && in.wheel) { zoomTo_ = std::clamp((zoomTo_ > 0 ? zoomTo_ : cam_.z) * std::pow(.87f, in.wheel), 4.f, 500.f); zoomAt_ = {in.x, in.y}; }
  // Middle or right button: move the view. A right click without moving stops what is going on.
  if (drag_ == Drag::Orbit) {
    turnTo_ = std::clamp(grabTurn_ - (in.x - from_.x) * .005f, -1.25f, 1.25f); tiltTo_ = std::clamp(grabTilt_ + (in.y - from_.y) * .005f, -1.1f, 1.1f); moved_ = moved_ || std::fabs(in.x - from_.x) + std::fabs(in.y - from_.y) > 4;
    if (!in.rdown) { drag_ = Drag::None; if (!moved_) { turnTo_ = grabTurn_; tiltTo_ = grabTilt_; if (ghost_ && ghost_->ground) finishDrawing(); if (tool_ != Tool::Select || restyle_) cancel(); else chosen_.clear(); } }
    return;
  }
  if (drag_ == Drag::Depth) {
    const Item* lead = chosen_.empty() ? nullptr : before_.find(chosen_[0]); if (!lead || !in.down) { drag_ = Drag::None; return; }
    Vec2 at = screen(lead->centre(), lead->z), d = screen(lead->centre(), lead->z + 1) - at; float n = d.x * d.x + d.y * d.y, by = n > .0001f ? ((in.x - fromX_) * d.x + (in.y - fromY_) * d.y) / n : 0, z = lead->z + by; if (snap_ && !in.ctrl) z = std::round(z * 10) / 10;
    z = std::min(z, eye().z - 2); for (int id : chosen_) if (Item* i = level_.find(id)) if (const Item* o = before_.find(id); o && !i->locked) i->z = std::clamp(o->z + z - lead->z, -1000.f, 1000.f);
    return;
  }
  if (solid_ && !over && drag_ == Drag::None && in.rpressed) { drag_ = Drag::Orbit; moved_ = false; from_ = {in.x, in.y}; grabTurn_ = turnTo_; grabTilt_ = tiltTo_; return; }
  if (Vec2 a, b; !over && drag_ == Drag::None && depthHandle(a, b) && (b - Vec2{in.x, in.y}).length() < 12) { hoverPoint_ = 3000; hover_ = 0; if (in.pressed) { drag_ = Drag::Depth; fromX_ = in.x; fromY_ = in.y; before_ = level_; } return; }
  if (drag_ == Drag::Pan) {
    { float st = std::sin(cam_.turn), ct = std::cos(cam_.turn), a = (in.x - fromX_) / u, b = (in.y - fromY_) / u; cam_.x -= a * ct + b * st * std::sin(cam_.tilt); cam_.y += b * std::cos(cam_.tilt); if (solid_) cam_.depth = std::clamp(cam_.depth + a * st - b * ct * std::sin(cam_.tilt), -1100.f, 1100.f); } if (std::fabs(in.x - fromX_) + std::fabs(in.y - fromY_) > 0) moved_ = moved_ || std::fabs(in.x - from_.x) + std::fabs(in.y - from_.y) > 4; fromX_ = in.x; fromY_ = in.y;
    if (!in.rdown && !in.mdown) { drag_ = Drag::None; if (!moved_ && handle_) { if (ghost_ && ghost_->ground) finishDrawing(); if (tool_ != Tool::Select || restyle_) cancel(); else chosen_.clear(); } }
    return;
  }
  if (!over && drag_ == Drag::None && (in.rpressed || in.mpressed)) { drag_ = Drag::Pan; handle_ = in.rpressed; moved_ = false; from_ = {in.x, in.y}; fromX_ = in.x; fromY_ = in.y; return; }

  hover_ = 0; hoverPoint_ = -1;
  if (tool_ == Tool::Place && !stamp_.empty()) { moveStamp(under(w, 0)); if (!over && in.pressed) placeStamp(); return; }
  if (solid_ && ghost_ && !ghost_->ground && ghost_->z > eye().z - 2) ghost_->z = std::round(cam_.depth); // flown past where it would go
  if (tool_ == Tool::Place && ghost_) {
    Vec2 beside = heart(*ghost_); beside.y = 0; if (std::fabs(beside.x) < .3f) beside.x = 0; ghost_->pos = snap(under(w, ghost_->z)) - beside; settle(*ghost_); if (over) return; if (sprinkle(w)) return; if (!in.pressed) return;
    Item done = *ghost_; done.id = level_.nextId; settle(done); numberTeensies({level_.add(done).id}); ghost_->id = level_.nextId; ui_.ring(in.x, in.y, GOLD); ui_.noise(Sound::Place, .95f + .1f * float(rand()) / float(RAND_MAX)); return;
  }
  if (tool_ == Tool::Draw && brush_) {
    if (!ghost_) {
      if (over || !in.pressed) return;
      ghost_ = make(*brush_, s); if (ghost_->z > eye().z - 2) ghost_->z = std::round(cam_.depth); s = snap(under(w, ghost_->z)); ghost_->id = level_.nextId; ghost_->points = {{s}, {s}}; drag_ = Drag::Rect; from_ = s; fromX_ = in.x; fromY_ = in.y; moved_ = false; settings_.at("ground") = brush_->name; return;
    }
    auto& p = ghost_->points; w = under(w, ghost_->z); s = snap(w);
    if (drag_ == Drag::Rect) {
      if (std::fabs(in.x - fromX_) + std::fabs(in.y - fromY_) > 8) moved_ = true;
      if (moved_ && ghost_->closed) { Vec2 a = from_, b = s; float l = std::min(a.x, b.x), r = std::max(a.x, b.x), d = std::min(a.y, b.y), t = std::max(a.y, b.y); if (r - l < .1f) r = l + .1f; if (t - d < .1f) t = d + .1f; p = {{{l, t}}, {{r, t}}, {{r, d}}, {{l, d}}}; }
      else p = {{from_}, {s}};
      if (!in.down) { drag_ = Drag::None; if (moved_) finishDrawing(); }
      return;
    }
    if (in.shift && p.size() > 1) { Vec2 o = p[p.size() - 2].at, d = w - o; float a = std::round(std::atan2(d.y, d.x) / (PI / 4)) * PI / 4; s = o + Vec2{std::cos(a), std::sin(a)} * d.length(); }
    p.back().at = s; if (over || !in.pressed) return;
    if (in.dbl || (p.size() > 3 && (screen(p[0].at, ghost_->z) - Vec2{in.x, in.y}).length() < 10)) { p.pop_back(); return finishDrawing(); }
    p.push_back({s}); return;
  }

  Item* one = only();
  if (drag_ == Drag::None) {
    if (over) return;
    if (tool_ == Tool::Link) {
      hover_ = pick(w, false); if (roomy(hover_, w)) hover_ = 0; if (!in.pressed) return;
      if (!hover_) { tool_ = Tool::Select; return; }
      const Item* leads = chosen_.size() > 1 ? rider() : nullptr; /* a moving group: its movement sets it off */ for (int id : chosen_) if (Item* i = level_.find(id); i && id != hover_ && (leads && leads->motion.signals() ? i == leads : !i->ground || i->motion.signals())) { auto n = std::find(i->links.begin(), i->links.end(), hover_); if (n == i->links.end()) { i->links.push_back(hover_); ui_.ring(in.x, in.y, 0xffff7ad0); ui_.noise(Sound::Link); } else { i->links.erase(n); ui_.ring(in.x, in.y, 0xffc0c8d8, 24); ui_.noise(Sound::Link, .75f); } }
      return;
    }
    if (tool_ == Tool::Attach) { hover_ = pick(w, false); if (roomy(hover_, w)) hover_ = 0; if (!in.pressed) return; if (hover_) attach(hover_); tool_ = Tool::Select; return; }
    // Handles of the one selected thing come first.
    auto reach = [&](const Item& i, Vec2 p, float d = 9) { return (screen(p, i.z) - Vec2{in.x, in.y}).length() < d; };
    if (in.dbl) { // a new point on an edge: of what the first click chose, of what is chosen now, or of any ground here
      const Item* first = level_.find(clicked_); float wide = first && !first->ground ? 14 : std::clamp(.8f * u, 14.f, 45.f); // grass is drawn up to that far above its edge
      if (one && !one->ground && !one->locked && addPathPoint(*one, under(w, one->z), 14 / u)) { drag_ = Drag::Chain; before_ = level_; ui_.ring(in.x, in.y, GOLD, 24); ui_.noise(Sound::Place, 1.2f); return; }
      Item* found = nullptr; size_t edge = 0; auto look = [&](Item* i) { if (found || !i || !i->ground || i->locked) return; float best = wide; size_t n = i->points.size(); for (size_t k = 0; k + (i->closed ? 0 : 1) < n; k++) if (float d = segment(under(w, i->z), i->points[k].at, i->points[(k + 1) % n].at) * u; d < best) { best = d; found = i; edge = k; } };
      look(level_.find(clicked_)); look(one); for (auto& i : level_.items) look(&i);
      if (found && std::none_of(found->points.begin(), found->points.end(), [&](const GroundPoint& p) { return reach(*found, p.at); })) { chosen_ = {found->id}; found->points.insert(found->points.begin() + int(edge) + 1, {snap(under(w, found->z)), found->points[edge].edge}); point_ = int(edge) + 1; drag_ = Drag::Point; ui_.ring(in.x, in.y, GOLD, 24); ui_.noise(Sound::Place, 1.2f); return; }
    }
    if (Gizmo g; gizmo(g)) if (Grip k = gripAt(g, {in.x, in.y})) { // the big handles
      hoverPoint_ = 3000 + k; if (!in.pressed) return;
      grip_ = k; held3_ = g; pulled_ = grips_ == Grips::Size ? 1 : 0; from_ = w; fromX_ = in.x; fromY_ = in.y; moved_ = false; addPick_ = false; before_ = level_;
      drag_ = grips_ == Grips::Move ? Drag::Move : Drag::Whole; return;
    }
    if (Item* r = rider(); r && !r->locked && !level_.rests(*r)) {
      if (const int k = strideAt(*r); k >= 0) { if (in.pressed) { if (stand_) stand_->motion = r->motion; pickStep(k); drag_ = Drag::Path; before_ = level_; } return; }
      if ((r->motion.kind == Motion::Line || r->motion.kind == Motion::Circle) && reach(*r, pivotOf(*r) + r->motion.to)) { if (in.pressed) { drag_ = Drag::Path; before_ = level_; } return; }
    }
    if (one && !one->locked) {
      if (one->ground) {
        for (size_t k = 0; k < one->points.size(); k++) if (reach(*one, one->points[k].at)) { hoverPoint_ = int(k); if (in.pressed) { point_ = int(k); drag_ = Drag::Point; } return; }
      } else {
        Chain path; bool chained = chain(*one, path);
        if (chained) for (int k = 1; k < path.handles(); k++) if (reach(*one, chainHandle(*one, path, k), 11)) { hoverPoint_ = 2000 + k; if (in.pressed) { point_ = k; drag_ = Drag::Chain; before_ = level_; } return; }
        Box b = box(*one); Vec2 c = screen(b.point(1, -1), one->z);
        if (const Entry* e = catalog_.find(one->ref); !(e && e->metres()) && (turner(b, one->z) - Vec2{in.x, in.y}).length() < 10 && grips_ == Grips::Usual) { hoverPoint_ = 1000; if (in.pressed) { drag_ = Drag::Turn; from_ = w; before_ = level_; } return; }
        if (const Entry* e = catalog_.find(one->ref); !path.lums && !(e && e->point()) && grips_ == Grips::Usual && (c - Vec2{in.x, in.y}).length() < 10) { hoverPoint_ = 1001; if (in.pressed) { drag_ = Drag::Size; from_ = w; before_ = level_; } return; }
      }
    }
    hover_ = pick(w, false);
    if (!in.pressed) return;
    from_ = w; fromX_ = in.x; fromY_ = in.y; moved_ = false; addPick_ = false; grip_ = NoGrip; int hit = hover_;
    clicked_ = 0; room_ = 0; if (hit && roomy(hit, w)) { const bool only = chosen_.size() == 1 && selected(hit); const int next = only ? pick(w, true) : hit; room_ = only && next == hit ? 0 : next; hit = 0; }
    if (!hit) { if (!in.shift) { chosen_.clear(); point_ = -1; } drag_ = Drag::Box; return; }
    bool had = false; for (auto& i : level_.items) { float size; had |= selected(i.id) && (i.id == hit || (hits(i, w, size) && (size < ROOM || size >= VAST))); }
    if (in.shift) select(hit, true); else if (!had) select(hit, false); else addPick_ = true;
    clicked_ = hit;
    if (in.alt) { std::vector<Item> v = taken(); Vec2 mid{}; for (auto& i : v) mid = mid + i.centre() * (1 / float(v.size())); chosen_ = insert(level_, v, {}); numberTeensies(chosen_); twins_ = chosen_; twinsOf_ = mid; addPick_ = false; }
    drag_ = Drag::Move; before_ = level_; return;
  }

  if (std::fabs(in.x - fromX_) + std::fabs(in.y - fromY_) > 5) moved_ = true;
  if (one && (drag_ == Drag::Point || drag_ == Drag::Path || drag_ == Drag::Chain || drag_ == Drag::Turn || drag_ == Drag::Size)) { w = under(w, one->z); s = snap(w); }
  const Vec2 from = one ? under(from_, one->z) : from_;
  switch (drag_) {
    case Drag::Move: if (moved_) {
      const Item* lead = chosen_.empty() ? nullptr : before_.find(chosen_[0]); if (!lead) break;
      Vec2 a = lead->ground ? lead->points[0].at : lead->pos, by = snap(a + (w - from_) * (1 / deep(lead->z))) - a; if (in.shift) { if (std::fabs(by.x) > std::fabs(by.y)) by.y = 0; else by.x = 0; } if (grip_ == Across) by.y = 0; if (grip_ == Upward) by.x = 0;
      for (int id : chosen_) if (Item* i = level_.find(id)) if (const Item* o = before_.find(id); o && !i->locked) { i->pos = o->pos; i->points = o->points; i->shift(by); }
    } break;
    case Drag::Whole: if (moved_) pullWhole(w); break;
    case Drag::Point: if (one && point_ >= 0) one->points[size_t(point_)].at = s; break;
    case Drag::Path: if (Item* r = rider()) { const Vec2 to = snap(w) - pivotOf(*r); if (r->motion.kind != Motion::Steps) r->motion.to = to; else if (stride_ < int(r->motion.steps.size())) r->motion.steps[size_t(stride_)].to = to; } break;
    case Drag::Chain: if (one) pullChain(*one, *before_.find(one->id), point_, s); break;
    case Drag::Turn: if (one) { const Item* o = before_.find(one->id); const Vec2 mid = o->pos + heart(*o), a = from - mid, b = w - mid; float t = o->angle + std::atan2(b.y, b.x) - std::atan2(a.y, a.x); if (snap_ && !in.ctrl) t = std::round(t / (PI / 12)) * PI / 12; one->pos = o->pos; one->angle = o->angle; steady(*one, [&] { one->angle = std::remainder(t, 2 * PI); }); } break;
    case Drag::Size: if (one) {
      const Item* o = before_.find(one->id); Vec2 a = (from - o->pos).turned(-o->angle), b = (w - o->pos).turned(-o->angle); const Entry* e = catalog_.find(one->ref);
      if (e && e->metres()) { // its upper left corner stays where it is
        auto even = [&](float v, float least) { return std::clamp(e->dig() ? std::round(v) : v, least, 400.f); }; Vec2 was{std::fabs(o->scale.x), std::fabs(o->scale.y)}, now{even(was.x + b.x - a.x, 1), even(was.y - b.y + a.y, 1)}; one->scale = now; one->pos = o->pos + Vec2{(now.x - was.x) / 2, (was.y - now.y) / 2};
      } else if (e && e->area) { // so does this one, and it can be turned
        const Vec2 whole = e->to - e->from, was{std::fabs(o->scale.x) * whole.x, std::fabs(o->scale.y) * whole.y}, now{std::clamp(was.x + b.x - a.x, .5f, 400.f), std::clamp(was.y - b.y + a.y, .5f, 400.f)};
        auto corner = [&](Vec2 size) { return Vec2{(o->flip ? -e->to.x : e->from.x) * size.x / whole.x, e->to.y * size.y / whole.y}; };
        one->scale = {now.x / whole.x, now.y / whole.y}; one->pos = o->pos + (corner(was) - corner(now)).turned(o->angle);
      } else if (curved(*o)) { auto k = [&](float n, float d) { return in.shift ? std::clamp(std::fabs(d) < .05f ? 1.f : n / d, .05f, 50.f) : std::clamp(b.length() / std::max(.1f, a.length()), .05f, 50.f); }; Item to = *o; resize(to, {k(b.x, a.x), k(b.y, a.y)}); one->settings = to.settings; }
      else if (in.shift) { auto k = [](float n, float d) { return std::clamp(std::fabs(d) < .05f ? 1.f : n / d, .05f, 50.f); }; one->scale = {o->scale.x * k(b.x, a.x), o->scale.y * k(b.y, a.y)}; }
      else { // it grows from its own place; if that is close to the corner held, by how far the corner goes along its box
        const Vec2 d = home(*o).half * 2; const float across = d.length(), k = a.length() > across * .35f ? b.length() / std::max(.1f, a.length()) : 1 + ((b.x - a.x) * d.x - (b.y - a.y) * d.y) / std::max(.01f, across * across); one->scale = o->scale * std::clamp(k, .05f, 50.f); }
      for (float* k : {&one->scale.x, &one->scale.y}) *k = std::copysign(std::clamp(std::fabs(*k), .02f, 200.f), *k);
    } break;
    default: break;
  }
  if (in.down) return;
  if (drag_ == Drag::Box && !moved_ && room_) select(room_, in.shift);
  if (drag_ == Drag::Box && moved_) {
    const Vec2 a = screen(from_); Bounds r{{std::min(a.x, in.x), std::min(a.y, in.y)}, {std::max(a.x, in.x), std::max(a.y, in.y)}}; // on the screen, as the view can be turned
    for (auto& i : level_.items) if ((!i.locked || reaching()) && !tucked(i) && !selected(i.id)) { Bounds b = bounds(i); bool all = true; for (Vec2 c : {b.lo, b.hi, Vec2{b.lo.x, b.hi.y}, Vec2{b.hi.x, b.lo.y}}) { c = screen(c, i.z); all = all && c.x >= r.lo.x && c.y >= r.lo.y && c.x <= r.hi.x && c.y <= r.hi.y; } if (all) chosen_.push_back(i.id); }
  }
  if (drag_ == Drag::Move && moved_ && grip_ != Across && grip_ != Upward) for (int id : chosen_) if (Item* i = level_.find(id)) settle(*i);
  if (drag_ == Drag::Move && !moved_ && addPick_) select(pick(w, chosen_.size() == 1), false); // a second click reaches what lies beneath
  drag_ = Drag::None; grip_ = NoGrip;
}

// Marks drawn over the level.
void Editor::arrow(Vec2 a, Vec2 b, uint32_t c, float width) {
  a = screen(a) * ui_.s; b = screen(b) * ui_.s; Vec2 d = b - a; float n = d.length(); if (n < 8) return; d = d * (1 / n); Vec2 q{-d.y, d.x}; float h = 9 * ui_.s;
  if (n > 40 * ui_.s) { float t = std::fmod(ui_.time() * 90 * ui_.s / n, 1.f); gfx_.circle(a + (b - a) * t, (width + 1.5f) * ui_.s, fade(c, .9f * std::min(1.f, 6 * std::min(t, 1 - t)))); }
  gfx_.line(a, b - d * h, width * ui_.s, c); gfx_.triangle(b, b - d * h * 1.4f + q * h * .7f, b - d * h * 1.4f - q * h * .7f, c);
}
void Editor::outline(const Item& i, uint32_t c, float width) {
  if (i.ground) { size_t n = i.points.size(); for (size_t k = 0; k + (i.closed ? 0 : 1) < n; k++) edge(i.points[k].at, i.points[(k + 1) % n].at, i.z, width * ui_.s, i.points[k].edge == 3 ? fade(c, .45f) : c); return; }
  Box b = box(i); float o = grow_ / unit(); b.half = b.half + Vec2{o, o}; const Vec2 q[] = {b.point(-1, 1), b.point(1, 1), b.point(1, -1), b.point(-1, -1)};
  for (int k = 0; k < 4; k++) edge(q[k], q[(k + 1) % 4], i.z, width * ui_.s, c);
}
void Editor::drawItem(const Item& i, bool sel, bool hov) {
  const Entry* e = catalog_.find(i.ref); std::string file = e ? e->file : "";
  const bool hidden = e && faint(*e);
  uint32_t c = sel ? GOLD : hov ? 0xffffffff : file.find("cameramodifier") != std::string::npos || file.find("cammod") != std::string::npos ? 0xa060d0ff : file.find("checkpoint") != std::string::npos ? 0xc070ff70 : 0x90ffb060;
  grow_ = sel ? 16 * (1 - outBack(markAge_ / .24f)) : 0; if (sel || hov || hidden) outline(i, c, sel ? 2.5f : 1.5f); grow_ = 0;
  if (ahead(i.centre(), i.z) < 1) return;
  if (Vec2 away = !i.ground && stage_ ? stage_->drift(i) : Vec2{}; away.length() > .3f) { Vec2 a = screen(i.pos, i.z) * ui_.s, b = screen(i.pos + away, i.z) * ui_.s; gfx_.line(a, b, 1.5f * ui_.s, fade(c | 0xff000000, sel || hov ? .8f : .35f)); gfx_.circle(a, 4 * ui_.s, 0xff14233c); gfx_.circle(a, 2.5f * ui_.s, c | 0xff000000); } // moves by itself: where it belongs
  Vec2 p = screen(i.centre(), i.z);
  if (p.x < -200 || p.x > ui_.w() + 200 || p.y < -200 || p.y > 920) return;
  const float r = badge(i); if (r > 0) sign(gfx_, catalog_.mark(*e), p * ui_.s, r * ui_.s, sel || hov ? 1.f : .88f, sel);
  else if (!i.ground && (sel || hov || hidden)) { gfx_.circle(p * ui_.s, 5 * ui_.s, 0xff14233c); gfx_.circle(p * ui_.s, 3.5f * ui_.s, c); }
  if (const bool must = hov || (sel && chosen_.size() == 1); must || (hidden && names_ && unit() > 3)) { // its name, where there is room
    Bounds b = bounds(i); Vec2 t = r > 0 ? Vec2{p.x, p.y + r + 10} : screen({(b.lo.x + b.hi.x) / 2, i.ground ? b.hi.y : hidden ? i.pos.y : b.lo.y}, i.z); float y = r > 0 ? t.y : i.ground ? t.y - 12 : t.y + 14; const std::string name = i.name + (isStop(i) ? std::string(": ") + WAYS[wayOf(i)].name : "") + (i.locked ? " (locked)" : ""); const float w = gfx_.textWidth(name, 12 * .78f) + 12; Rect at{t.x - w / 2, y - 8, w, 16};
    auto taken = [&] { for (auto& [o, id] : labels_) if (at.x < o.x + o.w && o.x < at.x + at.w && at.y < o.y + o.h && o.y < at.y + at.h) return true; return false; }; if (!must && taken()) { at.y += 17; y += 17; if (taken()) return; } // one line lower at most
    gfx_.fill({at.x * ui_.s, at.y * ui_.s, at.w * ui_.s, at.h * ui_.s}, 0x9014233c); ui_.label(name, t.x, y, 12, c | 0xff000000, .5f); if (hidden) labels_.push_back({at, i.id}); }
}
void Editor::marks() {
  if (marked_ != chosen_) { if (!chosen_.empty()) ui_.noise(Sound::Select); marked_ = chosen_; markAge_ = 0; } markAge_ += ui_.dt;
  float s = ui_.s, u = unit(); Vec2 lo = world(0, 720), hi = world(ui_.w(), 0);
  if (grid_ && (cam_.turn || cam_.tilt)) { // the main plane, as far as it is around the middle of the view
    float g = step_; while (g * u < 14) g *= 5; float far_ = .8f * cam_.z, x0 = std::floor((cam_.x - far_) / g) * g, x1 = cam_.x + far_, y0 = std::floor((cam_.y - far_) / g) * g, y1 = cam_.y + far_;
    for (float x = x0; x <= x1; x += g) edge({x, y0}, {x, y1}, 0, s, std::fabs(x) < g / 2 ? 0x60ffffff : 0x20ffffff); for (float y = y0; y <= y1; y += g) edge({x0, y}, {x1, y}, 0, s, std::fabs(y) < g / 2 ? 0x60ffffff : 0x20ffffff);
  } else if (grid_) {
    float g = step_; while (g * u < 14) g *= 5;
    for (float x = std::floor(lo.x / g) * g; x < hi.x; x += g) { float q = screen({x, 0}).x * s; gfx_.fill({q, 0, 1, gfx_.height()}, std::fabs(x) < g / 2 ? 0x60ffffff : 0x18ffffff); }
    for (float y = std::floor(lo.y / g) * g; y < hi.y; y += g) { float q = screen({0, y}).y * s; gfx_.fill({0, q, gfx_.width(), 1}, std::fabs(y) < g / 2 ? 0x60ffffff : 0x18ffffff); }
  }
  labels_.clear(); for (auto& i : level_.items) if (!selected(i.id) && i.id != hover_ && !tucked(i)) drawItem(i, false, false);
  if (reaching()) for (auto& i : level_.items) if (i.locked && !selected(i.id) && i.id != hover_ && !tucked(i)) outline(i, 0xb0ffffff, 1.5f);
  for (auto& i : level_.items) if (selected(i.id)) drawItem(i, true, false); else if (i.id == hover_) drawItem(i, false, true);
  for (auto& i : stamp_) { outline(i, GOLD, 1.5f); drawChain(i, false); for (int id : i.links) for (auto& to : stamp_) if (to.id == id) arrow(onto(i.centre(), i.z), onto(to.centre(), to.z), 0xffff7ad0, 1.5f); if (i.motion.kind == Motion::Line) arrow(onto(i.centre(), i.z), onto(i.centre() + i.motion.to, i.z), 0xff70e0ff, 2); }
  if (ghost_ && ghost_->ground) { outline(*ghost_, GOLD, 2); for (auto& p : ghost_->points) gfx_.circle(screen(p.at, ghost_->z) * s, 4 * s, WHITE); if (!ghost_->points.empty()) { Bounds b = bounds(*ghost_); char t[60]; snprintf(t, 60, "%.4g x %.4g", double(b.hi.x - b.lo.x), double(b.hi.y - b.lo.y)); ui_.label(t, ui_.in.x + 16, ui_.in.y - 12, 13, WHITE); } }
  for (auto& i : level_.items) {
    if (tucked(i) || ahead(i.centre(), i.z) < 1) continue; bool sel = selected(i.id);
    for (int id : i.links) if (const Item* to = level_.find(id); to && ahead(to->centre(), to->z) >= 1) arrow(onto(i.centre(), i.z), onto(to->centre(), to->z), sel || selected(id) || tool_ == Tool::Link ? 0xffff7ad0 : 0x70ff7ad0, sel ? 2.5f : 1.5f);
    if (const Item* p = i.parent ? level_.find(i.parent) : nullptr; p && ahead(p->centre(), p->z) >= 1) arrow(onto(i.centre(), i.z), onto(p->centre(), p->z), sel || selected(i.parent) || tool_ == Tool::Attach ? 0xff9be86a : 0x609be86a, sel ? 2.5f : 1.5f);
    if (!i.motion.kind || level_.rests(i)) continue; const Vec2 mid = pivotOf(i);
    if (i.motion.kind == Motion::Line) { arrow(onto(mid, i.z), onto(mid + i.motion.to, i.z), sel ? 0xff70e0ff : 0x8070e0ff, 2); if (sel) for (int id : level_.crew(i)) if (const Item* o = level_.find(id)) { Item g = *o; g.shift(i.motion.to); outline(g, 0x8070e0ff, 1.5f); } }
    if (i.motion.kind && !stand_) drawGoing(i, sel);
    if (i.motion.kind == Motion::Steps) { drawSteps(atRest(i), sel); if (stand_ && sel) { outline(*stand_, 0x90ffffff, 1.5f); Bounds b = bounds(i); for (auto& o : stands_) { outline(o, 0x90ffffff, 1.5f); if (const Item* k = level_.find(o.id)) { const Bounds c = bounds(*k); b.lo = {std::min(b.lo.x, c.lo.x), std::min(b.lo.y, c.lo.y)}; b.hi = {std::max(b.hi.x, c.hi.x), std::max(b.hi.y, c.hi.y)}; } } const Vec2 p = screen({(b.lo.x + b.hi.x) / 2, b.hi.y}, i.z); char t[40]; snprintf(t, sizeof t, "End of step %d", stride_ + 1); const float w = gfx_.textWidth(t, 12 * .78f) + 14; const float y = p.y - (i.ground ? 34.f : 52.f); gfx_.fill({(p.x - w / 2) * s, (y - 9) * s, w * s, 18 * s}, 0xd014233c); ui_.label(t, p.x, y, 12, GOLD, .5f); }
      if (sel && timed() && (reel_.going || (reel_.at > 0 && !stand_))) { Level l; if (previewed(l)) for (int id : level_.crew(i)) if (const Item* g = l.find(id)) outline(*g, 0xffff5a3c, 2); } }
    if (i.motion.kind == Motion::Circle) { Vec2 c = mid + i.motion.to; float r = i.motion.to.length(); Vec2 q = screen({c.x + r, c.y}, i.z); for (int k = 1; k <= 48; k++) { float a = float(k) * PI / 24; Vec2 n = screen({c.x + r * std::cos(a), c.y + r * std::sin(a)}, i.z); gfx_.line(q * s, n * s, 2 * s, sel ? 0xff70e0ff : 0x8070e0ff); q = n; } }
    if ((i.motion.kind == Motion::Line || i.motion.kind == Motion::Circle) && sel) { Vec2 h = screen(mid + i.motion.to, i.z) * s; gfx_.circle(h, 7 * s, 0xff14233c); gfx_.circle(h, 5 * s, 0xff70e0ff); }
  }
  drawTrail(); if (GetAsyncKeyState('R') < 0 && active() && !ui_.typing() && !ui_.in.ctrl && page_ == Page::None && !ui_.overPanel()) drawReach();
  if (tool_ == Tool::Link) if (Item* i = only()) { Vec2 a = screen(i->centre(), i->z) * s; gfx_.line(a, Vec2{ui_.in.x, ui_.in.y} * s, 2 * s, 0xffff7ad0); }
  if (tool_ == Tool::Attach) for (int id : chosen_) if (const Item* i = level_.find(id)) gfx_.line(screen(i->centre(), i->z) * s, Vec2{ui_.in.x, ui_.in.y} * s, 2 * s, 0xff9be86a);
  for (auto& i : level_.items) drawChain(i, selected(i.id));
  if (Item* i = only()) effects(*i);
  if (Item* i = only(); i && !i->locked && tool_ == Tool::Select) {
    if (i->ground) for (size_t k = 0; k < i->points.size(); k++) { Vec2 p = screen(i->points[k].at, i->z) * s; bool on = int(k) == point_, h = int(k) == hoverPoint_; gfx_.circle(p, (on || h ? 7 : 5.5f) * s, 0xff14233c); gfx_.circle(p, (on || h ? 5.5f : 4) * s, on ? 0xffff6a3c : h ? GOLD : WHITE); }
    else { Chain path; chain(*i, path); Box b = box(*i); Vec2 t = screen(b.point(0, 1), i->z) * s, r = turner(b, i->z) * s, c = screen(b.point(1, -1), i->z) * s; if (const Entry* e = catalog_.find(i->ref); grips_ != Grips::Usual || (e && e->point())) path.lums = 1; /* no small ones then */ if (const Entry* e = catalog_.find(i->ref); grips_ == Grips::Usual && !(e && e->metres())) { gfx_.line(t, r, 2 * s, GOLD); gfx_.circle(r, 8 * s, 0xff14233c); gfx_.circle(r, 6 * s, hoverPoint_ == 1000 ? WHITE : GOLD); } if (!path.lums) gfx_.fill({c.x - 7 * s, c.y - 7 * s, 14 * s, 14 * s}, 0xff14233c); if (!path.lums) gfx_.fill({c.x - 5 * s, c.y - 5 * s, 10 * s, 10 * s}, hoverPoint_ == 1001 ? WHITE : GOLD); }
  }
  drawGizmo();
  if (Vec2 a, b; depthHandle(a, b)) { uint32_t c = hoverPoint_ == 3000 || drag_ == Drag::Depth ? WHITE : 0xff60d0ff; gfx_.line(a * s, b * s, 3 * s, c); gfx_.circle(b * s, 9 * s, 0xff14233c); gfx_.circle(b * s, 7 * s, c); if (const Item* i = level_.find(chosen_[0]); i && c == WHITE) { char t[32]; snprintf(t, 32, "Depth %.4g", double(i->z)); ui_.label(t, b.x + 16, b.y - 12, 13, WHITE); } }
  if (drag_ == Drag::Box && moved_) { Vec2 a = screen(from_), b{ui_.in.x, ui_.in.y}; Rect r{std::min(a.x, b.x) * s, std::min(a.y, b.y) * s, std::fabs(a.x - b.x) * s, std::fabs(a.y - b.y) * s}; gfx_.fill(r, 0x3070b0ff); }
}

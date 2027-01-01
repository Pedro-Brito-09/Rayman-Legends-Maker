#include "stage.h"
#include "recaps.h"
#include "shop.h"
#include <algorithm>
#include <set>
#include <cmath>

namespace {
constexpr const char* DIR = Cook::DIR;
constexpr DWORD FADE = 350; constexpr int FADE_FRAMES = 40; // from the end of the loading screen until the level is fully visible; both, as the game slows down behind other windows

/** The parts of an item that show while editing. */
bool looksSame(const Item& a, const Item& b) { return a.ref == b.ref && a.closed == b.closed && a.settings == b.settings && a.ground == b.ground; }
}

Stage::Stage(Cook& cook, std::wstring folder) : cook_(cook), game_(folder), folder_(folder + L"\\cache\\itf_cooked\\pc\\world\\leveleditor\\") {
  std::wstring at = folder; for (const wchar_t* p : {L"\\cache", L"\\itf_cooked", L"\\pc", L"\\world", L"\\leveleditor"}) { at += p; CreateDirectoryW(at.c_str(), nullptr); }
  WIN32_FIND_DATAW f; for (const wchar_t* left : {L"le_*.isc.ckd", L"t_*.tpl.ckd"}) if (HANDLE h = FindFirstFileW((folder_ + left).c_str(), &f); h != INVALID_HANDLE_VALUE) { do DeleteFileW((folder_ + f.cFileName).c_str()); while (FindNextFileW(h, &f)); FindClose(h); }
}
bool Stage::write(const char* name, const Bytes& b) {
  FILE* f = _wfopen((folder_ + std::wstring(name, name + strlen(name)) + L".isc.ckd").c_str(), L"wb");
  bool ok = f && fwrite(b.data(), 1, b.size(), f) == b.size(); if (f) ok &= fclose(f) == 0;
  if (!ok) error_ = "Cannot write into the game folder"; return ok;
}
void Stage::sweep() {
  std::set<std::string> wanted; for (auto& [id, v] : live_) { wanted.insert(v.name); if (!v.coming.empty()) wanted.insert(v.coming); }
  std::set<void*> done;
  for (auto& o : bridge::objects()) {
    if (!o.piece || gone_.count(o.name)) continue;
    if (o.name.rfind("le_", 0) == 0 && o.name.find('v') == std::string::npos) continue; // part of the level file itself, like ground on a moving platform
    bool thing = o.name.rfind("le_", 0) == 0 && !wanted.count(o.name), mood = o.name.rfind("level", 0) == 0 && o.name.rfind(moodName_ + "_", 0) != 0 && (moodNext_.empty() || o.name.rfind(moodNext_ + "_", 0) != 0);
    if (!thing && !mood) continue;
    gone_.insert(o.name); if (done.insert(o.piece).second) bridge::remove(o.piece);
  }
}
void Stage::endRace() { for (int k = 0; k < 300 && !race.stop(); k++) ::Sleep(1); }
bool Stage::writeTemplates() { for (auto& [file, t] : cook_.files()) if (!templates_.count(file)) { if (!Shop::write(game_, std::wstring(file.begin(), file.end()) + L".ckd", t.data(), t.size())) { error_ = "Cannot write into the game folder"; return false; } templates_.insert(file); } return true; }
void Stage::absent(int id, const Item& i, const char* why) {
  if (!absent_.insert(id).second || absent_.size() > 50) return; MEMORYSTATUSEX m{}; m.dwLength = sizeof m; GlobalMemoryStatusEx(&m); logf("missing: %s, %s, %s; %u MB of memory left for the game", i.name.c_str(), i.ref.c_str(), why, unsigned(m.ullAvailVirtual >> 20));
}
Strip Stage::filmOf(const std::string& ref) { const std::string scene = ref.substr(0, ref.find('#')); if (!scene.starts_with("world/pictures/")) return {}; auto f = films_.find(scene); if (f == films_.end()) { const Pack* p = cook_.pack(scene); f = films_.emplace(scene, p ? Strip::of(p->film) : Strip{}).first; } return f->second; }
/** The next picture of those that have several. They follow the clock of the run, so that they are the same in a replay and after a restart. */
void Stage::flip(const std::vector<bridge::Object>& all) {
  if (state_ == Editing) { const double t = double(GetTickCount64() % 86'400'000) / 1000; for (auto& [id, v] : live_) if (v.at && !v.shown.ground) if (const Strip f = filmOf(v.shown.ref); f.on()) bridge::setPicture(v.at, unsigned(f.at(t))); return; }
  if (filmed_.empty() || (state_ != Playing && state_ != Starting)) return; const double t = bridge::runClock(); for (auto& o : all) if (o.kind == bridge::Kind::Actor) { const auto f = filmed_.find(o.name); if (f != filmed_.end()) bridge::setPicture(o.at, unsigned(f->second.at(t))); }
}
bool Stage::load(const Level& l, bool play, const Vec2* from) {
  if (next_) { next_.reset(); bridge::keepFiles(true); }
  films_.clear(); filmed_.clear(); if (play) for (auto& i : l.items) if (!i.ground) if (const Strip f = filmOf(i.ref); f.on()) filmed_[Cook::liveName(i.id)] = f;
  if (failNext) { failNext = false; error_ = "this is a test"; return false; }
  aside_ = {}; bool first = true; for (auto& i : l.items) { std::vector<Vec2> all{i.pos}; for (auto& p : i.points) all.push_back(p.at); for (Vec2 p : all) { aside_ = {first ? p.x : std::min(aside_.x, p.x), first ? p.y : std::max(aside_.y, p.y)}; first = false; } } aside_.y += 60;
  if (look_) from = &aside_; cook_.keepStart = look_; // whoever plays begins out of sight: the game does not let them be moved at once
  // Never the file of the level that is still open: the game would mix the two up and crash. And no name twice, also not another day: the game remembers Teensies and cups by it, and whoever plays a level would have those of the last one.
  static const std::string DAY = [] { FILETIME t; GetSystemTimeAsFileTime(&t); return std::to_string(((uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime) / 10000000); }();
  Bytes b; std::string name = (play ? "le_play" : "le_edit") + DAY + "n" + std::to_string(++turn_);
  std::string mood = "level" + std::to_string(++serial_); // tells this load from the one before, which may still be showing
  if (!cook_.level(l, play, from, b, mood)) { error_ = cook_.error(); return false; } bridge::songs(cook_.songs());
  if (!write(name.c_str(), b)) return false;
  if (!writeTemplates()) return false; absent_.clear();
  if (!before2_.empty()) DeleteFileW((folder_ + std::wstring(before2_.begin(), before2_.end()) + L".isc.ckd").c_str()); before2_ = before1_; before1_ = name;
  endRace(); bridge::endRunClock(); bridge::hush(false, false); bridge::still(false); bridge::noPauseMenu(false); bridge::allowSaving(false); watching_ = false;
  for (auto& [id, v] : live_) if (v.piece) for (void* p : v.parts) bridge::remove(p);
  live_.clear(); moodName_ = mood; moodNext_.clear(); sweep();
  file_ = DIR + name + ".isc"; loads_ = bridge::loads(); bridge::stayIn(file_);
  bridge::goals(l.goals.bronze, l.goals.silver, l.goals.gold, play ? l.goals.teensies : -1); { const Recap* k = play ? recapOf(l.recap.c_str()) : nullptr; bridge::recap(k ? k->scene : nullptr); } bridge::loadLevel(file_);
  live_.clear(); partOf_.clear(); ready_ = 0; began_ = last_ = GetTickCount(); sawLoading_ = false; finished_ = false; playTime_ = 0; mood_ = l.mood;
  placed_ = false; if (!play) for (auto& i : l.items) { Live v; v.shown = i; v.name = Cook::liveName(i.id); live_[i.id] = std::move(v); }
  return true;
}
bool Stage::backdrop(const std::string& scene, Vec2 at) {
  for (auto& o : bridge::objects()) if (o.name.rfind("le_backdrop", 0) == 0 && o.piece) bridge::remove(o.piece); // the names are free of the letter that marks what sweep() may take
  if (scene.empty()) return true; const std::string name = "le_backdrop" + std::to_string(++serial_); Bytes b;
  if (!cook_.backdrop(scene, name, at, b)) { error_ = cook_.error(); return false; } return write(name.c_str(), b) && bridge::spawn(DIR + name + ".isc");
}
void Stage::endDemo() { if (alive_ && !rest_.empty()) bridge::park(rest_[0]); alive_ = false; for (auto& o : bridge::objects()) if (o.name.rfind("le_demo", 0) == 0) bridge::remove(o.piece ? o.piece : o.at); }
bool Stage::demo(const std::vector<int>& effects, const std::string& tone) {
  endDemo(); if (state_ != Editing) return false; const std::string name = "le_demo" + std::to_string(++serial_); Bytes b; if (!cook_.demo(effects, tone, name, DEMO, b)) { error_ = cook_.error(); logf("! no preview: %s", error_.c_str()); return false; }
  if (rest_.empty()) rest_ = bridge::joined(); counters_ = true; return alive_ = writeTemplates() && write(name.c_str(), b) && bridge::spawn(DIR + name + ".isc");
}
bool Stage::editAnew(const Level& l) { Level none; none.name = l.name; none.mood = l.mood; if (!edit(none)) return edit(l); next_ = std::make_unique<Level>(l); bridge::keepFiles(false); return true; }
bool Stage::edit(const Level& l) { alive_ = counters_ = false; rest_.clear(); look_ = false; if (!load(l, false, nullptr)) return false; state_ = Loading; return true; }
/** The game starts from nothing with every level. Should it not, what is left of an earlier run does not count. After the exit was reached, the most seen counts: the game takes everything away again once it has added it up. */
void Stage::count(bool running) {
  const bridge::Haul h = bridge::haul(); if (h.lums < before_.lums) before_.lums = 0; if (h.freed < before_.freed) before_.freed = 0; if (!running) return;
  const bridge::Haul now{h.lums - before_.lums, h.freed - before_.freed}; if (reached_) got_ = {std::max(got_.lums, now.lums), std::max(got_.freed, now.freed)}; else got_ = now;
}
/** Between the level being visible and the start. True once the players may go. */
bool Stage::begin(double step) {
  std::vector<Vec2> now = bridge::players(); bool calm = !now.empty() && now.size() == stood_.size(); for (size_t k = 0; calm && k < now.size(); k++) calm = (now[k] - stood_[k]).length() < .02f; stood_ = std::move(now);
  calm_ = calm ? calm_ + step : 0; waited_ += step; race.ready();
  if (wait_ == Wait::Settle) { if (calm_ < .25 && waited_ < 4) return false; wait_ = Wait::Count; left_ = counts_ ? 3 * COUNT : 0; } else left_ -= step; // on a platform that moves nobody ever stands still
  if (left_ > 0) return false; wait_ = Wait::Over; logf("go, %.2f s after the level showed", waited_); return true;
}
/** The game takes away what is attached only when the other thing is deleted, and it never deletes what was picked up, broken or beaten: it switches that off. After a restart both are back. */
void Stage::untie(const std::vector<bridge::Object>& all) {
  std::map<std::string, bool> on; std::map<int, std::vector<const bridge::Object*>> parts; for (auto& o : all) if (o.name.rfind("le_", 0) == 0) { on.emplace(o.name, o.on); if (o.name.back() != 'm') parts[Cook::idOf(o.name)].push_back(&o); }
  for (auto& [by, id] : ties_) { auto k = on.find(by); if (k == on.end()) continue; for (auto kind : {bridge::Kind::Actor, bridge::Kind::Ground}) for (auto* o : parts[id]) if (o->kind == kind) bridge::banish(o->at, !k->second); }
}
/** Where several things Murphy can do are in reach the game takes any of them. */
void Stage::help(const std::vector<bridge::Object>& all) {
  bridge::minds(); bridge::murphyLeaves(); if (jobs_.empty()) return; const std::vector<Vec2> who = bridge::joined(); if (who.empty()) return;
  std::map<std::string, const bridge::Object*> named; for (auto& o : all) if (o.kind == bridge::Kind::Actor && o.name.rfind("le_", 0) == 0) named.emplace(o.name, &o);
  auto get = [&](const std::string& n) { auto k = named.find(n); return k == named.end() ? nullptr : k->second; };
  std::vector<Cook::Reach> at; for (auto& j : jobs_) { auto *a = get(j.what.from), *b = get(j.what.to), *own = get(j.what.owner); Cook::Reach r{1e6f, j.what.zone == helped_}; if (own && own->on && a && b && !(j.what.once && j.done > 0)) { r.away = 1e5f; for (Vec2 p : who) r.away = std::min(r.away, Cook::apart(p, a->pos, b->pos)); } at.push_back(r); }
  const std::vector<unsigned> ranks = Cook::rank(at); for (size_t k = 0; k < jobs_.size(); k++) if (auto* z = get(jobs_[k].what.zone)) { jobs_[k].done = bridge::rankZone(z->at, ranks[k]); if (ranks[k] == jobs_.size()) helped_ = jobs_[k].what.zone; }
}
bool Stage::play(const Level& l, const Vec2* from, std::vector<int> exits, bool watch, bool countdown) { settle(); counts_ = countdown; menu_ = false; look_ = watch; exits_.clear(); for (int id : exits) exits_.push_back(Cook::liveName(id)); reached_ = there_ = sure_ = again_ = false; bent_.clear(); for (auto& i : l.items) if (i.ground && i.motion.shapes()) { Bent b; b.own = i; std::vector<Vec2> at; cook_.outline(i, at, b.base, b.sign); b.on = Motion::spots(i.points, at, i.closed); bent_.push_back(std::move(b)); } ties_.clear(); for (auto& i : l.items) if (i.parent && i.leaves) ties_.push_back({Cook::liveName(i.parent), i.id}); cook_.cheers = bridge::cheers(); if (!load(l, true, from)) return false; watching_ = watch; watchAt_ = 0; jobs_.clear(); helped_.clear(); for (auto& j : cook_.jobs()) jobs_.push_back({j}); teensies_ = cook_.teensies(); got_ = {}; before_ = bridge::haul(); state_ = Starting; bridge::freeCamera(); return true; }
void Stage::leave() { endRace(); bridge::endRunClock(); bridge::hush(false, false); watching_ = false; state_ = Off; live_.clear(); partOf_.clear(); moodName_ = "level"; moodNext_.clear(); sweep(); bridge::still(false); bridge::noPauseMenu(false); bridge::freeCamera(); bridge::stayIn(""); }

bool Stage::measured(const Item& i) const { auto s = shapes_.find(i.id); return state_ == Editing && s != shapes_.end() && s->second.ref == i.ref && s->second.settings == i.settings; }
bool Stage::box(const Item& i, Vec2& mid, Vec2& half) const {
  auto s = shapes_.find(i.id); if (s == shapes_.end() || s->second.ref != i.ref) return false;
  Vec2 k{std::fabs(i.scale.x), std::fabs(i.scale.y)}; mid = {s->second.mid.x * k.x * (i.flip ? -1.f : 1.f), s->second.mid.y * k.y}; half = {s->second.half.x * k.x, s->second.half.y * k.y}; return true;
}
Vec2 Stage::drift(const Item& i) const { auto v = live_.find(i.id); return state_ == Editing && v != live_.end() && v->second.at ? v->second.drift : Vec2{}; }
int Stage::covers(const Item& i, Vec2 w, float reach, bool (*solid)(const std::string&, Vec2)) const { auto v = live_.find(i.id); return state_ == Editing && v != live_.end() && v->second.at ? bridge::covers(v->second.at, w, reach, solid) : -1; }
void Stage::learn(const Item& i, const bridge::Object& o) {
  Vec2 size = o.hi - o.lo, k{std::fabs(o.scale.x), std::fabs(o.scale.y)}; if (i.ground || !(size.x >= 0 && size.y >= 0 && size.x < 400 && size.y < 400) || k.x < .001f || k.y < .001f) return;
  float quarter = std::round(o.angle / 1.5707963f), off = std::fabs(o.angle - quarter * 1.5707963f); bool straight = off < .005f; Shape& s = shapes_[i.id]; if (s.ref != i.ref || s.settings != i.settings) s = {i.ref, i.settings, {}, {}, false};
  if (!straight && s.sure) return; // turning does not change what it is
  Vec2 half = size * .5f, mid = ((o.lo + o.hi) * .5f - o.pos).turned(-o.angle); float c = std::fabs(std::cos(o.angle)), n = std::fabs(std::sin(o.angle)), d = c * c - n * n;
  if (straight) { if (int(quarter) % 2) std::swap(half.x, half.y); }
  else if (std::fabs(d) > .35f) half = {std::clamp((half.x * c - half.y * n) / d, .1f, half.x / c), std::clamp((half.y * c - half.x * n) / d, .1f, half.y / c)};
  else { float all = (half.x + half.y) / 2 / (c + n); half = {all, all}; } // around 45 degrees every shape gives nearly the same box
  s.mid = {mid.x / k.x * (o.flip ? -1.f : 1.f), mid.y / k.y}; s.half = {half.x / k.x, half.y / k.y}; s.sure = straight;
}

void Stage::drop(const std::string& name, void* at, void* piece, const std::vector<void*>& parts) {
  gone_.insert(name);
  for (void* p : parts) { bridge::remove(p); partOf_.erase(p); }
  if (piece) bridge::remove(piece); else if (at) bridge::remove(at);
}
void Stage::respawn(Live& v, const Item& i) {
  std::string name = Cook::liveName(i.id) + "v" + std::to_string(++serial_); Bytes b;
  films_.clear(); v.since = GetTickCount(); v.comingItem = i; v.failed = v.stale = false;
  if (!cook_.piece(i, name, b)) { v.shown = i; v.failed = true; absent(i.id, i, cook_.error().c_str()); return; } // e.g. an outline without area
  if (!writeTemplates() || !write(name.c_str(), b) || !bridge::spawn(DIR + name + ".isc")) return;
  v.coming = name;
}
void Stage::moved(Live& v, const Item& i) {
  if (i.ground) {
    bool sameCount = i.points.size() == v.shown.points.size(), edges = sameCount;
    for (size_t k = 0; sameCount && k < i.points.size(); k++) edges &= i.points[k].edge == v.shown.points[k].edge;
    if (!sameCount || !edges) return respawn(v, i);
    if (i.points != v.shown.points) {
      std::vector<Vec2> p; for (auto& q : i.points) p.push_back(q.at);
      if (!bridge::reshape(v.at, p, i.closed)) return respawn(v, i);
    }
    if (i.z != v.shown.z) bridge::moveDepth(v.at, i.z);
  } else {
    if (i.scale != v.shown.scale || i.flip != v.shown.flip) { if (!v.parts.empty()) return respawn(v, i); bridge::setScale(v.at, i.scale); bridge::setFlip(v.at, i.flip); }
    if (i.pos != v.shown.pos || i.angle != v.shown.angle || i.z != v.shown.z) {
      bridge::move(v.at, i.pos, i.z, i.angle);
      float turn = i.angle - v.shown.angle;
      for (auto& o : bridge::objects()) if (std::find(v.parts.begin(), v.parts.end(), o.at) != v.parts.end()) bridge::move(o.at, i.pos + (o.pos - v.shown.pos).turned(turn), o.z + i.z - v.shown.z, o.angle + turn);
    }
  }
  v.shown = i;
}

void Stage::frame(const Level& l, const std::vector<const Item*>& extra, bool busy) {
  if (state_ == Off) return;
  DWORD now = GetTickCount(); last_ = now;
  static const double tick = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return 1.0 / double(f.QuadPart); }(); LARGE_INTEGER q; QueryPerformanceCounter(&q); double exact = double(q.QuadPart) * tick, step = std::clamp(exact - exact_, 0.0, .1); exact_ = exact; // GetTickCount only moves every 16 ms
  auto all = bridge::objects();
  if (state_ == Loading || state_ == Starting) {
    bool here = next_ != nullptr; /* an empty level has no sky */ for (auto& o : all) here |= o.name == moodName_ + "_sky";
    bool player = false; for (auto& o : all) player |= o.name == "rayman" || o.name == "camera";
    sawLoading_ |= bridge::activeViews() > 1 || now - began_ > 20000; // until then the previous level is still showing
    if (bridge::loads() == loads_ || !sawLoading_ || !here || !player || bridge::activeViews() > 1) ready_ = 0; else if (!ready_) { ready_ = now; frames_ = 0; }
    if (next_) { if (ready_ && ++frames_ > FADE_FRAMES && now - ready_ > 900) { const auto l2 = std::move(next_); bridge::keepFiles(true); if (!edit(*l2)) state_ = Editing; } }
    else if (ready_ && ++frames_ > FADE_FRAMES && now - ready_ > FADE + slowPc) { state_ = state_ == Loading ? Editing : Playing; logf("level ready after %.1f s", float(now - began_) / 1000); }
  }
  sweep(); if (state_ == Starting) { count(false); if (sawLoading_ && bridge::loads() != loads_) bridge::runClock(0, false); } // everything waits at its start for the run
  if (watching_ && state_ == Playing) bridge::runClock(watchAt_, false);
  if ((state_ == Playing || state_ == Starting) && !bent_.empty()) bend(all);
  flip(all); if (state_ == Playing && !ties_.empty()) untie(all); if (state_ == Playing) help(all);
  if (watching_ && state_ == Starting) { if (ready_) bridge::hush(false, true); return; }
  if (watching_ && state_ == Playing) { bridge::park(aside_); if (bridge::leftLevel()) { finished_ = true; reached_ = false; } else race.look(watchAt_); return; }
  menu_ = bridge::pauseSteps() != menuSteps_; menuSteps_ = bridge::pauseSteps();
  if (state_ == Playing) {
#ifdef EDITOR_TEST
    bridge::doings();
#endif
    if (bridge::restarting()) { if (!again_) { before_ = bridge::haul(); restartAt_ = now; } if (now - restartAt_ > 700) bridge::runClock(0, false); /* not before the screen is dark */ got_ = {}; count(false); again_ = true; ready_ = now; frames_ = 0; race.stop(); return; }
    count(!again_); if (again_) bridge::runClock(0, false);
    if (again_ && !bridge::leftLevel()) { // a new run, which begins when the level can be seen, as the first one did
      if (++frames_ <= FADE_FRAMES || now - ready_ <= FADE) return;
      runs_++; again_ = reached_ = there_ = sure_ = false; logf("the player restarted after %.3f s", playTime_); playTime_ = reachedAt_ = 0; settle();
    } else if (again_) { finished_ = true; reached_ = false; return; }
    if (wait_ != Wait::Over) { if (bridge::leftLevel()) { finished_ = true; reached_ = false; return; } bridge::runClock(0, false); if (!begin(step)) return; step = 0; bridge::runClock(0, true); bridge::startsHere(); }
    bool there = false; for (auto& e : all) if (std::find(exits_.begin(), exits_.end(), e.name) != exits_.end()) for (auto& o : all) if (o.name == "rayman" || o.name == "globox") there |= std::fabs(o.pos.x - e.pos.x) < 4 && std::fabs(o.pos.y - e.pos.y) < 6;
    if (bridge::Exit e = bridge::exits(); e != bridge::Exit::None) { sure_ = true; there = e == bridge::Exit::Entered; } else if (sure_) there = there_; // only if the level has none of the game's exits does it matter who stands where
    if (there && !there_ && !(sure_ && reached_)) { reachedAt_ = std::max(playTime_, .001); if (sure_) logf("a player went into the exit after %.3f s", reachedAt_); } // the score screen after it does not count
    there_ = there; reached_ |= there; playTime_ += step; if (bridge::leftLevel()) { finished_ = true; if (!sure_ && bridge::gaveUp()) reached_ = false; logf("picked up %d lums, freed %d of %d Teensies", got_.lums, got_.freed, teensies_); } else race.frame(playTime_); return; }
  if (state_ == Starting) return;

  // Match the game's objects with our items.
  std::map<std::string, const bridge::Object*> named; std::set<void*> present;
  for (auto& o : all) { present.insert(o.at); if (o.name.rfind("le_", 0) == 0 || o.name.rfind("level", 0) == 0) named[o.name] = &o; }
  for (auto& [id, v] : live_) {
    if (!v.coming.empty()) if (auto n = named.find(v.coming); n != named.end()) {
      drop(v.name, v.at, v.piece, v.parts); v.parts.clear(); v.name = v.coming; v.coming.clear(); v.shown = v.comingItem; v.at = nullptr; v.born = now;
      DeleteFileW((folder_ + std::wstring(v.name.begin(), v.name.end()) + L".isc.ckd").c_str());
    }
    auto n = named.find(v.name); v.at = n == named.end() ? nullptr : n->second->at; v.piece = v.at ? n->second->piece : nullptr;
    if (v.at) { const bridge::Object& o = *n->second; if (v.met != v.at) { v.met = v.at; v.came = o.scale; v.cameFlip = o.flip; } if (o.scale == v.came && o.flip == v.cameFlip) learn(v.shown, o); /* the box the game tells stays as it was when a thing is only resized or mirrored */ Vec2 d = n->second->pos - v.shown.pos; v.drift = !v.shown.ground && cook_.stays(v.shown) == 2 && d.length() > .15f && d.length() < 40 ? d : Vec2{}; }
    std::erase_if(v.parts, [&](void* p) { return !present.count(p); });
  }
  for (auto i = partOf_.begin(); i != partOf_.end();) i = present.count(i->first) ? std::next(i) : partOf_.erase(i);
  // Some things bring others along, like a door its cups. The game does not say whose they are, but they appear right at their owner.
  static const std::set<std::string> SYSTEM{"rayman", "globox", "camera", "drcplayer", "scorelum", "prisonermedal", "trail_tiny", "dialogballoon_character"};
  for (auto& o : all) {
    if (partOf_.count(o.at) || o.name.rfind("le_", 0) == 0 || o.name.rfind("level", 0) == 0 || SYSTEM.count(o.name) || o.name.rfind("scorehud", 0) == 0 || o.name.rfind("teensy_", 0) == 0) continue;
    Live* owner = nullptr; float best = 12; int who = 0; if (o.name.rfind("painted", 0) == 0) if (auto v = live_.find(atoi(o.name.c_str() + 7)); v != live_.end()) { owner = &v->second; who = v->first; }
    for (bool recent : {true, false}) if (!owner) for (auto& [id, v] : live_) if (!v.shown.ground && v.at && (!recent || now - v.born < 1500)) if (float d = (v.shown.pos - o.pos).length(); d < best) { best = d; owner = &v; who = id; }
    partOf_[o.at] = who; if (owner) owner->parts.push_back(o.at);
  }
  if (state_ != Editing) return;
  if (counters_ && !alive_) for (auto& o : all) if (o.name.rfind("scorehud", 0) == 0) bridge::remove(o.at); // once time has run they would stay on the screen, half gone. The next level brings new ones
  bridge::noPauseMenu(true); bridge::still(!alive_); if (alive_ && !rest_.empty()) bridge::park(rest_[0]); // the ground sleeps while nobody looks at it, and they would fall

  for (auto i = live_.begin(); i != live_.end();) {
    if ((l.find(i->first) && !hidden.count(i->first)) || std::any_of(extra.begin(), extra.end(), [&](const Item* e) { return e->id == i->first; }) || !i->second.coming.empty()) { ++i; continue; }
    drop(i->second.name, i->second.at, i->second.piece, i->second.parts); i = live_.erase(i);
  }
  if (!placed_) { // things walked, fell or died while the level was opening
    placed_ = true; for (auto& [id, v] : live_) if (!v.shown.ground && v.coming.empty()) { if (v.at && cook_.stays(v.shown) != 2) bridge::move(v.at, v.shown.pos, v.shown.z, v.shown.angle); else respawn(v, v.shown); }
  }
  int made = 0;
  auto follow = [&](const Item& it) {
    auto n = live_.find(it.id); Item other; if (reeling && n != live_.end() && !n->second.parts.empty() && it.scale != n->second.shown.scale) { other = it; other.scale = n->second.shown.scale; } const Item& i = other.id ? other : it;
    if (n == live_.end()) { if (made++ < 8) respawn(live_[i.id], i); return; } // a few per frame, so pasting much does not freeze the game
    Live& v = n->second;
    if (!v.coming.empty()) { if (now - v.since > 5000) { absent(it.id, i, "the game did not load it"); v.coming.clear(); } return; }
    if (!v.at && v.failed && !(i == v.shown)) { if (now - v.since > 60) respawn(v, i); return; } // e.g. a line whose first two points were at the same place
    if (!v.at && v.failed && !i.ground) { if (now - v.since > 3000) respawn(v, i); return; } // perhaps its file could only not be read just then
    if (!v.at) { if (now - v.since > 5000 && now - ready_ > 5000) { absent(it.id, i, "it is no longer there"); respawn(v, i); } return; }
    if (!looksSame(i, v.shown)) { if (!busy && now - v.since > 120) respawn(v, i); return; }
    if (i.pos != v.shown.pos || i.z != v.shown.z || i.angle != v.shown.angle || i.scale != v.shown.scale || i.flip != v.shown.flip || i.points != v.shown.points) {
      int stays = cook_.rooted(i) || cook_.digs(i.ref) ? 2 : cook_.stays(i); if (stays == 2) { if (!reeling && now - v.since > 100) respawn(v, i); return; }
      if (now - v.since > 60 || !busy) { moved(v, i); if (stays) { v.stale = true; v.since = now; } }
    } else if (v.stale && !busy && !reeling && now - v.since > 250) respawn(v, i);
  };
  for (auto& i : l.items) if (!hidden.count(i.id)) follow(i);
  for (const Item* e : extra) follow(*e);
  // Sky, light and picture effects come and go as one.
  if (!moodNext_.empty() && named.count(moodNext_ + "_sky")) {
    std::set<void*> old; for (auto& [name, o] : named) if (name.rfind(moodName_ + "_", 0) == 0) { gone_.insert(name); if (old.insert(o->piece ? o->piece : o->at).second) bridge::remove(o->piece ? o->piece : o->at); }
    moodName_ = moodNext_; moodNext_.clear(); mood_ = moodComing_;
  }
  if (moodNext_.empty() && !(l.mood == mood_) && now - moodSince_ > 200) {
    Bytes b; std::string name = "level" + std::to_string(++serial_); moodSince_ = now; moodComing_ = l.mood;
    if (cook_.mood(l.mood, name, b) && write(("le_" + name).c_str(), b) && bridge::spawn(DIR + ("le_" + name) + ".isc")) moodNext_ = name;
  }
}

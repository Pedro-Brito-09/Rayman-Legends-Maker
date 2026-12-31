// Paintings inside a level: they show another shared level, and whoever jumps into one is taken there.
#include "editor.h"
#include <windows.h>
#include <algorithm>
#include <mutex>
#include <thread>
#include "shop.h"

namespace {
std::mutex lock; std::string wentInto;
void went(const char* name, bool inside) { const std::string n = name; if (!inside || !n.ends_with("_node") || !Cook::idOf(n.substr(0, n.size() - 5))) return; std::lock_guard<std::mutex> hold(lock); wentInto = n; }
constexpr const char* NOTHING = "lvl1_none"; // the picture of a level that is not known yet
}

void Editor::readyPortraits() {
  bridge::onPainting(went); const std::wstring at = Shop::folder(folder_); WIN32_FIND_DATAW f; std::vector<std::wstring> old;
  if (HANDLE h = FindFirstFileW((at + L"lvl1_*").c_str(), &f); h != INVALID_HANDLE_VALUE) { do old.push_back(f.cFileName); while (FindNextFileW(h, &f)); FindClose(h); } for (auto& n : old) DeleteFileW((at + n).c_str());
  Canvas c(64, 64); for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { const float k = float(y) / 63; c.at(x, y) = {.16f + .1f * k, .22f + .16f * k, .36f + .16f * k, 1}; } const Bytes b = c.cook(); Shop::write(folder_, L"lvl1_none.tga.ckd", b.data(), b.size());
  cook_->blank = NOTHING; // there from the start: the game waits forever for a picture that is missing
}
std::string Editor::portraitOf(const Item& i) { const Value* v = i.setting(Cook::LEADS); std::string id; if (v) for (char c : v->str()) if (id.size() < 40 && (isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_')) id += c; return id; }
bool Editor::portraitsReady(const Level& l) const { for (auto& i : l.items) if (Cook::painting(i)) if (const std::string id = portraitOf(i); !id.empty()) { auto p = portraits_.find(id); if (p == portraits_.end() || p->second.state < Portrait::Shown) return false; } return true; }
/** Asks once for all levels that paintings in `l` lead to and nothing is known about. */
void Editor::fetchPortraits(const Level& l) {
  std::string all; std::vector<std::string> ids; 
  for (auto& i : l.items) if (Cook::painting(i) && ids.size() < 20) if (const std::string id = portraitOf(i); !id.empty() && !portraits_.count(id)) { portraits_[id]; ids.push_back(id); all += (all.empty() ? "" : ",") + id; } if (ids.empty()) return;
  connect(); online_.ask("GET", "/levels?ids=" + all, "", [this, ids](int status, const Value& v, const std::string&) {
    for (auto& id : ids) {
      Portrait& p = portraits_[id]; if (status != 200) { p.state = Portrait::Failed; p.again = GetTickCount() + 60000; continue; } const Value* l = nullptr; for (auto& k : v["levels"].items()) if (k["id"].str() == id) l = &k;
      if (!l) { p.state = Portrait::Gone; p.again = GetTickCount() + 300000; continue; } p.name = (*l)["name"].str(); p.by = (*l)["author"].str(); p.hard = std::clamp((*l)["hard"].i(), 0, 5); const std::string pic = (*l)["pic"].str();
      if (pic.empty()) { showPortrait(id, NOTHING); continue; } char key[40]; snprintf(key, sizeof key, "lvl1_%08x%08x", stringId(id), stringId(id + " " + pic));
      online_.ask("GET", "/levels/" + id + "/picture", "", [this, id, key = std::string(key)](int status, const Value&, const std::string& file) {
        Canvas c; if (status != 200 || !gfx_.pixels({file.begin(), file.end()}, c)) return showPortrait(id, NOTHING); auto made = std::make_shared<std::atomic<int>>(0); portraits_[id].made = made; portraits_[id].key = key;
        std::thread([made, key, folder = folder_, c = std::move(c)] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); const Bytes b = Gallery::paint(c).cook(); *made = Shop::write(folder, std::wstring(key.begin(), key.end()) + L".tga.ckd", b.data(), b.size()) ? 1 : 2; }).detach();
      }, true);
    }
  });
}
void Editor::showPortrait(const std::string& id, const std::string& key) {
  Portrait& p = portraits_[id]; p.state = Portrait::Shown; p.made.reset(); cook_->portraits[id] = {key, p.hard};
  if (stage_ && stage_->state() == Stage::Editing) for (auto& i : level_.items) if (Cook::painting(i) && portraitOf(i) == id) stage_->renew(i.id);
}
/** Once a frame. */
void Editor::portraitFrame(float dt) {
  for (auto& [id, p] : portraits_) if (p.made && *p.made) showPortrait(id, *p.made == 1 ? p.key : NOTHING);
  if (stage_ && stage_->state() == Stage::Editing && (portraitWait_ -= dt) < 0) { portraitWait_ = .5f; const DWORD now = GetTickCount(); std::erase_if(portraits_, [&](auto& p) { return (p.second.state == Portrait::Failed || p.second.state == Portrait::Gone) && int(now - p.second.again) > 0; }); fetchPortraits(level_); }
  if (later_ && ((laterWait_ -= dt) < 0 || portraitsReady(laterLevel_))) { auto go = std::move(later_); later_ = nullptr; go(); }
  const bool out = !level_.hub.empty() && stage_ && stage_->state() == Stage::Playing && !watching_ && stage_->reachedExit(); hubOut_ = out ? hubOut_ + dt : 0; if (hubOut_ > .9f) { hubOut_ = 0; stage_->complete(stage_->playTime()); } // out of a hub without the score screen
  std::string in; { std::lock_guard<std::mutex> hold(lock); in.swap(wentInto); } if (in.empty() || !stage_ || stage_->state() != Stage::Playing || watching_ || throughAt_ > 0) return;
  const Item* i = level_.find(Cook::idOf(in.substr(0, in.size() - 5))); if (!i || !Cook::painting(*i)) return; const std::string id = portraitOf(*i); const Value* c = i->setting(Cook::COMPLETES); const bool counts = c && c->truthy() && level_.hub.empty(); throughSpot_ = {i->pos.x, i->pos.y - Cook::ABOVE * std::fabs(i->scale.y) / Cook::TALL + 1.2f};
  logf("a player jumped into the painting of %s after %.3f s", id.c_str(), stage_->clock());
  if (id.empty()) { if (counts) stage_->complete(stage_->clock()); else say("This painting leads nowhere yet", true); return; }
  throughAt_ = std::max(stage_->clock(), .001); throughCounts_ = counts; through_ = stage_->run(); fetchLevel(id, true, {}, true);
}
/** The level behind a painting cannot be had. */
void Editor::notThrough(const std::string& why) { const double at = throughAt_; throughAt_ = 0; if (throughCounts_ && stage_->state() == Stage::Playing && stage_->run() == through_) stage_->complete(at); say(why, true); }
/** Goes on to the next level, after what it takes to leave this one. */
void Editor::goThrough(std::function<void()> go) {
  const double at = throughAt_; throughAt_ = 0; if (stage_->state() != Stage::Playing || stage_->run() != through_) return; // left or started again meanwhile
  auto next = [this, go] { const bool own = !visiting_ && !guest_ && !trip_; if (!level_.hub.empty()) leaveHub(own); if (own) { trip_ = std::make_unique<Trip>(Trip{level_, kept_, undo_, redo_, file_, dirty_}); } go(); };
  if (!throughCounts_) return next(); onward_ = next; stage_->complete(at);
}
/** Back to the level that was being made, from where a painting in it led. */
bool Editor::restoreTrip() {
  if (!trip_) return false; cancel(); Trip t = std::move(*trip_); trip_.reset(); forget(); level_ = std::move(t.level); kept_ = std::move(t.kept); undo_ = std::move(t.undo); redo_ = std::move(t.redo); file_ = t.file; dirty_ = t.dirty;
  visiting_ = guest_ = false; chosen_.clear(); page_ = Page::None; return true;
}
bool Editor::endTrip() { hubs_.clear(); if (!restoreTrip()) return false; findStart(); startEditing(); return true; }
void Editor::portraitRow(Item& i, float x, float& y, float w) {
  ui_.label("Leads to", x, y + 10, 15); y += 24; ui_.label("Level Id", x, y + 14, 13); std::string id = portraitOf(i); const Rect r{x + 62, y, w - 62, 28};
  if (ui_.textField("leads" + std::to_string(i.id), r, id, "Paste it here", 40)) { if (id.empty()) unset(i, Cook::LEADS); else i.set(Cook::LEADS, Value(id)); portraitWait_ = .8f; } if (ui_.hover(r)) ui_.tip("The level this painting takes the players to. Its page in the browser has a button that copies its id"); y += 34;
  id = portraitOf(i); auto p = portraits_.find(id); const char* bad = nullptr; std::string text;
  if (id.empty()) bad = "It leads nowhere until it has one"; else if (p == portraits_.end() || p->second.state == Portrait::Asked) text = "Looking for it..."; else if (p->second.state == Portrait::Gone) bad = "No shared level has this id"; else if (p->second.state == Portrait::Failed) bad = "The level server cannot be reached"; else text = "\"" + p->second.name + "\" by " + p->second.by;
  ui_.labelFit(bad ? bad : text, x + 8, y + 5, w - 8, 12, bad ? 0xffa02818 : 0xff7a5030); y += 22;
  if (!level_.hub.empty()) return sublevelRows(i, x, y, w); // nobody finishes a hub
  const Value* c = i.setting(Cook::COMPLETES); bool on = c && c->truthy(); const bool was = on; ui_.checkbox("counts" + std::to_string(i.id), {x, y, w, 24}, "Count as completion", on); if (on != was) { if (on) i.set(Cook::COMPLETES, Value(1)); else unset(i, Cook::COMPLETES); checked_ = 0; }
  if (ui_.hover({x, y, w, 24})) ui_.tip("On: jumping in finishes this level, with its time and lums. Off: the players leave it without finishing"); y += 34;
}

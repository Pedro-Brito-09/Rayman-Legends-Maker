// Paintings inside a level that lead to another shared level: what hangs in them, and going through one.
#include "editor.h"
#include "poster.h"
#include <algorithm>
#include <chrono>

namespace {
constexpr uint32_t SOFT = 0xff7a5030, WARN = 0xffa02818; constexpr const char* SKULL = "world/home/actor/difficultyindicator/animation/difficultyindicator_a1.tga";
constexpr size_t MOST = 20; // paintings of one level that show their level; the others work as well, but look plain
constexpr DWORD AGAIN = 30000, PATIENCE = 8000; // after a failure; before a level begins without its paintings
bool toClipboard(const std::string& t) { if (!OpenClipboard(nullptr)) return false; EmptyClipboard(); bool ok = false; if (HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, t.size() + 1)) { memcpy(GlobalLock(g), t.c_str(), t.size() + 1); GlobalUnlock(g); ok = SetClipboardData(CF_TEXT, g) != nullptr; if (!ok) GlobalFree(g); } CloseClipboard(); return ok; }
std::set<std::string> leadsTo(const Level& l) { std::set<std::string> out; for (auto& i : l.items) if (std::string id = Cook::leadsTo(i); !id.empty() && out.size() < MOST) out.insert(id); return out; }
}

void Editor::copyId(const std::string& id) { if (toClipboard(id)) say("Copied. Paste it into a Painting in your level"); else say("The ID could not be copied", true); }

/** Asks the server about a level, one thing after the other: the level itself, then how it is listed, where the votes for its difficulty count, then its picture. */
void Editor::askPainting(const std::string& id) {
  Hung& h = hung_[id]; h.state = Hung::Asking; h.since = GetTickCount(); connect();
  auto photo = [this, id] { online_.ask("GET", "/levels/" + id + "/picture", "", [this, id](int status, const Value&, const std::string& file) { Hung& h = hung_[id]; if (status == 200 && file.size() < (1u << 20)) h.photo.assign(file.begin(), file.end()); h.state = Hung::Came; }, true); };
  online_.ask("GET", "/levels/" + id, "", [this, id, photo](int status, const Value& v, const std::string&) {
    Hung& h = hung_[id]; if (status != 200) { h.state = status >= 400 && status < 500 && status != 429 ? Hung::Gone : Hung::Failed; h.since = GetTickCount(); h.name = v["error"].str(); return; }
    h.name = v["name"].str().substr(0, 60); h.hard = std::clamp(v["hard"].i(), 0, 5);
    online_.ask("GET", "/levels?sort=new&page=0&q=" + Online::escape(h.name), "", [this, id, photo](int status, const Value& v, const std::string&) {
      Hung& h = hung_[id]; if (status == 200) for (auto& l : v["levels"].items()) if (l["id"].str() == id) { h.about = l; if (l.find("hard")) h.hard = std::clamp(l["hard"].i(), 0, 5); } photo(); });
  });
}
/** Every frame: asks for what is missing, and paints what came. */
void Editor::hangPaintings(IDirect3DDevice9* dev) {
  if (!stage_) return; const DWORD now = GetTickCount();
  if (now - hungAt_ > 400) {
    hungAt_ = now; std::set<std::string> want = waitFor_; if (stage_->state() == Stage::Editing && !guest_ && !shooting_ && !ui_.typing()) want.merge(leadsTo(level_));
    int busy = 0; for (auto& [id, h] : hung_) busy += h.state == Hung::Asking; for (auto& id : want) { auto h = hung_.find(id); if (busy < 3 && (h == hung_.end() || (h->second.state == Hung::Failed && now - h->second.since > AGAIN))) { askPainting(id); busy++; } }
  }
  for (auto& [id, h] : hung_) {
    if (h.state == Hung::Came) {
      std::vector<uint32_t> p; constexpr int W = 480, H = 270; if (h.photo.empty() || !Gfx::pixels(dev, h.photo, W, H, p)) p.clear(); h.photo.clear(); Bytes skull; files_.read(std::string(SKULL) + ".ckd", skull);
      h.work = std::async(std::launch::async, [p = std::move(p), skull = std::move(skull), hard = h.hard] { Canvas bone; bone.read(skull); return paintPoster(fromPixels(p, W, H), bone, hard).cook(); }); h.state = Hung::Painting;
    } else if (h.state == Hung::Painting && h.work.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
      if (std::string file = stage_->hang(h.work.get()); !file.empty()) cook_->paintings[id] = file; h.state = Hung::Ready;
    }
  }
  if (!waiting_) return; bool all = true; for (auto& id : waitFor_) { auto h = hung_.find(id); all &= h != hung_.end() && h->second.state >= Hung::Ready; }
  if (all || now - waitSince_ > PATIENCE) { auto go = std::move(waiting_); waiting_ = nullptr; waitFor_.clear(); go(); }
}
/** Does `go` once the paintings of a level are ready, or it took too long. Only the last one asked for counts. */
void Editor::whenHung(const Level& l, std::function<void()> go) { waitFor_ = leadsTo(l); waitSince_ = GetTickCount(); hungAt_ = 0; if (waitFor_.empty()) { waiting_ = nullptr; go(); } else waiting_ = std::move(go); }

void Editor::inspectPainting(Item& i, float x, float& y, float w) {
  ui_.label("Level ID", x, y + 10, 15); y += 24; const Value* set = i.setting(Cook::PAINTING); std::string id = set ? set->str() : "";
  if (ui_.textField("paintid", {x, y, w, 28}, id, "Paste it here", 40)) { std::erase_if(id, [](char c) { return !Cook::ofId(c); }); if (id.empty()) unset(i, Cook::PAINTING); else i.set(Cook::PAINTING, id); }
  if (ui_.hover({x, y, w, 28})) ui_.tip("The level it leads to. Open a shared level's page and press Copy ID"); y += 36;
  if (auto h = hung_.find(id); id.empty() || ui_.typing()) { ui_.label("The picture comes by itself", x, y + 6, 12, SOFT); y += 20; }
  else if (h == hung_.end() || (h->second.state != Hung::Gone && h->second.state != Hung::Failed && h->second.state != Hung::Ready)) { ui_.label("Getting its picture...", x, y + 6, 12, SOFT); y += 20; }
  else if (h->second.state != Hung::Ready) { ui_.labelFit(h->second.name.empty() ? "That level is not there" : h->second.name, x, y + 6, w, 12, WARN); y += 20; }
  else { ui_.labelFit(h->second.name, x, y + 8, w, 15, INK); y += 24; if (h->second.hard) { skulls("", x, y + 9, 18, h->second.hard); y += 26; } }
  bool counts = Cook::completes(i); if (ui_.checkbox("paintdone", {x, y, w, 24}, "Count as completion", counts)) { if (counts) i.set(Cook::COUNTS, Value(true)); else unset(i, Cook::COUNTS); }
  if (ui_.hover({x, y, w, 24})) ui_.tip("On: going in finishes this level, like its exit does. Off: the players leave without finishing it"); y += 34;
}

/** What a run that is over was worth. A test from the start proves that the level can be done. */
Editor::Ended Editor::endRun() {
  Ended e; e.won = stage_->reachedExit(); e.time = stage_->playTime(); e.haul = stage_->haul(); if (e.won && !fromHere_) e.run = stage_->race.taken(e.time); e.text = (e.won ? "Finished in " : "Left after ") + clock(e.time);
  if (e.won && !fromHere_ && !visiting_) { bool saved = !file_.empty() && !dirty_; keepRun(level_.cleared, {}); level_.cleared = kept_.cleared = level_.fingerprint(); level_.time = kept_.time = e.time; level_.lums = kept_.lums = e.haul.lums; level_.all = kept_.all = e.haul.all; keepRun(level_.cleared, e.run); if (saved) save(); e.text += ". You can share it now"; cheer("You did it!", e.time); } else if (e.won && !visiting_ && !level_.proven()) e.text += ". Finish it from the start to share it";
  return e;
}
/** Playing is over: back to the editor, or to where the level was picked. */
void Editor::runOver() {
  open_ = true; enterAsk_++; const Ended e = endRun(); const std::string at = level_.online; const bool visit = visiting_, back = comeBack();
  startEditing(); say(e.text + (back ? ". Back in your level" : "")); if (!visit) return; if (!back) endVisit(); if (e.won && !fromHere_) finishedOnline(at, e.time, visitRev_, e.run, e.haul);
}
/** After a painting in a level of one's own led away: opens that level again, as it was. */
bool Editor::comeBack() {
  if (!back_) return false; Back b = std::move(*back_); back_.reset(); cancel(); forget(); chosen_.clear(); level_ = std::move(b.level); kept_ = std::move(b.kept); undo_ = std::move(b.undo); redo_ = std::move(b.redo); file_ = b.file; dirty_ = b.dirty; cam_ = b.cam; visiting_ = false; page_ = Page::None; checked_ = 0; return true;
}
/** A shared level takes the place of the open one, and is played. */
void Editor::visit(const std::string& id, Level l, int rev, std::vector<Run> look) {
  const bool ours = mineOnline(id) || l.remix; visitRev_ = rev; l.online = id; l.cleared.clear(); l.time = 0; l.lums = -1; l.all = false; cancel(); level_ = kept_ = std::move(l); forget(); guest_ = !ours; chosen_.clear(); file_.clear(); dirty_ = false; page_ = Page::None; findStart();
  visiting_ = true; if (!look.empty()) return startWatching(std::move(look)); chooseRival(id); play(false); if (!open_) { sayRival(); online_.ask("POST", "/levels/" + id + "/play", "", [](int, const Value&, const std::string&) {}); }
}
/** A player went into a painting. The level goes on until the other one is there. */
void Editor::enterPainting(int item) {
  const Item* i = level_.find(item); const std::string id = i ? Cook::leadsTo(*i) : ""; if (id.empty()) return; const bool counts = Cook::completes(*i); if (counts) stage_->through();
  const int mine = ++enterAsk_; const unsigned run = stage_->runs(); auto still = [this, mine, run] { return mine == enterAsk_ && stage_->state() == Stage::Playing && stage_->runs() == run; }; auto stuck = [this, counts](const std::string& why) { if (!counts) return say("Cannot go into the painting: " + why, true); runOver(); say(message_ + ". The painting did not open: " + why, true); };
  say("Getting the level..."); connect();
  online_.ask("GET", "/levels/" + id, "", [this, id, counts, still, stuck](int status, const Value& v, const std::string& text) {
    if (!still()) return; if (status != 200) return stuck(v["error"].str()); Level l; std::string why; if (!l.load(text, why)) return stuck(why); const int rev = v["rev"].i();
    whenHung(l, [this, id, counts, still, l, rev] {
      if (!still()) return; enterAsk_++; const std::string from = level_.online; Ended e; if (counts) e = endRun(); if (counts && visiting_ && e.won && !fromHere_) finishedOnline(from, e.time, visitRev_, e.run, e.haul);
      stage_->endRace(); // before others are chosen for the next one
      if (!visiting_ && !back_) back_ = Back{level_, kept_, std::move(undo_), std::move(redo_), file_, dirty_, cam_};
      if (auto h = hung_.find(id); h != hung_.end() && h->second.about.isObject()) { detail_ = h->second.about; tools_ = false; }
      visit(id, l, rev); if (stage_->state() != Stage::Starting) { const std::string said = message_; if (!comeBack()) endVisit(); startEditing(); say(said, true); }
    });
  });
}

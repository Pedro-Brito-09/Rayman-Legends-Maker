// Hubs: levels that lead to other levels of the same maker. A hub has a key, and each level under it names that key.
#include "editor.h"
#include <windows.h>
#include <algorithm>

namespace { constexpr uint32_t BROWN = 0xff7a5030; }

std::string Editor::newHubKey() { return Online::newId().substr(0, 8); }
/** A copy of somebody's level is no longer tied to theirs. */
void Editor::ownHub(Level& l) { if (!l.hub.empty()) l.hub = newHubKey(); l.under.clear(); }
/** A hub has no Teensies: takes out those among these new things. True if there were some. */
bool Editor::noTeensies(std::vector<int>& made) {
  if (level_.hub.empty()) return false; const size_t before = made.size(); std::vector<int> out; for (int id : made) if (const Item* i = level_.find(id); i && holdsTeensy(*i)) out.push_back(id);
  auto gone = [&](int id) { return std::find(out.begin(), out.end(), id) != out.end(); }; if (out.empty()) return false;
  std::erase_if(level_.items, [&](const Item& i) { return gone(i.id); }); std::erase_if(made, gone); for (auto& i : level_.items) { std::erase_if(i.links, gone); if (gone(i.parent)) i.parent = 0, i.leaves = false; }
  say("A hub cannot have Teensies", true); return before != made.size();
}
/** The levels on this PC, each hub followed by the levels under it. */
std::vector<Editor::Placed> Editor::nested() const {
  std::vector<Placed> out; auto under = [&](const Store::Entry& e) { return !e.under.empty() && std::any_of(levels_.begin(), levels_.end(), [&](const Store::Entry& h) { return h.hub == e.under; }); }; std::vector<std::string> told;
  for (size_t k = 0; k < levels_.size(); k++) {
    const auto& e = levels_[k]; if (under(e)) continue; out.push_back({k, false}); if (e.hub.empty() || std::find(told.begin(), told.end(), e.hub) != told.end()) continue; told.push_back(e.hub); if (shut_.count(e.hub)) continue;
    std::vector<size_t> in; for (size_t j = 0; j < levels_.size(); j++) if (levels_[j].under == e.hub) in.push_back(j); std::sort(in.begin(), in.end(), [&](size_t a, size_t b) { return levels_[a].name < levels_[b].name; }); for (size_t j : in) out.push_back({j, true});
  }
  return out;
}
/** On the page about the level: whether it is a hub, or under which one it is. */
void Editor::hubRow(float x, float& y, float w) {
  bool hub = !level_.hub.empty(); const bool was = hub; ui_.checkbox("ishub", {x, y, 160, 24}, "This is a hub", hub); if (ui_.hover({x, y, 160, 24})) ui_.tip("A place with paintings that lead to other levels of yours. It only needs a Start and an exit, and nobody has to finish it");
  if (hub != was) { level_.hub = hub ? newHubKey() : ""; level_.under.clear(); roomFor(hub ? 0 : 10); dirty_ = true; checked_ = 0; }
  if (hub) { ui_.label("Levels under it show on its page, instead of best times", x + 180, y + 12, 14, BROWN); y += 36; return; }
  std::vector<const Store::Entry*> hubs; for (auto& e : levels_) if (!e.hub.empty()) hubs.push_back(&e); if (hubs.empty() && level_.under.empty()) { ui_.label("Or make one, to put levels under it", x + 180, y + 12, 14, BROWN); y += 36; return; }
  int at = 0; for (size_t k = 0; k < hubs.size(); k++) if (hubs[k]->hub == level_.under) at = int(k) + 1; const bool lost = !at && !level_.under.empty(); const int is = at;
  ui_.label("Under", x + 180, y + 12, 15); if (ui_.iconButton("hubless", {x + 236, y - 1, 26, 26}, Icon::Left, false, at > 0 || lost)) at = std::max(0, at - 1); if (ui_.iconButton("hubmore", {x + w - 26, y - 1, 26, 26}, Icon::Right, false, at < int(hubs.size()))) at++;
  if (at != is || (lost && at)) { level_.under = at ? hubs[size_t(at) - 1]->hub : ""; dirty_ = true; } else if (lost && ui_.in.pressed && ui_.hover({x + 236, y - 1, 26, 26})) level_.under.clear(), dirty_ = true;
  ui_.labelFit(at ? hubs[size_t(at) - 1]->name : level_.under.empty() ? "no hub" : "a hub that is not on this PC", x + (236 + w) / 2, y + 12, w - 300, 15, INK, .5f); if (ui_.hover({x + 180, y, w - 180, 24})) ui_.tip("The hub this level belongs to. Once shared, it shows under that hub instead of among all levels"); y += 36;
}
/** For a painting in a hub: the levels under it, to pick from. */
void Editor::sublevelRows(Item& i, float x, float& y, float w) {
  if (subsFor_ != i.id) { subsFor_ = i.id; levels_ = store_.list(); } const std::string is = portraitOf(i); int n = 0;
  for (auto& e : levels_) if (e.under == level_.hub) {
    if (!n++) { ui_.label("Levels under this hub", x, y + 8, 13); y += 20; } if (n > 12) break; const Rect r{x, y, w, 24}; const bool out = !e.online.empty();
    if (ui_.button("sub" + std::to_string(n), r, e.name.substr(0, 28), out && is == e.online, out)) { i.set(Cook::LEADS, Value(e.online)); portraitWait_ = .2f; } if (ui_.hover(r)) ui_.tip(out ? "Lead there" : "Share it first: a painting can only lead to a level that is online"); y += 27;
  }
  if (!n) { ui_.label("No levels under this hub yet", x + 8, y + 5, 12, BROWN); y += 20; } y += 6;
}

/** Asks for the levels under a shared hub, once until something may have changed. */
void Editor::fetchSubs(const std::string& id) {
  if (subs_.count(id)) return; subs_[id]; connect();
  online_.ask("GET", "/levels?hub=" + Online::escape(id), "", [this, id](int status, const Value& v, const std::string&) { if (status != 200) { subs_.erase(id); spread_.erase(id); return say(v["error"].str(), true); } subs_[id] = v["levels"]; ui_.replay("subs"); });
}
/** What stands on the page of a hub where other levels have their best times. */
void Editor::subList(const Value& hub, Rect r) {
  const std::string id = hub["id"].str().substr(0, 40); fetchSubs(id); const auto found = subs_.find(id); if (found == subs_.end()) return; const Value list = found->second;
  ui_.label("Levels in this hub", r.x, r.y + 8, 18, INK); if (list.isArray()) ui_.label(amount(int(list.size()), "level", "levels"), r.x + r.w, r.y + 8, 14, BROWN, 1); const float top = r.y + 26, high = r.h - 26;
  if (!list.size()) { ui_.label(list.isArray() ? "Nothing here yet" : "Looking for levels...", r.x + r.w / 2, top + 40, 15, BROWN, .5f); return; }
  ui_.scroll("subs", {r.x, top, r.w, high}, [&](float t) {
    const float t0 = t; for (size_t k = 0; k < list.items().size(); k++, t += 50) {
      if (t < top - 50 || t > top + high) continue; const Value& l = list.items()[k]; const std::string sub = l["id"].str().substr(0, 40), n = std::to_string(k); auto row = ui_.row("subs", t); const float w = r.w - 14, lit = ui_.glow("sub" + sub, ui_.hover({r.x, t, w, 46})); gfx_.fill({r.x * ui_.s, t * ui_.s, w * ui_.s, 46 * ui_.s}, fade(0xff406fb4, .1f + .18f * lit));
      picture(l, {r.x + 3, t + 3, 71, 40}, {r.x, top, r.w, high}); ui_.labelFit(l["name"].str(), r.x + 84, t + 23, w - 84 - 370, 16, INK); float at = r.x + w - 360; if (int h = l["hard"].i(); h && skullsOn_) skulls("", at, t + 23, 15, std::min(h, 5)); at += 100;
      if (Best best = bestOf(sub); best.time > 0) fact(Mark::Best, clock(best.time), at, t + 23, 13, 0xff287a30, "Your best time");
      if (ui_.button("sp" + n, {r.x + w - 134, t + 8, 62, 30}, "Play", true)) { leaveFor([this, sub, l] { detail_ = l; tools_ = false; fetchLevel(sub, true); }); return t - t0; }
      if (ui_.button("sm" + n, {r.x + w - 66, t + 8, 60, 30}, "More")) { openDetails(l); return t - t0; }
    }
    return t - t0;
  });
}

/** When a painting in a hub is entered: where to come back to. */
void Editor::leaveHub(bool own) { hubs_.push_back({level_, visitRev_, own, guest_, throughSpot_}); }
/** After a level that was entered from a hub: in front of that painting again. False if there is no hub to go back to. */
bool Editor::backToHub() {
  if (hubs_.empty()) return false; HubStop h = std::move(hubs_.back()); hubs_.pop_back(); cancel();
  if (h.own) { if (!restoreTrip()) return false; } else { forget(); level_ = kept_ = h.level; guest_ = h.guest; visiting_ = true; visitRev_ = h.rev; file_.clear(); dirty_ = false; }
  chosen_.clear(); page_ = Page::None; findStart(); raceNobody(); startAt_ = h.at; play(true); return true;
}

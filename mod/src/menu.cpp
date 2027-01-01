// What the pages of the level browser share: the tabs on top, the cards with level pictures, and the way out.
#include "editor.h"
#include <algorithm>
#include <cmath>

namespace { constexpr uint32_t BROWN = 0xff7a5030; }

/** Browser, own levels, assets and profile. True when a click led to another page. */
bool Editor::menuTabs(Rect r, MenuTab on) {
  const float y = r.y + 28; float x = r.x + 40; auto tab = [&](MenuTab t, const std::string& text, float wide) { const bool hit = ui_.button("mtab" + std::to_string(int(t)), {x, y, wide, 32}, text, on == t); x += wide + 8; return hit; };
  if (tab(MenuTab::Online, "Levels", 110)) { if (on == MenuTab::Online || mineShown() || !listed_.isObject()) goBrowse(); else page_ = Page::Browse; return true; }
  if (tab(MenuTab::Mine, "My levels", 120)) { goLevels(false); return true; }
  if (tab(MenuTab::Assets, "Assets", 100)) { openAssets(); return true; } if (on != MenuTab::Assets && ui_.hover({x - 108, y, 100, 32})) ui_.tip("Objects and scenery other players made, to use in your levels");
  if (!accounts_) return false;
  x = r.x + r.w - 40 - 180; if (!tab(MenuTab::Me, who_.empty() ? "Link Discord" : who_.size() > 18 ? who_.substr(0, 16) + ".." : who_, 180)) return false;
  if (who_.empty()) startLink(); else if (trail_.clear(); profiles_ && !me_.empty()) { page_ = Page::Profile; profile_ = Value(); fetchProfile(me_); } else page_ = Page::Account;
  return true;
}
/** At the bottom of pages with tabs: back to the open level, or to the game. True when it was pressed. */
bool Editor::menuClose(Rect r) {
  const bool editing = this->editing(); if (!ui_.button("back", {r.x + r.w / 2 - 65, r.y + r.h - 54, 130, 28}, editing ? "Back to editing" : "Close")) return false;
  if (editing) page_ = Page::None; else if (stage_->state() == Stage::Editing) backToGame(); else open_ = false; return true;
}
/** Shared levels, each with its picture. A click opens the page of a level; Play shows under the mouse. */
void Editor::cards(const std::string& list, Rect area, const std::vector<Value>& all) {
  constexpr float GAP = 12, WORDS = 46, EDGE = 3; const float s = ui_.s, room = area.w - 14; const int across = std::max(2, int((room + GAP) / (190 + GAP)));
  const float wide = (room - GAP * float(across - 1)) / float(across), high = std::round((wide - 2 * EDGE) * 9 / 16), tall = high + EDGE + WORDS; const bool theirs = page_ == Page::Profile, judging = page_ == Page::Browse && sort_ == 4;
  const Value *open = nullptr, *play = nullptr; const Page here = page_; auto fill = [&](Rect q, uint32_t c) { gfx_.fill({q.x * s, q.y * s, q.w * s, q.h * s}, c); };
  ui_.scroll(list, area, [&](float top) {
    for (size_t k = 0; k < all.size() && page_ == here; k++) {
      const Rect c{area.x + float(int(k) % across) * (wide + GAP), top + float(int(k) / across) * (tall + GAP), wide, tall}; if (c.y > area.y + area.h || c.y + tall < area.y) continue;
      const Value& l = all[k]; const std::string id = l["id"].str().substr(0, 40), n = std::to_string(k); const bool hub = l["hub"].truthy(), over = ui_.hover(c); auto row = ui_.row(list, c.y); const float lit = ui_.glow("card" + list + id, over);
      if (ui_.area("card" + n, c)) open = &l; // first, so that what lies on it gets its own clicks
      fill({c.x + 2, c.y + 3, wide, tall}, 0x30000000); if (lit > 0) fill({c.x - 2, c.y - 2, wide + 4, tall + 4}, fade(0xffe2742a, lit)); fill(c, 0xfff8dca4); const Rect shot{c.x + EDGE, c.y + EDGE, wide - 2 * EDGE, high}; picture(l, shot, area);
      // Along the bottom of the picture: how hard it is, and the player's own time.
      const float line = shot.y + shot.h - 11; fill({shot.x, line - 11, shot.w, 22}, 0xb0101c30);
      if (hub) ui_.label("Hub, " + amount(l["subs"].i(), "level", "levels"), shot.x + 7, line, 13, WHITE); else if (const int hard = std::clamp(l["hard"].i(), 0, 5); skullsOn_) { if (hard) skulls("", shot.x + 6, line, 15, hard); else ui_.label("not rated", shot.x + 7, line, 12, 0xffc8d0e0); }
      if (const Best best = bestOf(id); best.time > 0 && !hub) { const std::string t = clock(best.time); fact(Mark::Best, t, shot.x + shot.w - 29 - gfx_.textWidth(t, 13 * .78f), line, 13, 0xff9cf09c, "Your best time"); }
      int reports = 0; for (auto& [why, count] : l["reports"].members()) reports += count.i();
      if (std::string bad = judging && reports ? amount(reports, "report", "reports") : judging && l["flag"].truthy() ? "reported comment" : ""; !bad.empty() || l["hidden"].truthy()) { if (l["hidden"].truthy()) bad += bad.empty() ? "hidden" : ", hidden"; fill({shot.x, shot.y, gfx_.textWidth(bad, 12 * .78f) + 12, 19}, 0xe0b03020); ui_.label(bad, shot.x + 6, shot.y + 10, 12, WHITE); }
      ui_.labelFit(l["name"].str(), c.x + 9, c.y + high + EDGE + 15, wide - 18, 16, INK);
      const int plays = l["plays"].i(), likes = l["likes"].i(); const std::string p = std::to_string(plays), q = std::to_string(likes); const float y = c.y + high + EDGE + 34, facts = gfx_.textWidth(p, 12 * .78f) + gfx_.textWidth(q, 12 * .78f) + 2 * (12 * 1.45f + 4) + 12, x = theirs ? c.x + 8 : c.x + wide - 8 - facts;
      fact(Mark::Likes, q, fact(Mark::Plays, p, x, y, 12, BROWN, "Played " + amount(plays, "time", "times")), y, 12, l["liked"].truthy() ? 0xffb03020 : BROWN, l["liked"].truthy() ? "You like it" : amount(likes, "like", "likes"));
      if (!theirs) nameLink("by" + list + n, l["who"].str(), "by " + l["author"].str(), c.x + 9, y, wide - facts - 26, 13, BROWN);
      if (over || lit > .05f) { const Rect b{shot.x + shot.w - 78, shot.y + 6, 72, 30}; ui_.grow(b, .7f + .3f * lit, lit); if (ui_.button("play" + n, b, "Play", true)) play = &l; gfx_.pop(); }
    }
    return std::ceil(float(all.size()) / float(across)) * (tall + GAP) - GAP;
  });
  if (page_ != here) return; // a name was clicked
  if (play) { leaveFor([this, l = *play, theirs, p = profile_] { if (theirs) trail_.push_back({Page::Profile, p}); detail_ = l; tools_ = talk_ = false; fetchLevel(l["id"].str().substr(0, 40), true); }); return; }
  if (!open) return; const Value l = *open; openDetails(l); if (judging) { if (l["flag"].truthy() && !l["reports"].size()) openTalk(); else tools_ = true; }
}
/** What the server now says about a level, wherever it is shown. */
void Editor::renewed(const Value& v) {
  const std::string id = v["id"].str(); if (detail_["id"].str() == id) detail_ = v;
  if (listed_.isObject()) for (auto& l : listed_.at("levels").items()) if (l["id"].str() == id) l = v; for (auto& [hub, list] : subs_) if (list.isArray()) for (auto& l : list.items()) if (l["id"].str() == id) l = v;
}

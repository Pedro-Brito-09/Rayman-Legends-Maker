// Presets: groups of things the player saved, placed with one click.
#include <algorithm>
#include "editor.h"
#include "sketch.h"

namespace {
constexpr size_t MOST = 200; // all of it follows the mouse while it is being placed
}

/** Reads the player's own from LevelEditor\presets. */
void Editor::readPresets() {
  own_.clear(); for (auto& f : store_.list(true)) { Level l; std::string why; if (store_.open(f.file, l, why) && !l.items.empty() && l.items.size() <= MOST) own_.push_back({f.name, std::to_string(l.items.size()) + (l.items.size() == 1 ? " object" : " objects"), f.file, std::move(l.items)}); }
  std::sort(own_.begin(), own_.end(), [](auto& a, auto& b) { return _stricmp(a.name.c_str(), b.name.c_str()) < 0; });
}
void Editor::askPreset() {
  if (chosen_.empty()) return say("Select what should be in it first"); const auto all = taken(); if (all.size() > MOST) return say("A preset can have " + std::to_string(MOST) + " objects at most", true);
  Level l; for (auto& i : all) { l.items.push_back(i); l.items.back().locked = false; l.items.back().group = 0; }
  Level clean; std::string why; if (!clean.load(l.save(), why)) return say("Cannot save this: " + why, true); // links to things outside are left out
  saving_ = std::move(clean.items); newName_ = saving_.size() == 1 ? saving_[0].name : ""; page_ = Page::Preset; ui_.focus("prname");
}
void Editor::presetPage(Rect r) {
  float m = r.x + r.w / 2, s = ui_.s; bool enter = ui_.focused("prname") && ui_.in.key(VK_RETURN); ui_.label("Save as preset", m, r.y + 42, 24, INK, .5f);
  Rect p{m - 240, r.y + 76, 480, 300}; gfx_.fill({p.x * s, p.y * s, p.w * s, p.h * s}, level_.mood.sky | 0xff000000); sketchItems(gfx_, pictures_, saving_, {p.x * s, p.y * s, p.w * s, p.h * s});
  ui_.label("Name", m - 240, r.y + 412, 16); ui_.textField("prname", {m - 180, r.y + 397, 420, 30}, newName_, "My preset", 40);
  ui_.label(std::to_string(saving_.size()) + (saving_.size() == 1 ? " object" : " objects") + ". You find it in the list on the left, in every level", m, r.y + 452, 15, INK, .5f);
  if (ui_.button("prsave", {m - 170, r.y + 490, 160, 38}, "Save", true) || enter) {
    Level l; l.name = newName_.empty() ? "My preset" : newName_; l.items = saving_; std::wstring file; page_ = Page::None; ui_.unfocus();
    if (!store_.save(l, file, true)) return say("Could not save. Is the disk full or the folder protected?", true);
    readPresets(); group_ = "Presets"; advanced_ = false; search_.clear(); ui_.scrollTo("list", 9999); say("Saved. It is under Presets on the left"); return;
  }
  if (ui_.button("prno", {m + 10, r.y + 490, 160, 38}, "Cancel")) { page_ = Page::None; ui_.unfocus(); }
}
void Editor::usePreset(const Preset& p) {
  cancel(); chosen_.clear(); if (p.items.empty()) return;
  stamp_ = p.items; stampName_ = p.name; std::map<int, int> ids; int n = level_.nextId; for (auto& i : stamp_) ids[i.id] = n++;
  for (auto& i : stamp_) { i.id = ids[i.id]; std::vector<int> l; for (int k : i.links) if (ids.count(k)) l.push_back(ids[k]); i.links = l; i.parent = ids.count(i.parent) ? ids[i.parent] : 0; }
  tool_ = Tool::Place; moveStamp(under(world(ui_.in.x, ui_.in.y), 0)); say("Click to place it. Right click or Esc when done");
}
/** Its middle goes to `w`; the first thing in it lands on the grid. */
void Editor::moveStamp(Vec2 w) {
  Vec2 lo{1e9f, 1e9f}, hi{-1e9f, -1e9f}; auto take = [&](Vec2 p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)}; };
  for (auto& i : stamp_) if (i.ground) for (auto& p : i.points) take(p.at); else take(i.pos);
  Vec2 a = stamp_[0].ground ? stamp_[0].points[0].at : stamp_[0].pos, by = snap(a + w - (lo + hi) * .5f) - a; if (!(by == Vec2{})) for (auto& i : stamp_) i.shift(by);
}
/** Pasting or undoing meanwhile can take the numbers it has. */
void Editor::numberStamp() { if (stamp_.empty()) return; int d = level_.nextId - stamp_[0].id; if (d) for (auto& i : stamp_) { i.id += d; if (i.parent) i.parent += d; for (int& k : i.links) k += d; } }
void Editor::placeStamp() {
  numberStamp(); int top = 0; for (auto& i : level_.items) top = std::max(top, i.group); // one group, so that it moves as one
  std::vector<int> made; for (Item i : stamp_) { i.group = stamp_.size() > 1 ? top + 1 : 0; made.push_back(level_.add(std::move(i)).id); } numberTeensies(made);
  const bool some = noTeensies(made); for (int id : made) if (Item* i = level_.find(id)) settle(*i);
  numberStamp(); ui_.ring(ui_.in.x, ui_.in.y, GOLD, 70); ui_.noise(Sound::Place, .9f); if (stamp_.size() > 1 && !some) say("Placed as one group. Ctrl+Shift+G takes it apart");
}

/** The list on the left. Returns its height. */
float Editor::presetRows(float x, float y, const std::string& find) {
  float y0 = y, s = ui_.s;
  auto fits = [&](const std::string& n) { return find.empty() || std::search(n.begin(), n.end(), find.begin(), find.end(), [](char a, char b) { return tolower(uint8_t(a)) == tolower(uint8_t(b)); }) != n.end(); };
  auto tile = [&](const Preset& p) {
    if (!fits(p.name)) return false; Rect r{x, y, 192, 104}; y += 108; if (r.y > 680 || r.y + r.h < 60) return false;
    Rect no{r.x + r.w - 66, r.y + 81, 62, 21}; bool gone = false, overNo = ui_.hover(no), over = ui_.hover(r) && !overNo, on = !stamp_.empty() && stampName_ == p.name; float lit = ui_.glow("pr/" + p.name, over || on);
    gfx_.fill({r.x * s, r.y * s, r.w * s, r.h * s}, on ? 0xffffc93c : over ? 0x90406fb4 : 0x287a5030); Rect v{r.x + 4, r.y + 4, r.w - 8, 76}; gfx_.fill({v.x * s, v.y * s, v.w * s, v.h * s}, level_.mood.sky | 0xff000000);
    ui_.grow(v, 1 + .05f * lit); sketchItems(gfx_, pictures_, p.items, {v.x * s, v.y * s, v.w * s, v.h * s}); gfx_.pop();
    ui_.labelFit(p.name, r.x + 8, r.y + 91, 114, 14, INK); gone = ui_.button("prx" + p.name, no, "Delete");
    if (overNo) ui_.tip("Moves this preset to the recycle bin"); if (over) { ui_.tip(p.tip); if (ui_.in.pressed) { usePreset(p); return false; } }
    if (gone) { asked_ = Page::None; confirmText_ = "Move the preset \"" + p.name + "\" to the recycle bin?"; auto file = p.file; confirm_ = [this, file] { page_ = Page::None; if (!store_.remove(file)) say("Could not delete it", true); readPresets(); }; page_ = Page::Confirm; }
    return gone;
  };
  if (find.empty()) { Rect b{x, y, 192, 28}; if (ui_.button("prnew", b, "Save selection", false, !chosen_.empty())) askPreset(); if (ui_.hover(b)) ui_.tip(chosen_.empty() ? "Select some objects in the level first" : "Keeps what is selected, to use it again in any level"); y += 33; }
  for (auto& p : own_) if (tile(p)) break;
  return y - y0;
}

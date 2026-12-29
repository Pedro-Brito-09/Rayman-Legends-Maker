// Presets: groups of things placed with one click. Some come with the editor, the others are what the player saved.
#include <algorithm>
#include <cmath>
#include "editor.h"
#include "sketch.h"

namespace {
constexpr float PI = 3.14159265f;
constexpr size_t MOST = 200; // all of it follows the mouse while it is being placed
}

/** The ground style most of the level is made of, so that ready-made presets fit in. */
const Entry* Editor::levelStyle() const {
  std::map<std::string, float> area; const Entry* best = nullptr; float most = 0;
  for (auto& i : level_.items) if (i.ground && i.closed) { const Entry* e = catalog_.find(i.ref); if (!e || e->group != "Ground") continue; Bounds b = bounds(i); float& a = area[i.ref]; a += (b.hi.x - b.lo.x) * (b.hi.y - b.lo.y); if (a > most) { most = a; best = e; } }
  return best ? best : catalog_.named("Enchanted forest");
}

void Editor::readyPresets(const Entry& style) {
  ready_ = {}; readyFor_ = style.ref;
  Preset* p = nullptr;
  auto begin = [&](const char* name, const char* tip) { ready_.push_back({name, tip, {}, {}}); p = &ready_.back(); };
  auto add = [&](const char* what, Vec2 at) -> Item* { const Entry* e = catalog_.named(what); if (!e) return nullptr; Item i = make(*e, at); i.id = int(p->items.size()) + 1; p->items.push_back(std::move(i)); return &p->items.back(); };
  auto shape = [&](const char* what, std::vector<Vec2> v) -> Item* { Item* i = add(what, {}); if (!i) return nullptr; i->ground = true; i->closed = true; i->points.clear(); for (Vec2 q : v) i->points.push_back({q}); return i; };
  // From the left, the top, the right and the bottom.
  auto block = [&](float l, float t, float r, float b) { return shape(style.name.c_str(), {{l, t}, {r, t}, {r, b}, {l, b}}); };
  auto line = [](Item* i, Vec2 to, float seconds, float offset = 0) { if (i) i->motion = {Motion::Line, to, seconds, offset, false}; };
  auto lums = [&](int n, Vec2 a, Vec2 b, float up) { for (int k = 0; k < n; k++) { float t = n > 1 ? float(k) / float(n - 1) : .5f; add("Lum", a + (b - a) * t + Vec2{0, up * std::sin(t * PI)}); } };

  begin("Floating steps", "Three floating steps with lums"); block(-9, 0, -4, -1.5f); block(-2, 2.5f, 3, 1); block(5, 5, 10, 3.5f); lums(3, {-6.5f, 1.5f}, {7.5f, 6.5f}, 0);
  begin("Lum arch", "Nine lums to jump through"); lums(9, {-7, 0}, {7, 0}, 3.5f);
  begin("Moving platform", "Carries players over a gap"); block(-16, 0, -9, -6); block(9, 0, 16, -6); line(block(-7, 0, -2, -1.2f), {9, 0}, 3); lums(5, {-5, 2.5f}, {5, 2.5f}, 1.5f);
  begin("Ferris wheel", "Four platforms going round"); for (int k = 0; k < 4; k++) { Vec2 c = Vec2{7, 0}.turned(float(k) * PI / 2); if (Item* i = block(c.x - 2.2f, c.y + .6f, c.x + 2.2f, c.y - .6f)) i->motion = {Motion::Circle, c * -1, 10, 0, false}; } lums(1, {}, {}, 0);
  begin("Button door", "Jump on the button and the way opens"); block(-13, 0, 13, -3); block(0, 11, 13, 5);
  { Item* i = block(3, 5, 5.5f, 0); line(i, {0, 5.5f}, 1); int door = 0; if (i) { i->motion.waits = true; door = i->id; } if (Item* b = add("Floor button", {-6, .1f}); b && door) b->links = {door}; } lums(3, {7.5f, 1.6f}, {11.5f, 1.6f}, 0);
  begin("Spike pit", "Jump over the spikes"); block(-10, 0, -2, -6); block(2, 0, 10, -6); block(-2, -4, 2, -6); if (Item* i = shape("Spikes", {{-2, -3.9f}, {2, -3.9f}})) i->closed = false; lums(5, {-2.5f, 2}, {2.5f, 2}, 1.5f);
  begin("Buzzsaw alley", "Three saws that take turns"); block(-15, 0, 15, -3); for (int k = 0; k < 3; k++) if (Item* i = add("Buzzsaw", {-8.f + 8 * float(k), 1.2f})) line(i, {0, 6}, 1.6f, float(k) / 3); lums(2, {-4, 1.6f}, {4, 1.6f}, 0);
  begin("Guarded cage", "A teensy to free, and its two guards"); block(-12, 0, 12, -3); add("Toad", {-4, 1.2f}); add("Toad", {2, 1.2f}); add("Teensy cage", {8, 1.5f});
  begin("Ambush", "Toads jump out once players walk by"); block(-13, 0, 13, -3);
  { std::vector<int> foes; for (float x : {3.f, 8.f}) if (Item* i = add("Toad", {x, 1.2f})) { i->set("8ddacc87/useTrigger", 1); foes.push_back(i->id); } if (Item* t = add("Trigger, once", {-5, 2.5f})) t->links = foes; }
  begin("Bouncy climb", "Bounce from flower to flower"); block(-9, 0, 0, -2); block(1.8f, 3, 9, 1); block(10.8f, 6, 18, 4); add("Bouncy flower", {-1.5f, .6f}); add("Bouncy flower", {7.5f, 3.6f}); lums(3, {-1.5f, 3}, {-1.5f, 5}, 0); lums(3, {7.5f, 6}, {7.5f, 8}, 0);
  begin("Ring swings", "Swing across a wide gap"); block(-18, 0, -11, -6); block(11, 0, 18, -6); for (float x : {-8.5f, -4.25f, 0.f, 4.25f, 8.5f}) add("Swing ring", {x, 3.5f});
  begin("Wall jump shaft", "Up between two walls"); block(-10, 0, 6, -3); block(-5.5f, 16, -2.2f, 4); block(2.2f, 13, 6, 0); lums(4, {0, 4}, {0, 13}, 0);
  begin("Secret room", "A skull coin behind a low way in"); shape(style.name.c_str(), {{-7, 8}, {9, 8}, {9, -3}, {-13, -3}, {-13, 0}, {6, 0}, {6, 5}, {-4, 5}, {-4, 3}, {-7, 3}}); add("Skull coin", {4, 1.8f}); lums(3, {-9, 1.2f}, {-3, 1.2f}, 0);
  begin("Checkpoint stop", "A safe place with a heart"); block(-7, 0, 7, -3); add("Checkpoint", {-2, 1.5f}); add("Heart bubble", {4, 2.5f});
}

/** Reads the player's own from LevelEditor\presets. */
void Editor::readPresets() {
  own_.clear(); for (auto& f : store_.list(true)) { Level l; std::string why; if (store_.open(f.file, l, why) && !l.items.empty() && l.items.size() <= MOST) own_.push_back({f.name, std::to_string(l.items.size()) + (l.items.size() == 1 ? " object" : " objects"), f.file, std::move(l.items)}); }
  std::sort(own_.begin(), own_.end(), [](auto& a, auto& b) { return _stricmp(a.name.c_str(), b.name.c_str()) < 0; });
}
void Editor::askPreset() {
  if (chosen_.empty()) return say("Select what should be in it first"); if (chosen_.size() > MOST) return say("A preset can have " + std::to_string(MOST) + " objects at most", true);
  Level l; for (auto& i : level_.items) if (selected(i.id)) { l.items.push_back(i); l.items.back().locked = false; l.items.back().group = 0; }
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
    readPresets(); group_ = "Presets"; advanced_ = false; search_.clear(); say("Saved. It is under Presets on the left"); return;
  }
  if (ui_.button("prno", {m + 10, r.y + 490, 160, 38}, "Cancel")) { page_ = Page::None; ui_.unfocus(); }
}
void Editor::usePreset(const Preset& p) {
  cancel(); chosen_.clear(); if (p.items.empty()) return;
  stamp_ = p.items; stampName_ = p.name; std::map<int, int> ids; int n = level_.nextId; for (auto& i : stamp_) ids[i.id] = n++;
  for (auto& i : stamp_) { i.id = ids[i.id]; std::vector<int> l; for (int k : i.links) if (ids.count(k)) l.push_back(ids[k]); i.links = l; }
  tool_ = Tool::Place; moveStamp(under(world(ui_.in.x, ui_.in.y), 0)); say("Click to place it. Right click or Esc when done");
}
/** Its middle goes to `w`; the first thing in it lands on the grid. */
void Editor::moveStamp(Vec2 w) {
  Vec2 lo{1e9f, 1e9f}, hi{-1e9f, -1e9f}; auto take = [&](Vec2 p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)}; };
  for (auto& i : stamp_) if (i.ground) for (auto& p : i.points) take(p.at); else take(i.pos);
  Vec2 a = stamp_[0].ground ? stamp_[0].points[0].at : stamp_[0].pos, by = snap(a + w - (lo + hi) * .5f) - a; if (!(by == Vec2{})) for (auto& i : stamp_) i.shift(by);
}
/** Pasting or undoing meanwhile can take the numbers it has. */
void Editor::numberStamp() { if (stamp_.empty()) return; int d = level_.nextId - stamp_[0].id; if (d) for (auto& i : stamp_) { i.id += d; for (int& k : i.links) k += d; } }
void Editor::placeStamp() {
  numberStamp(); int top = 0; for (auto& i : level_.items) top = std::max(top, i.group); // one group, so that it moves as one
  std::vector<int> made; for (Item i : stamp_) { i.group = stamp_.size() > 1 ? top + 1 : 0; made.push_back(level_.add(std::move(i)).id); } numberTeensies(made);
  for (int id : made) if (Item* i = level_.find(id)) settle(*i);
  numberStamp(); ui_.ring(ui_.in.x, ui_.in.y, GOLD, 70); ui_.noise(Sound::Place, .9f); if (stamp_.size() > 1) say("Placed as one group. Ctrl+Shift+G takes it apart");
}

/** The list on the left. Returns its height. */
float Editor::presetRows(float x, float y, const std::string& find) {
  float y0 = y, s = ui_.s; const Entry* style = levelStyle(); if (style && readyFor_ != style->ref) readyPresets(*style);
  auto fits = [&](const std::string& n) { return find.empty() || std::search(n.begin(), n.end(), find.begin(), find.end(), [](char a, char b) { return tolower(uint8_t(a)) == tolower(uint8_t(b)); }) != n.end(); };
  auto tile = [&](const Preset& p, bool own) {
    if (!fits(p.name)) return false; Rect r{x, y, 192, 104}; y += 108; if (r.y > 680 || r.y + r.h < 60) return false;
    Rect no{r.x + r.w - 66, r.y + 81, 62, 21}; bool gone = false, overNo = own && ui_.hover(no), over = ui_.hover(r) && !overNo, on = !stamp_.empty() && stampName_ == p.name; float lit = ui_.glow("pr/" + p.name, over || on);
    gfx_.fill({r.x * s, r.y * s, r.w * s, r.h * s}, on ? 0xffffc93c : over ? 0x90406fb4 : 0x287a5030); Rect v{r.x + 4, r.y + 4, r.w - 8, 76}; gfx_.fill({v.x * s, v.y * s, v.w * s, v.h * s}, level_.mood.sky | 0xff000000);
    ui_.grow(v, 1 + .05f * lit); sketchItems(gfx_, pictures_, p.items, {v.x * s, v.y * s, v.w * s, v.h * s}); gfx_.pop();
    ui_.labelFit(p.name, r.x + 8, r.y + 91, own ? 114 : 178, 14, INK); if (own) gone = ui_.button("prx" + p.name, no, "Delete");
    if (overNo) ui_.tip("Moves this preset to the recycle bin"); if (over) { ui_.tip(p.tip); if (ui_.in.pressed) { usePreset(p); return false; } }
    if (gone) { asked_ = Page::None; confirmText_ = "Move the preset \"" + p.name + "\" to the recycle bin?"; auto file = p.file; confirm_ = [this, file] { page_ = Page::None; if (!store_.remove(file)) say("Could not delete it", true); readPresets(); }; page_ = Page::Confirm; }
    return gone;
  };
  if (find.empty()) { Rect b{x, y, 192, 28}; if (ui_.button("prnew", b, "Save selection", false, !chosen_.empty())) askPreset(); if (ui_.hover(b)) ui_.tip(chosen_.empty() ? "Select some objects in the level first" : "Keeps what is selected, to use it again in any level"); y += 33; }
  for (auto& p : own_) if (tile(p, true)) break;
  for (auto& p : ready_) tile(p, false);
  return y - y0;
}

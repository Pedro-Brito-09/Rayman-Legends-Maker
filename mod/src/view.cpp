// Finding things again: what was used lately, picking up what is under the mouse, the pictures of a set, and hiding what is in the way.
#include "editor.h"
#include <algorithm>
#include <cmath>

void Editor::usedNow(const Entry& e) {
  Value v = Value::array(); v.items().push_back(e.ref); for (auto& k : settings_["lately"].items()) if (k.str() != e.ref && v.items().size() < 12) v.items().push_back(k);
  bool same = settings_["lately"].items().size() == v.items().size() && !v.items().empty() && settings_["lately"][0].str() == e.ref; settings_.at("lately") = v; if (!same) store_.saveSettings(settings_);
}
std::vector<const Entry*> Editor::lately() const {
  std::vector<const Entry*> v; const Value* all = settings_.find("lately"); if (all) for (auto& k : all->items()) if (auto* e = catalog_.find(k.str())) if (advanced_ || e->tested()) v.push_back(e); return v;
}

/** The thing under the mouse becomes what is placed next, just as it is. */
void Editor::pickUp() {
  const Item* i = level_.find(pick(world(ui_.in.x, ui_.in.y), false)); if (!i) return say("Point at something first. I picks it up to place more of it");
  const Item like = *i; const Entry* e = catalog_.find(like.ref); if (!e) return; restyle_ = false; usePalette(*e);
  if (ghost_ && !ghost_->ground) { int id = ghost_->id; Vec2 at = ghost_->pos; *ghost_ = like; ghost_->id = id; ghost_->pos = at; ghost_->group = 0; ghost_->links.clear(); ghost_->parent = 0; ghost_->leaves = false; ghost_->locked = false; }
  say("Picked up: " + like.name + ". " + (like.ground ? "Draw more of it" : "Click to place more like it"));
}

int Editor::picture(const Item& i) { if (const Value* s = i.setting("/AtlasIndex")) return s->i(); const Value* d = catalog_.example(i.ref); return d ? (*d)["AtlasIndex"].i() : 0; }
/** The next or the previous picture of what is being placed or is selected. */
void Editor::flick(int by) {
  int n = 0, last = 0, of = 0; auto one = [&](Item& i) { const Entry* e = catalog_.find(i.ref); if (!e || e->pictures < 2) return; last = ((picture(i) + by) % e->pictures + e->pictures) % e->pictures; of = e->pictures; i.set("/AtlasIndex", last); n++; };
  if (ghost_) one(*ghost_); else for (int id : chosen_) if (Item* i = level_.find(id)) one(*i);
  if (n == 1) say("Picture " + std::to_string(last + 1) + " of " + std::to_string(of)); else if (!n) say("Only scenery that comes in several shapes has more pictures");
}

/** The two ends of a piece of scenery that can be made longer, where they are now. */
std::vector<Vec2> Editor::tips(const Item& i) {
  const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); if (!e || !(e->stretch || e->kind == Entry::Line)) return {}; const Value* own = catalog_.example(i.ref); if (!own) return {};
  auto& list = (*own)["PointsList"]["LocalPoints"].items(); std::vector<Vec2> all; if (list.size() < 2) return {};
  for (auto& v : list) { const Vec2 p{v["POS"][0].f(), v["POS"][1].f()}; all.push_back(i.pos + Vec2{p.x * i.scale.x * (i.flip ? -1.f : 1.f), p.y * i.scale.y}.turned(i.angle)); }
  if (i.flip) std::reverse(all.begin(), all.end()); return all; // mirrored: keeps its upper side up
}
void Editor::unroll(Item& i) {
  const auto all = tips(i); if (all.size() < 2) return; i.points.clear(); for (Vec2 p : all) i.points.push_back({p, 0}); { auto& list = (*catalog_.example(i.ref))["PointsList"]["LocalPoints"].items(); const Value &a = list.front()["POS"], &b = list.back()["POS"]; const float t = valueOf(i, "/Thickness") * Item::girth({b[0].f() - a[0].f(), b[1].f() - a[1].f()}, i.scale); if (std::fabs(t - valueOf(i, "/Thickness")) > .001f) i.set("/Thickness", std::round(t * 1000) / 1000); } // as thick as it was
  i.ground = true; i.closed = false; i.angle = 0; i.flip = false; i.scale = {1, 1}; point_ = -1; ui_.noise(Sound::Place); say("Drag its two ends. Double click it to add a point in between");
}

int Editor::layer(const Item& i) { return i.z < -.1f ? 0 : i.z > .1f ? 2 : 1; }
bool Editor::tucked(const Item& i) const { return veils_ >> layer(i) & 1 || veiled_.count(i.id); }
void Editor::hiding() {
  const Input& in = ui_.in; static const char* WHAT[] = {"what is behind the players", "everything at the players", "what is in front of the players"};
  for (int k = 0; k < 3; k++) if (in.key('1' + k)) { veils_ ^= 1 << k; say(std::string(veils_ >> k & 1 ? "Hiding " : "Showing ") + WHAT[k] + (veils_ >> k & 1 ? ". Only here, not when playing" : "")); }
  if (in.key('N') && in.shift) { bool any = veils_ || !veiled_.empty(); veils_ = 0; veiled_.clear(); say(any ? "Everything shows again" : "Nothing is hidden"); }
  else if (in.key('N')) { if (chosen_.empty()) say("Select what should be out of the way first. N hides it, Shift+N shows it again"); else { say(std::to_string(chosen_.size()) + (chosen_.size() == 1 ? " object is" : " objects are") + " out of the way. Shift+N shows everything again"); veiled_.insert(chosen_.begin(), chosen_.end()); chosen_.clear(); } }
  if (ghost_) veils_ &= ~(1 << layer(*ghost_)); // one wants to see what one places
  std::erase_if(chosen_, [&](int id) { const Item* i = level_.find(id); return i && tucked(*i); });
}
void Editor::drawHidden() {
  if (!veils_ && veiled_.empty()) return; int n = 0; for (auto& i : level_.items) n += tucked(i); if (!n) return;
  std::string t = std::to_string(n) + (n == 1 ? " object" : " objects") + " hidden. Click here to show everything"; float w = gfx_.textWidth(t, 13 * .78f) + 28, x = ui_.w() / 2 - w / 2; Rect r{x, ui_.w() < 1260 ? 90.f : 58.f, w, 24}; // clear of the handles' buttons
  ui_.cover(r); if (ui_.button("unhide", r, t)) { veils_ = 0; veiled_.clear(); } if (ui_.hover(r)) ui_.tip("Shift+N. 1, 2 and 3 hide what is behind, at and in front of the players");
}

void Editor::goLevelPage() { ui_.scrollTo("about", 0); page_ = Page::Level; older_ = store_.older(file_); doubts_ = doubts(); }
/** Going back to how the level was at an earlier save. It is a change like any other, so Ctrl+Z takes it back. */
void Editor::olderRows(float x, float y, float w) {
  if (older_.empty()) return; ui_.label("Older versions", x, y + 10, 17); y += 26; FILETIME f; GetSystemTimeAsFileTime(&f); const uint64_t now = uint64_t(f.dwHighDateTime) << 32 | f.dwLowDateTime; const float each = (w - 15) / 4;
  for (size_t k = 0; k < older_.size() && k < 4; k++) {
    uint64_t s = now > older_[k].time ? (now - older_[k].time) / 10000000 : 0; std::string t = s < 3600 ? std::to_string(std::max<uint64_t>(1, s / 60)) + " min ago" : s < 86400 ? std::to_string(s / 3600) + (s < 7200 ? " hour ago" : " hours ago") : std::to_string(s / 86400) + (s < 172800 ? " day ago" : " days ago");
    Rect r{x + (each + 5) * float(k), y, each, 28}; if (ui_.hover(r)) ui_.tip("Brings back how the level was then. Ctrl+Z undoes it, and nothing is saved until you save"); if (!ui_.button("old" + std::to_string(k), r, t)) continue;
    Level l; std::string why; if (!store_.open(older_[k].file, l, why)) { say("Cannot open it: " + why, true); continue; }
    remember(); l.online = level_.online; cancel(); chosen_.clear(); level_ = std::move(l); rest_.clear(); remember(); page_ = Page::None; say("The level is as it was " + t + ". Ctrl+Z takes you back"); return;
  }
}

/** An outline that travels the way the thing will when playing. All of them share one clock, so one sees who takes turns with whom. */
void Editor::drawGoing(const Item& i, bool sel) {
  const Motion& m = i.motion; if (!m.kind || m.seconds < .05f) return; const float t = ui_.time(); const Vec2 mid = pivotOf(i); const auto crew = level_.crew(i);
  auto show = [&](Vec2 by, float a, float size) { for (int id : crew) if (const Item* o = level_.find(id)) { Item g = *o; if (o->ground) for (auto& q : g.points) q.at = mid + by + ((q.at - mid) * size).turned(a); else { g.shift(mid + by + ((g.centre() - mid) * size).turned(a) - g.centre()); g.angle += a; if (size != 1) resize(g, {size, size}); } outline(g, sel ? 0xe070e0ff : 0x6070e0ff, sel ? 2.f : 1.5f); } };
  if (m.kind == Motion::Steps) { const Motion::Pose p = m.pose(m.loops() ? t : std::fmod(t, m.length() + 1.5f)); return show(p.at, p.turn * 3.14159265f / 180, p.size); }
  bool line = m.kind == Motion::Line;
  auto eased = [&](float at) { const float e = std::min(.6f, m.seconds * .25f) / m.seconds, v = 1 / (1 - e); at = std::clamp(at, 0.f, 1.f); return at < e ? v * at * at / (2 * e) : at > 1 - e ? 1 - v * (1 - at) * (1 - at) / (2 * e) : v * (at - e / 2); }; // slow at both ends, as Cook::mover makes it
  if (line && m.waits) show(m.to * eased(std::fmod(t, m.seconds + 1.5f) / m.seconds), 0, 1);
  else if (line) { float at = std::fmod(t / (2 * m.seconds) + m.offset, 1.f) * 2; show(m.to * (at < 1 ? eased(at) : 1 - eased(at - 1)), 0, 1); }
  else {
    float a = std::fmod(t / m.seconds + (m.waits ? 0 : m.offset), 1.f) * 2 * 3.14159265f;
    if (m.kind == Motion::Circle) show(m.to - m.to.turned(a), 0, 1); else show({}, i.flip && !i.ground && !m.whole ? -a : a, 1);
  }
}

namespace {
bool has(const std::string& a, const std::string& b) { return std::search(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) { return tolower(uint8_t(x)) == tolower(uint8_t(y)); }) != a.end(); }
/** What people may call things, and parts of the names those have here. A group is named with a # before it. */
constexpr const char* CALLED[][2] = {
  {"coin", "lum"}, {"ring", "lum"}, {"jump", "bumper|bouncy|geyser"}, {"spring", "bumper|bouncy|geyser"}, {"trampoline", "bumper|bouncy"}, {"bounce", "bumper|bouncy"}, {"enemy", "#Enemies"}, {"monster", "#Enemies"}, {"trap", "#Hazards"}, {"danger", "#Hazards"},
  {"spike", "spik|thorn"}, {"goal", "exit door"}, {"finish", "exit door"}, {"end", "exit door"}, {"music", "music trigger|sound zone"}, {"song", "music trigger"}, {"sound", "music trigger|sound zone"}, {"noise", "sound zone"}, {"ambience", "sound zone"}, {"shake", "camera shake"}, {"quake", "camera shake"}, {"pause", "relay"}, {"spawn", "start"}, {"save", "checkpoint"}, {"prisoner", "teensy"}, {"friend", "teensy"}, {"box", "block"}, {"crate", "block"}, {"health", "heart"}, {"life", "heart"},
  {"switch", "trigger|floor button"}, {"button", "trigger"}, {"lever", "trigger"}, {"rope", "chain|zipline|vine|rope"}, {"climb", "vine|chain|leaf screw"}, {"fan", "wind"}, {"fire", "flame|dragon|lava|candle|campfire|chilli"}, {"elevator", "lift|rising"}, {"teleport", "portal"},
  {"warp", "portal"}, {"frog", "murphy trigger|to dig|sliding platform|rising platform|souffle|to cut|cut plant|bellows|wagon|wheel"}, {"murphy", "murphy trigger|to dig|sliding platform|rising platform|souffle|to cut|cut plant|bellows|wagon|wheel"}, {"duck", "duck trigger"}, {"chicken", "duck trigger"}, {"form", "duck trigger|mosquito"}, {"fly", "mosquito|mosquito speed"}, {"flying", "mosquito|mosquito speed"}, {"moskito", "mosquito|mosquito speed"}, {"shooter", "mosquito|mosquito speed"}, {"plant", "fern|bush|flower|leaves|grass|vine|root"}, {"dig", "to dig"}, {"rain", "#Effects"}, {"particle", "#Effects"},
  {"swim", "water|fish"}, {"secret", "hide when close"}, {"zoom", "camera zone"}, {"boss", "dragon|minotaur|giant"}, {"cannon", "launcher|shoot"}, {"bullet", "launcher|shoot"}, {"food", "tomato|melon|corn|lime|cake|souffle|pizza"}};
}
/** Whether a search in the main list finds this. */
bool Editor::called(const Entry& e, const std::string& q) const {
  if (has(e.name, q) || (q.size() > 3 && has(e.group, q))) return true; if (e.family && e.first_) { if (has(e.family, q)) return true; if (q.size() > 2) for (auto& k : catalog_.entries()) if (k.family && !strcmp(k.family, e.family) && has(k.name, q)) return true; } if (q.size() < 3) return false;
  if (q.size() > 4 && e.flat() && (finds(e.also, q) || finds(e.file.substr(e.file.rfind('/') + 1), q))) return true; // by the names in the game files
  for (auto& [word, names] : CALLED) if (std::string(word).size() >= q.size() ? (q.size() > 3 || q == word) && has(std::string(word).substr(0, q.size()), q) : has(q, word) && q.size() <= std::string(word).size() + 2) { // "spikes" too
    std::string all = names; for (size_t a = 0; a <= all.size();) { size_t b = std::min(all.find('|', a), all.size()); std::string n = all.substr(a, b - a); if (n[0] == '#' ? e.group == n.substr(1) : has(e.name, n)) return true; a = b + 1; } }
  return false;
}

/** Scatters what is being placed along the way of the mouse, each a little different. */
bool Editor::sprinkle(Vec2 w) {
  const Entry* e = ghost_ && !ghost_->ground ? catalog_.find(ghost_->ref) : nullptr; if (!e || e->group != "Scenery" || !ui_.in.shift || !ui_.in.down) { sprinkled_.reset(); return false; }
  Box b = box(*ghost_); float gap = std::max(.6f, std::min(b.half.x, b.half.y) * 1.5f); if (sprinkled_ && (w - *sprinkled_).length() < gap) return true;
  auto roll = [](float lo, float hi) { return lo + (hi - lo) * float(rand()) / float(RAND_MAX); }; sprinkled_ = w;
  Item i = *ghost_; i.id = level_.nextId; i.flip = roll(0, 1) < .5f; i.scale = ghost_->scale * roll(.75f, 1.2f); i.z = ghost_->z - roll(0, .1f); if (e->pictures > 1) i.set("/AtlasIndex", int(roll(0, .999f) * float(e->pictures)));
  i.pos = under(w, i.z); settle(i); float deck = -1e9f; for (float y : floors(i.pos.x)) if (y < w.y + 1 && y > w.y - 4 && y > deck) deck = y;
  if (int id = level_.add(i).id; deck > -1e8f) rooting_.push_back({id, {i.pos.x, deck}, 0}); // its foot goes into the ground
  ghost_->id = level_.nextId; ui_.ring(ui_.in.x, ui_.in.y, 0xffffc93c); ui_.noise(Sound::Place, roll(.9f, 1.1f)); return true;
}

std::vector<int> insert(Level& level, const std::vector<Item>& items, Vec2 by); // editor.cpp
/** Copies the selection. Pressed again after moving a copy, the next one goes just as far on. */
void Editor::duplicate() {
  std::vector<Item> v = taken(); if (v.empty()) return; Vec2 mid{}; for (auto& i : v) mid = mid + i.centre(); mid = mid * (1 / float(v.size()));
  bool again = !twins_.empty() && twins_ == chosen_; Vec2 by = again ? mid - twinsOf_ : Vec2{step_ * 2, 0}; if (by.length() < .05f) by = {step_ * 2, 0};
  chosen_ = insert(level_, v, by); numberTeensies(chosen_); twins_ = chosen_; twinsOf_ = mid; if (again) say("Copied as far on as the last one");
}

// What is in the level: the icons and names over it, clicking inside zones, and the list of everything under "In level".
#include "editor.h"
#include "sign.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>

int groupAt(const std::string& name); // panels.cpp

/** Whether the level shows little or nothing of it before it is played, so that it gets an icon and its name. */
bool Editor::faint(const Entry& e) const {
  if (auto k = faint_.find(&e); k != faint_.end()) return k->second;
  static const std::set<std::string> FAINT{"Lum bubble", "Big lum bubble", "King Lum", "Heart bubble", "Treasure chest", "Phial", "Fire patch", "Flame thrower", "Lava root", "Dark creature", "Baby piranha", "One-way portal", "Start", "Checkpoint", "Portal", "Wind up", "Wind zone", "Sideways wind", "Water current", "Root on a trigger", "Lightning strike", "Dark blocker", "Bone stack", "Ice block", "Bone block, wide", "Metal block, tall", "Force field"};
  auto has = [&](const char* s) { return e.file.find(s) != std::string::npos; };
  const bool is = (has("logicactor") && !Cook::ending(e.file)) || has("cameramodifier") || has("force/") || has("schematic_ground") || has("invisibleground") || has("shadowcastfrieze") || has("lightfrieze") || has("simplefog") || FAINT.count(e.name) || e.group == "Effects" || const_cast<Catalog&>(catalog_).unseen(e);
  return faint_[&e] = is;
}
/** Half the size of the icon over a thing, 0 without one. */
float Editor::badge(const Item& i) const { const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); return e && faint(*e) ? std::clamp(.75f * unit(), 11.f, 30.f) : 0; }

/** The thing whose name in the level is under the mouse, or 0. */
int Editor::nameAt() const { for (auto k = labels_.rbegin(); k != labels_.rend(); ++k) if (k->first.has(ui_.in.x, ui_.in.y)) return k->second; return 0; }
/** Whether only the empty inside of a zone or of something huge is there. A click selects it, but dragging still draws a box. */
bool Editor::roomy(int id, Vec2 w) const { const Item* i = level_.find(id); float size = 0; return i && nameAt() != id && hits(*i, w, size) && size >= ROOM && !(size >= VAST && selected(id)); } // a very large one is dragged by what shows of it once it is selected

/** Hides things while editing, or shows them again when none of them shows. */
void Editor::veil(const std::vector<int>& ids, bool away) {
  for (int id : ids) if (const Item* i = level_.find(id)) { if (away) { veiled_.insert(id); std::erase(chosen_, id); } else { veiled_.erase(id); veils_ &= ~(1 << layer(*i)); } }
}

/** Everything in the level by type, to find, select, hide and lock. */
void Editor::levelList(float x) {
  if (bool on = names_; ui_.checkbox("names", {x, 134, 204, 24}, "Names in the level", on)) { names_ = on; settings_.at("names") = on; store_.saveSettings(settings_); }
  if (ui_.hover({x, 134, 204, 24})) ui_.tip("Shows the names of zones, triggers and other objects that are not visible when playing");
  struct Row { const Item* i; const Entry* e; }; std::map<std::pair<int, std::string>, std::vector<Row>> all;
  auto kind = [&](const Item& i, const Entry* e) -> std::string {
    if (e && !e->group.empty()) return e->group; if (i.ground) return "Ground"; if (!e || !faint(*e)) return "Others"; const std::string m = catalog_.mark(*e);
    if (m == "amb" || m == "mus" || m == "rfx") return "Sounds and music"; if (m == "cameramodifier" || m == "film") return "Cameras and scenes"; if (m == "particle" || m == "afx") return "Effects"; if (m.rfind("tween", 0) == 0) return "Movers"; if (m == "actor") return "Others"; return "Logic"; };
  std::map<int, std::vector<Row>> kids; if (search_.empty()) for (auto& i : level_.items) if (i.parent) kids[i.parent].push_back({&i, catalog_.find(i.ref)}); // they stand below what they are attached to
  for (auto& i : level_.items) { if (i.parent && search_.empty()) continue; const Entry* e = catalog_.find(i.ref); if (!search_.empty() && !finds(i.name, search_) && !(e && called(*e, search_))) continue; std::string g = kind(i, e); all[{groupAt(g), g}].push_back({&i, e}); }
  auto sub = [](const std::string& g, const std::string& n) { return g + "/" + n; };
  if (listSeen_ != chosen_) { // selected in the level: the list goes there
    listSeen_ = chosen_; if (!fromList_ && !chosen_.empty()) if (const Item* i = level_.find(chosen_[0])) { const int own = i->id; while (const Item* p = search_.empty() ? level_.find(i->parent) : nullptr) { i = p; folded_.erase(i->id); } const std::string g = kind(*i, catalog_.find(i->ref)); wide_.insert(g); wide_.insert(sub(g, i->name)); follow_ = own; followFor_ = .45f; } fromList_ = false;
  }
  if (followFor_ > 0) followFor_ -= ui_.dt; else follow_ = 0;
  std::vector<int> pickAll, hide, lock; bool away = false, shut = false; int go = 0; auto whole = [&](std::vector<int> v) { return search_.empty() ? level_.family(v) : v; }; /* while searching only what is listed */ const float s = ui_.s;
  auto ids = [](const Row* from, const Row* to) { std::vector<int> v; for (; from != to; from++) v.push_back(from->i->id); return v; };
  auto ends = [&](const std::string& id, float y, const Row* from, const Row* to) { // the eye and the lock at the end of a row
    bool shown = false, open = false; for (auto* k = from; k != to && !(shown && open); k++) { shown |= !tucked(*k->i); open |= !k->i->locked; }
    for (int k = 0; k < 2; k++) {
      Rect r{x + 152 + 21 * float(k), y, 21, 25}; const bool on = k ? !open : !shown, over = ui_.hover(r); const float lit = ui_.glow(id + (k ? "/lock" : "/eye"), over);
      sign(gfx_, k ? open ? "unlocked" : "locked" : shown ? "eye" : "eye shut", {(r.x + 10.5f) * s, (r.y + 12.5f) * s}, (8 + 1.5f * lit) * s, on || over ? 1.f : .4f);
      if (over) { ui_.tip(k ? open ? "Lock: clicks in the level go past it" : "Unlock" : shown ? "Hide while editing. It still shows when playing" : "Show again"); if (ui_.in.pressed) { ui_.noise(Sound::Tick, on ? 1.12f : .88f); (k ? lock : hide) = whole(ids(from, to)); (k ? shut : away) = k ? open : shown; } }
    }
  };
  ui_.scroll("inlevel", {x - 4, 164, 212, 500}, [&](float y) {
    const float y0 = y; const bool finding = !search_.empty();
    if (all.empty()) { ui_.label(level_.items.empty() ? "Nothing in this level yet" : "Nothing found", x + 8, y + 14, 14); return 30.f; }
    auto row = [&](const Row& r, float in, float at) {
      if (r.i->id == follow_) ui_.scrollTo("inlevel", std::max(0.f, at - y0 - 200)); if (at > 680 || at < 130) return;
      const auto below = kids.find(r.i->id); const bool folds = below != kids.end(); Rect q{x + in, at, (folds ? 132 : 150) - in, 25}; const bool over = ui_.hover(q), on = selected(r.i->id), off = tucked(*r.i); const float lit = ui_.glow("il/" + std::to_string(r.i->id), over || on, 18);
      if (lit > 0) gfx_.fill({q.x * s, q.y * s, q.w * s, q.h * s}, fade(on ? 0xffffc93c : 0xff406fb4, (on ? .56f : .32f) * lit));
      Rect from; Vec2 mid{(q.x + 12) * s, (at + 12.5f) * s}; if (r.e && pictures_.find(r.e->ref, from)) gfx_.image(pictures_.sheet(), {mid.x - 11 * s, mid.y - 11 * s, 22 * s, 22 * s}, from, off ? 0x60ffffff : WHITE); else sign(gfx_, r.e ? catalog_.mark(*r.e) : "actor", mid, 10 * s, off ? .4f : 1);
      ui_.labelFit(r.i->name, q.x + 27, at + 12.5f, q.w - 29, 13, off ? fade(INK, .5f) : INK);
      if (over) { char t[90]; snprintf(t, sizeof t, "At x %.0f, y %.0f. Click to select it and go there, with Shift to select several", double(r.i->centre().x), double(r.i->centre().y)); ui_.tip(t); if (ui_.in.pressed) go = r.i->id; }
      if (folds) { // the arrow that folds away what is attached to it
        Rect f{x + 132, at, 19, 25}; const bool shut_ = folded_.count(r.i->id), hot = ui_.hover(f); const float t = ui_.glow("il/" + std::to_string(r.i->id) + "/fold", !shut_, 14) * 1.5708f, c = std::cos(t), n = std::sin(t); const Vec2 m{(f.x + 9.5f) * s, (f.y + 12.5f) * s};
        auto at_ = [&](float px, float py) { return Vec2{m.x + (px * c - py * n) * s, m.y + (px * n + py * c) * s}; }; gfx_.triangle(at_(-3, -5), at_(5, 0), at_(-3, 5), hot ? INK : fade(INK, .6f));
        if (hot) { const size_t many = level_.family({r.i->id}).size() - 1; ui_.tip((shut_ ? "Show the " : "Fold away the ") + std::to_string(many) + (many == 1 ? " object" : " objects") + " attached to it"); if (ui_.in.pressed) { if (shut_) folded_.erase(r.i->id); else folded_.insert(r.i->id); } }
      }
      ends("il/" + std::to_string(r.i->id), at, &r, &r + 1);
    };
    std::function<void(const Row&, float, float&)> tree = [&](const Row& r, float in, float& at) { row(r, in, at); at += 26; if (auto k = kids.find(r.i->id); k != kids.end()) at += ui_.fold("kids/" + std::to_string(r.i->id), !folded_.count(r.i->id), at, [&](float at) { const float top = at; for (auto& c : k->second) { const float s0 = at; tree(c, std::min(in + 12, 64.f), at); if (s0 < 680 && s0 > 130) { const float lx = (x + std::min(in + 12, 64.f) - 5) * s; gfx_.fill({lx, (s0 - 2) * s, 2 * s, 16 * s}, 0xff9be86a); gfx_.fill({lx, (s0 + 12) * s, 7 * s, 2 * s}, 0xff9be86a); } } return at - top; }); };
    auto head = [&](const std::string& key, const std::string& text, float in, float& at, const Row* from, const Row* to, bool wide) {
      Rect q{x + in, at, 148 - in, 26}; if (at < 690 && at > 130) { if (ui_.button("ih/" + key, q, text, wide)) { if (ui_.in.shift) pickAll = whole(ids(from, to)); else if (wide) wide_.erase(key); else wide_.insert(key); } if (ui_.hover(q)) ui_.tip("With Shift: selects all of them, with what is attached to them"); ends("ih/" + key, at, from, to); } at += 30; };
    for (auto& [name, rows] : all) {
      const std::string& g = name.second;
      const bool wide = finding || wide_.count(g); if (wide) std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { int c = strcmp(a.i->name.c_str(), b.i->name.c_str()); return c ? c < 0 : a.i->centre().x < b.i->centre().x; });
      head(g, g + " (" + std::to_string(rows.size()) + ")", 0, y, rows.data(), rows.data() + rows.size(), wide);
      y += ui_.fold("ih/" + g, wide, y, [&, &rows = rows](float t) { const float t0 = t;
        for (size_t a = 0, b; a < rows.size(); a = b) {
          for (b = a; b < rows.size() && rows[b].i->name == rows[a].i->name; b++) {}
          if (b - a < 5) { for (size_t k = a; k < b; k++) tree(rows[k], 4, t); continue; }
          const std::string key = sub(g, rows[a].i->name); const bool more = wide_.count(key); head(key, rows[a].i->name + " (" + std::to_string(b - a) + ")", 8, t, rows.data() + a, rows.data() + b, more);
          t += ui_.fold("ih/" + key, more, t, [&](float u) { const float u0 = u; for (size_t k = a; k < b; k++) tree(rows[k], 12, u); return u + 3 - u0; });
        }
        return t + 4 - t0; });
    }
    return y - y0;
  });
  if (!hide.empty()) veil(hide, away);
  if (!lock.empty()) for (int id : lock) if (Item* i = level_.find(id)) i->locked = shut;
  if (!pickAll.empty()) { cancel(); chosen_.clear(); for (int id : pickAll) if (const Item* i = level_.find(id); i && !i->locked && !tucked(*i)) chosen_.push_back(id); fromList_ = true; }
  if (const Item* i = level_.find(go)) { if (tucked(*i)) veil({go}, false); if (!ui_.in.shift) cancel(); select(go, ui_.in.shift); if (!ui_.in.shift) look(bounds(*i), i->z); fromList_ = true; }
}

// Things attached to others: while playing they go along with them (cook.cpp), and in the editor they move with them too.
#include "editor.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <set>

std::vector<Item> Editor::taken() const {
  std::vector<int> ids = level_.family(chosen_); std::sort(ids.begin(), ids.end()); std::vector<Item> v; for (auto& i : level_.items) if (std::binary_search(ids.begin(), ids.end(), i.id)) v.push_back(i); return v;
}

/** After every change: what is attached goes where its parent went. Counted from how all stood before a drag began, so that nothing adds up. */
void Editor::carry() {
  if (std::none_of(level_.items.begin(), level_.items.end(), [](const Item& i) { return i.parent; })) { rest_.clear(); carried_.clear(); return; }
  std::map<int, Item*> by; for (auto& i : level_.items) by[i.id] = &i; std::set<int> done; const std::set<int> held(chosen_.begin(), chosen_.end());
  auto get = [&](int id) { auto k = by.find(id); return k == by.end() ? nullptr : k->second; };
  std::function<void(Item&)> go = [&](Item& i) {
    if (!done.insert(i.id).second) return; Item* p = get(i.parent); if (!p) return; go(*p);
    auto a = rest_.find(p->id), b = rest_.find(i.id); if (a == rest_.end() || b == rest_.end() || b->second.parent != i.parent) return;
    if (held.count(i.id) && !i.locked) for (const Item* q = p; q; q = get(q->parent)) if (held.count(q->id)) return; // moved along with it already
    const Stand &was = a->second, &own = b->second; Vec2 from = was.pos, to = p->pos; float turn = 0; bool whole = true;
    if (p->ground) { // a new shape is no movement
      whole = p->points.size() == was.points.size(); if (whole) {
        from = was.points[0].at; to = p->points[0].at; const Vec2 u = was.points[1].at - from, v = p->points[1].at - to; if ((u - v).length() > .001f) turn = std::remainder(std::atan2(v.y, v.x) - std::atan2(u.y, u.x), 6.2831853f);
        for (size_t k = 0; whole && k < was.points.size(); k++) whole = (p->points[k].at - to - (was.points[k].at - from).turned(turn)).length() < .02f; }
    } else if (!(p->scale == was.scale)) whole = false; else turn = std::remainder(p->angle - was.angle, 6.2831853f);
    if (!whole) to = from, turn = 0; const float deeper = p->z - was.z; const bool moves = !(to == from) || turn != 0 || deeper != 0;
    if (!moves && !carried_.count(i.id)) return; carried_.insert(i.id);
    auto way = [&](Vec2 v) { return turn == 0 ? v + (to - from) : to + (v - from).turned(turn); };
    if (i.ground) { if (i.points.size() == own.points.size()) for (size_t k = 0; k < i.points.size(); k++) i.points[k].at = way(own.points[k].at); } else { i.pos = way(own.pos); i.angle = turn == 0 ? own.angle : std::remainder(own.angle + turn, 6.2831853f); }
    i.motion = own.motion; if (turn != 0) i.motion.bend([&](Vec2 v) { return v.turned(turn); }); i.z = std::clamp(own.z + deeper, -1000.f, 1000.f);
  };
  for (auto& i : level_.items) if (i.parent) go(i);
  if (ui_.in.down) { if (!rest_.empty()) return; }
  rest_.clear(); carried_.clear(); auto keep = [&](const Item& i) { rest_[i.id] = {i.pos, i.motion, i.scale, i.z, i.angle, i.parent, i.points}; };
  for (auto& i : level_.items) if (i.parent) { keep(i); if (const Item* p = get(i.parent); p && !rest_.count(p->id)) keep(*p); }
}

void Editor::attach(int to) {
  const Item* p = level_.find(to); if (!p) return; int n = 0; bool round = false; Vec2 at = screen(p->centre(), p->z);
  for (int id : chosen_) if (Item* i = level_.find(id); i && id != to) {
    bool inner = false; for (int q = i->parent, k = 0; q && k < 5000; k++) { inner |= selected(q); const Item* o = level_.find(q); q = o ? o->parent : 0; } if (inner) continue; // it comes along with its own parent
    if (level_.hangs(to, id)) { round = true; continue; } if (const Entry* e = catalog_.find(i->ref); e && e->name == "Start") { say("The Start stays where it is", true); continue; }
    if (i->parent != to) i->leaves = false; i->parent = to; n++;
  }
  if (n) { ui_.ring(at.x, at.y, 0xff9be86a); ui_.noise(Sound::Link); say((n == 1 ? "Attached to " : std::to_string(n) + " objects attached to ") + p->name + (n == 1 ? ". It goes where that goes" : ". They go where it goes")); }
  else if (round) say(p->name + " is attached to this already, so it cannot be the other way round too", true);
}

/** Whether a piece of ground or scenery never moves, so that being attached to it does nothing. */
bool Editor::rests(int id) const {
  for (int k = 0; id && k < 5000; k++) {
    const Item* i = level_.find(id); if (!i) return true; const Entry* e = catalog_.find(i->ref); if (i->motion.kind || (!i->ground && !(e && e->flat()))) return false;
    for (auto& w : level_.items) if (!w.links.empty()) if (const Entry* q = catalog_.find(w.ref); q && Cook::wheel(q->file)) for (int l : w.links) if (const Item* t = level_.find(l); l == id || (t && t->group && t->group == i->group)) return false;
    id = i->parent;
  }
  return true;
}

void Editor::inspectHold(Item& i, float x, float& y, float w) {
  if (const Entry* e = catalog_.find(i.ref); e && e->name == "Start") return;
  const Rect to{x + w - 110, y - 2, 110, 26}; ui_.label(i.parent ? "Attached to" : "Not attached", x, y + 10, 15); if (ui_.button("tie", to, tool_ == Tool::Attach ? "Click an object" : "Attach to...", tool_ == Tool::Attach)) tool_ = tool_ == Tool::Attach ? Tool::Select : Tool::Attach;
  if (ui_.hover(to)) ui_.tip("Then click another object. This one goes and turns along with it, also here in the editor (U)"); y += 30;
  int go = 0; if (const Item* p = level_.find(i.parent)) {
    const Rect name{x, y, w - 76, 25}, off{x + w - 70, y, 70, 25}; if (ui_.button("tieto", name, p->name)) go = p->id; if (ui_.hover(name)) ui_.tip("Selects it"); const int parent = p->id;
    if (ui_.button("untie", off, "Detach")) { i.parent = 0; i.leaves = false; ui_.noise(Sound::Link, .75f); } y += 30;
    if (i.parent) { ui_.checkbox("leaves", {x, y, w, 24}, "Disappears with it", i.leaves); if (ui_.hover({x, y, w, 24})) ui_.tip("When the other one is picked up, popped or beaten, this is gone too"); y += 28; if (rests(parent)) { ui_.label("That never moves: give it a movement", x + 8, y + 6, 12, 0xffa02818); y += 20; } }
  }
  int n = 0; for (auto& k : level_.items) n += k.parent == i.id; if (n) { const Rect all{x, y, w, 25}; if (ui_.button("tied", all, "Select the " + (n == 1 ? std::string("object") : std::to_string(n) + " objects") + " attached to it")) { cancel(); chosen_.clear(); for (auto& k : level_.items) if (k.parent == i.id) chosen_.push_back(k.id); y += 30; return; } y += 30; }
  y += 6; if (go) { cancel(); select(go, false); }
}

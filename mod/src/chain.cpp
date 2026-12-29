// Things built along a curve: roots, falls and lum chains. Lums fly along it and stop with the last one at its end; the game closes them up when it is too short.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "cook.h"
#include "editor.h"

namespace {
constexpr const char* CHAIN = "7a3f8663/"; constexpr int STEPS = 24;
Vec2 curve(Vec2 a, Vec2 ta, Vec2 b, Vec2 tb, float t) { // the tangents are the distances to the handles of a Bezier curve
  ta = ta * 3; tb = tb * 3; float q = t * t, c = q * t; return a * (2 * c - 3 * q + 1) + ta * (c - 2 * q + t) + b * (3 * q - 2 * c) + tb * (c - q); }
/** Where the curve of `i` starts and which way it goes. The game gives a curve its place, angle and side, but not its size. */
Item unsized(const Item& i) { Item f; f.pos = i.pos; f.angle = i.angle; f.flip = i.flip; f.scale = {1, 1}; return f; }
std::vector<Vec2> trace(const std::vector<Vec2>& at, const std::vector<Vec2>& way) { std::vector<Vec2> v{at[0]}; for (size_t k = 1; k < at.size(); k++) for (int n = 1; n <= STEPS; n++) v.push_back(curve(at[k - 1], way[k - 1], at[k], way[k], float(n) / STEPS)); return v; }
float along(const std::vector<Vec2>& v) { float d = 0; for (size_t k = 1; k < v.size(); k++) d += (v[k] - v[k - 1]).length(); return d; }
/** Turns and stretches `v` the way that takes `a` to `b`. */
Vec2 like(Vec2 v, Vec2 a, Vec2 b) { float n = a.x * a.x + a.y * a.y; if (n < 1e-6f) return v; Vec2 k{(a.x * b.x + a.y * b.y) / n, (a.x * b.y - a.y * b.x) / n}; return {v.x * k.x - v.y * k.y, v.x * k.y + v.y * k.x}; }
}

bool Editor::chain(const Item& i, Chain& c) {
  if (i.ground) return false; const Value* e = catalog_.example(i.ref); if (!e) return false;
  c = {};
  if (const Entry* q = catalog_.find(i.ref); q && Cook::rope(q->file)) {
    c.rope = true; Vec2 end = place(i, Cook::ropeEnd(i, q->file)); for (int id : i.links) if (const Item* to = level_.find(id); to && !to->ground) { c.tied = id; end = to->pos; break; }
    c.at = {{}, unplace(i, end)}; c.way = {c.at[1] * (1 / 3.f), c.at[1] * (1 / 3.f)}; c.line = {i.pos, end}; c.length = (end - i.pos).length(); return true;
  }
  const Value* s = i.setting(Cook::PATH); if (!s || !Cook::readPath(s->str(), c.at, c.way)) { c.at.clear(); c.way.clear(); Cook::pathOf(*e, c.at, c.way); }
  if (c.at.size() < 2 || c.at.size() > Cook::PATH_MOST) return false;
  if (placeOf(i, std::string(CHAIN) + "nbLumsInPattern").empty()) { const Item f = unsized(i); for (Vec2 p : trace(c.at, c.way)) c.line.push_back(place(f, p)); c.length = along(c.line); return true; }
  auto get = [&](const std::string& p) { return valueOf(i, p); };
  std::string t = CHAIN; c.lums = std::max(1, int(get(t + "nbLumsInPattern"))); c.groups = std::max(1, int(get(t + "nbPatterns"))); c.space = get(t + "distanceBetweenFinalPositions"); c.gap = get(t + "distanceBetweenPatterns");
  c.need = float(c.groups - 1) * c.gap + float(c.groups * (c.lums - 1)) * c.space;
  const Item f = unsized(i); for (Vec2 p : trace(c.at, c.way)) c.line.push_back(place(f, p)); c.length = along(c.line); return true;
}
Vec2 Editor::place(const Item& i, Vec2 p) { return i.pos + Vec2{p.x * i.scale.x * (i.flip ? -1.f : 1.f), p.y * i.scale.y}.turned(i.angle); }
Vec2 Editor::unplace(const Item& i, Vec2 w) { Vec2 p = (w - i.pos).turned(-i.angle); return {p.x / (std::fabs(i.scale.x) < .001f ? 1 : i.scale.x) * (i.flip ? -1.f : 1.f), p.y / (std::fabs(i.scale.y) < .001f ? 1 : i.scale.y)}; }

void Editor::setPath(Item& i, const Chain& c) {
  std::string s; char t[100]; for (size_t k = 0; k < c.at.size(); k++) { snprintf(t, 100, "%s%.4g,%.4g,%.3g,%.3g", k ? ";" : "", double(c.at[k].x), double(c.at[k].y), double(c.way[k].x), double(c.way[k].y)); s += t; } i.set(Cook::PATH, Value(s));
}
/** Lets the curve run evenly through point `k` and the ones beside it. */
static void ease(std::vector<Vec2>& at, std::vector<Vec2>& way, size_t k) { size_t n = at.size(); for (size_t j = k ? k - 1 : 0; j <= k + 1 && j < n; j++) way[j] = (j == 0 ? at[1] - at[0] : j + 1 == n ? at[j] - at[j - 1] : (at[j + 1] - at[j - 1]) * .5f) * (1 / 3.f); }
bool Editor::addPathPoint(Item& i, Vec2 w, float reach) {
  Chain c; if (!chain(i, c) || c.rope || c.at.size() >= Cook::PATH_MOST) return false; size_t best = 0; float d = reach;
  for (size_t k = 1; k < c.line.size(); k++) { Vec2 a = c.line[k - 1], v = c.line[k] - a; float n = v.x * v.x + v.y * v.y, t = n > 0 ? std::clamp(((w - a).x * v.x + (w - a).y * v.y) / n, 0.f, 1.f) : 0; if (float l = (a + v * t - w).length(); l < d) { d = l; best = k; } }
  if (!best) return false; size_t k = (best - 1) / STEPS + 1; c.at.insert(c.at.begin() + int(k), unplace(unsized(i), w)); c.way.insert(c.way.begin() + int(k), Vec2{}); ease(c.at, c.way, k); setPath(i, c); point_ = int(k); return true;
}
bool Editor::dropPathPoint(Item& i, int k) {
  Chain c; if (!chain(i, c) || k < 1 || size_t(k) >= c.at.size() || c.at.size() < 3) return false;
  c.at.erase(c.at.begin() + k); c.way.erase(c.way.begin() + k); ease(c.at, c.way, std::min(size_t(k), c.at.size() - 1)); setPath(i, c); return true;
}
bool Editor::curved(const Item& i) { const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); Chain c; return e && !e->metres() && chain(i, c) && !c.rope; }
void Editor::resize(Item& i, Vec2 by) {
  if (!curved(i)) { i.scale = {i.scale.x * by.x, i.scale.y * by.y}; return; }
  if (by == Vec2{1, 1}) return; Chain c; chain(i, c); for (auto* v : {&c.at, &c.way}) for (auto& p : *v) p = {p.x * by.x, p.y * by.y}; setPath(i, c);
}
void Editor::lengthen(Item& i, float length) { Chain c; if (!chain(i, c) || c.length < .01f) return; float k = std::max(length, .5f) / c.length; for (auto& p : c.at) p = p * k; for (auto& t : c.way) t = t * k; setPath(i, c); }

Vec2 Editor::chainHandle(const Item& i, const Chain& c, int k) const { return k < int(c.at.size()) ? place(c.rope ? i : unsized(i), c.at[size_t(k)]) : c.line[c.line.size() / 2]; }
void Editor::pullChain(Item& i, const Item& before, int k, Vec2 w) {
  Chain c; if (!chain(before, c) || c.tied) return; size_t n = c.at.size(); Vec2 p = unplace(c.rope ? before : unsized(before), w);
  if (c.rope) { if (p.length() < .5f) return; c.at[1] = p; c.way[0] = c.way[1] = p * (1 / 3.f); return setPath(i, c); }
  if (size_t(k) >= n) { Vec2 bend = p - (c.at[0] + c.at[1]) * .5f, side = c.at[1] - c.at[0]; c.way[0] = (side + bend * 4) * (1 / 3.f); c.way[1] = (side - bend * 4) * (1 / 3.f); } // the curve then passes through `p` halfway
  else if (n == 2) { Vec2 a = c.at[1] - c.at[0], b = p - c.at[0]; if (b.length() < .3f) return; for (auto& t : c.way) t = like(t, a, b); c.at[1] = p; }
  else { c.at[size_t(k)] = p; ease(c.at, c.way, size_t(k)); }
  setPath(i, c);
}

void Editor::drawChain(const Item& i, bool sel) {
  Chain c; if (!chain(i, c) || (!c.lums && !c.rope && !sel)) return; float s = ui_.s; uint32_t cyan = sel ? 0xff70e0ff : 0x8070e0ff;
  for (size_t k = 1; k < c.line.size(); k++) gfx_.line(screen(c.line[k - 1], i.z) * s, screen(c.line[k], i.z) * s, 2 * s, cyan);
  float squeeze = c.need > c.length && c.need > 0 ? c.length / c.need : 1; int all = std::min(c.lums * c.groups, 200);
  if (c.lums) for (int n = 0; n < all; n++) { // where each stops
    float left = c.length - float(n - n / c.lums) * c.space * squeeze - float(n / c.lums) * c.gap * squeeze; Vec2 p = c.line[0];
    for (size_t k = 1; k < c.line.size(); k++) { Vec2 d = c.line[k] - c.line[k - 1]; float l = d.length(); if (left <= l || k + 1 == c.line.size()) { p = c.line[k - 1] + d * (l > 0 ? std::clamp(left / l, 0.f, 1.f) : 0.f); break; } left -= l; }
    gfx_.circle(screen(p, i.z) * s, (sel ? 5 : 3.5f) * s, 0xff14233c); gfx_.circle(screen(p, i.z) * s, (sel ? 3.5f : 2.5f) * s, GOLD);
  }
  if (!sel || i.locked || chosen_.size() != 1) return;
  for (int k = 1; k < c.handles(); k++) { Vec2 h = screen(chainHandle(i, c, k), i.z) * s; bool on = hoverPoint_ == 2000 + k || (point_ == k && k < int(c.at.size())); gfx_.circle(h, 9 * s, 0xff14233c); gfx_.circle(h, 7 * s, on ? WHITE : 0xff70e0ff); }
}

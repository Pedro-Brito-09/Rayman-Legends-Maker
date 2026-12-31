#include "sketch.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <map>

__asm__(".section .rdata\n.globl _looksText\n_looksText:\n.incbin \"" LOOKS_FILE "\"\n.byte 0\n.text\n");
extern "C" const char looksText[];

namespace {
struct Look { std::string ref; char kind = '-'; float half = 1, dx = 0, dy = 0, scale = 1; /* metres, for a thing of this scale */ uint32_t fill = 0, edge = 0; };
const std::vector<Look>& looks() {
  static const std::vector<Look> all = [] {
    std::vector<Look> v;
    for (const char* p = looksText; *p;) {
      std::string part[8]; int n = 0; for (; *p && *p != '\n'; p++) if (*p == '\t') { if (n < 7) n++; } else if (*p != '\r') part[n] += *p; if (*p) p++;
      auto colour = [](const std::string& s) { return s.size() == 6 ? uint32_t(strtoul(s.c_str(), nullptr, 16)) | 0xff000000 : 0; };
      v.push_back({part[0], part[1].empty() ? '-' : part[1][0], strtof(part[2].c_str(), nullptr), strtof(part[3].c_str(), nullptr), strtof(part[4].c_str(), nullptr), std::max(.001f, part[5].empty() ? 1.f : std::fabs(strtof(part[5].c_str(), nullptr))), colour(part[6]), colour(part[7])});
    }
    return v;
  }();
  return all;
}
float cross(Vec2 a, Vec2 b, Vec2 c) { return (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y); }
/** Fills a simple polygon by cutting off one corner after another. */
void fill(Gfx& g, std::vector<Vec2> p, uint32_t c) {
  float area = 0; for (size_t i = 0; i < p.size(); i++) { Vec2 a = p[i], b = p[(i + 1) % p.size()]; area += a.x * b.y - b.x * a.y; } if (area < 0) std::reverse(p.begin(), p.end());
  while (p.size() > 2) {
    size_t n = p.size(), cut = n;
    for (size_t i = 0; i < n && cut == n; i++) {
      Vec2 a = p[(i + n - 1) % n], b = p[i], d = p[(i + 1) % n]; if (cross(a, b, d) < 0) continue;
      bool clear = true; for (size_t k = 0; k < n && clear; k++) if (Vec2 q = p[k]; !(q == a) && !(q == b) && !(q == d)) clear = !(cross(a, b, q) >= 0 && cross(b, d, q) >= 0 && cross(d, a, q) >= 0);
      if (clear) cut = i;
    }
    if (cut == n) cut = 0; // crosses itself; cut anyway, so that this ends
    g.triangle(p[(cut + n - 1) % n], p[cut], p[(cut + 1) % n], c); p.erase(p.begin() + long(cut));
  }
}
}

void drawSketch(Gfx& g, Pictures& pictures, const Value& look, uint32_t sky, Rect r) {
  constexpr float STEPS = 96, PI = 3.14159265f; float u = r.w / STEPS; g.fill(r, sky | 0xff000000); bool have = pictures.ready(g);
  size_t count = std::min<size_t>(look.size(), 40);
  for (size_t k = 0; k < count; k++) {
    const Value& p = look[k]; int line = p[0].i(), kind = p[1].i(); if (line < 0 || size_t(line) > looks().size()) continue; // from a newer server
    static const Look unknown{"", 'g', 1, 0, 0, 1, 0xff4a4a42, 0xff6e6e60}; const Look& l = line ? looks()[size_t(line - 1)] : unknown;
    if (kind) {
      std::vector<Vec2> v; for (size_t i = 2; i + 1 < p.size() && v.size() < 32; i += 2) v.push_back({r.x + std::clamp(p[i].f(), -64.f, 192.f) * u, r.y + std::clamp(p[i + 1].f(), -64.f, 192.f) * u}); size_t n = v.size(); if (n < 2) continue;
      if (kind == 1 && l.fill) fill(g, v, l.fill);
      float wide = std::max(1.f, 1.6f * u); // the edge, but not along the border of the picture
      auto border = [&](Vec2 a, Vec2 b) { auto same = [](float x, float y, float at) { return std::fabs(x - at) < .1f && std::fabs(y - at) < .1f; }; return same(a.x, b.x, r.x) || same(a.x, b.x, r.x + r.w) || same(a.y, b.y, r.y) || same(a.y, b.y, r.y + r.h); };
      for (size_t i = 0; i + (kind == 1 ? 0 : 1) < n; i++) if (Vec2 a = v[i], b = v[(i + 1) % n]; !border(a, b)) g.line(a, b, wide, l.edge);
    } else {
      if (l.kind != 'o') continue; int turn = p[2].i(); bool flip = turn & 1; float angle = -float(turn >> 1) * PI / 8, size = std::pow(2.f, std::clamp(p[3].f(), -16.f, 16.f) / 4) * 4 * u; // pixels per metre, at the thing's own size
      Vec2 mid = Vec2{(flip ? -l.dx : l.dx) * size, -l.dy * size}.turned(angle), at{r.x + p[4].f() * u + mid.x, r.y + p[5].f() * u + mid.y}; float half = l.half * size; Rect cell;
      if (have) { if (pictures.cut() && pictures.find(l.ref, cell)) g.image(pictures.cut(), {at.x - half, at.y - half, half * 2, half * 2}, cell.inset(1), WHITE, angle, flip); } else g.circle(at, std::max(1.5f, half * .5f), 0xb0fff0c0);
    }
  }
}

void sketchItems(Gfx& g, Pictures& pictures, const std::vector<Item>& items, Rect r) {
  if (items.empty()) return; bool have = pictures.ready(g) && pictures.cut(); static const Look unknown{"", 'g', 1, 0, 0, 1, 0xff4a4a42, 0xff6e6e60};
  static const std::map<std::string, const Look*> known = [] { std::map<std::string, const Look*> m; for (auto& l : looks()) m[l.ref] = &l; return m; }();
  auto look = [&](const Item& i) -> const Look& { auto n = known.find(i.ref); return n == known.end() ? unknown : *n->second; };
  Vec2 lo{1e9f, 1e9f}, hi{-1e9f, -1e9f}; auto take = [&](Vec2 p, float d) { lo = {std::min(lo.x, p.x - d), std::min(lo.y, p.y - d)}; hi = {std::max(hi.x, p.x + d), std::max(hi.y, p.y + d)}; };
  for (auto& i : items) if (i.ground) for (auto& p : i.points) take(p.at, .3f); else take(i.pos, std::min(2.5f, look(i).half * std::fabs(i.scale.y) / look(i).scale));
  float u = std::min(r.w * .92f / (hi.x - lo.x), std::min(r.h * .92f / (hi.y - lo.y), r.h / 5)); Vec2 m = (lo + hi) * .5f; auto at = [&](Vec2 p) { return Vec2{r.x + r.w / 2 + (p.x - m.x) * u, r.y + r.h / 2 - (p.y - m.y) * u}; };
  for (bool ground : {true, false}) for (auto& i : items) if (i.ground == ground) {
    const Look& l = look(i);
    if (ground) {
      std::vector<Vec2> v; for (auto& p : i.points) v.push_back(at(p.at)); size_t n = v.size(); if (i.closed && l.fill) fill(g, v, l.fill);
      for (size_t k = 0; k + (i.closed ? 0 : 1) < n; k++) g.line(v[k], v[(k + 1) % n], std::max(1.f, .25f * u), l.edge ? l.edge : 0xc0fff0c0);
    } else {
      Rect cell; float size = std::fabs(i.scale.y) / l.scale * u; Vec2 mid = Vec2{(i.flip ? -l.dx : l.dx) * size, -l.dy * size}.turned(-i.angle), c = at(i.pos) + mid; float half = l.half * size;
      if (have && pictures.find(i.ref, cell) && l.kind == 'o') g.image(pictures.cut(), {c.x - half, c.y - half, half * 2, half * 2}, cell.inset(1), WHITE, -i.angle, i.flip); else g.circle(at(i.pos), std::max(2.f, .45f * u), 0xb0fff0c0);
    }
    Vec2 mid = i.centre(); if (i.motion.whole && i.group) { Vec2 p{1e9f, 1e9f}, q{-1e9f, -1e9f}; auto in = [&](Vec2 v) { p = {std::min(p.x, v.x), std::min(p.y, v.y)}; q = {std::max(q.x, v.x), std::max(q.y, v.y)}; }; for (auto& o : items) if (o.group == i.group) { if (o.points.empty()) in(o.pos); for (auto& v : o.points) in(v.at); } mid = (p + q) * .5f; }
    if (i.motion.kind == Motion::Steps) { Vec2 a = at(mid); int n = 0; for (auto& l : i.motion.round()) { if (n++ >= int(i.motion.steps.size())) break; Vec2 b = at(mid + l.b.at); if (l.s.kind != Stride::Jump) g.line(a, b, std::max(1.f, .18f * u), 0xb070e0ff); g.circle(b, std::max(1.5f, .3f * u), 0xff70e0ff); a = b; } }
    if (i.motion.kind == Motion::Line) { Vec2 a = at(mid), b = at(mid + i.motion.to); g.line(a, b, std::max(1.f, .18f * u), 0xb070e0ff); g.circle(b, std::max(1.5f, .35f * u), 0xff70e0ff); }
  }
}
int sketchHit(const Pictures& pictures, const Item& i, Vec2 pos, Vec2 w, float reach, Vec2 middle, float off) {
  static const std::map<std::string, const Look*> known = [] { std::map<std::string, const Look*> m; for (auto& l : looks()) m[l.ref] = &l; return m; }();
  auto n = known.find(i.ref); Rect cell; if (i.ground || n == known.end() || n->second->kind != 'o' || !pictures.cut() || !pictures.find(i.ref, cell)) return -1; const Look& l = *n->second;
  const Vec2 k{std::fabs(i.scale.x) / l.scale, std::fabs(i.scale.y) / l.scale}; if (k.x < .001f || k.y < .001f || l.half <= 0) return -1;
  if ((pos + Vec2{l.dx * k.x * (i.flip ? -1.f : 1.f), l.dy * k.y}.turned(i.angle) - middle).length() > off) return -1;
  Vec2 q = (w - pos).turned(-i.angle); q = {q.x / k.x * (i.flip ? -1.f : 1.f) - l.dx, q.y / k.y - l.dy}; const float side = 2 * l.half;
  return pictures.shows(cell, {.5f + q.x / side, .5f - q.y / side}, reach / std::min(k.x, k.y) / side);
}

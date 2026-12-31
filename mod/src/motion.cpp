// Where a thing that moves by itself is at a given moment. Cook::mover writes the same into the level.
#include "level.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float TURN = 6.2831853f;
}

float Motion::eased(float t, float in, float out) {
  const float top = 1 / (1 - (in + out) / 2); t = std::clamp(t, 0.f, 1.f);
  return t < in ? top * t * t / (2 * in) : t > 1 - out ? 1 - top * (1 - t) * (1 - t) / (2 * out) : top * (t - in / 2);
}

Vec2 Motion::end(const Stride& s, Vec2 from) { return s.kind == Stride::Move || s.kind == Stride::Jump ? s.to : s.kind == Stride::Circle ? s.to + (from - s.to).turned(s.turn * TURN / 360) : from; }

int Motion::shakes(const Stride& s) { return 2 * std::clamp(int(std::round(std::fabs(s.turn) * s.seconds / 2)), 1, 20000); }

std::vector<Motion::Leg> Motion::round() const {
  std::vector<Leg> all; Pose at;
  auto add = [&](const Stride& s) { Leg l{s, at, at}; l.b.at = end(s, at.at); if (s.kind == Stride::Move) l.b.turn += s.turn, l.b.size = s.size; if (s.placed()) l.b.shape = s.shape; at = l.b; all.push_back(l); };
  if (kind == Line) { const float e = std::min(1.2f / std::max(.01f, seconds), .5f); add({Stride::Move, to, seconds, 0, 1, e, e}); if (!waits) add({Stride::Move, {}, seconds, 0, 1, e, e}); }
  else if (kind == Circle) add({Stride::Circle, to, seconds, 360});
  else if (kind == Spin) add({Stride::Move, {}, seconds, 360, 1, 0, 0});
  else if (kind == Steps) {
    for (auto& s : steps) add(s);
    if (after == Back) {
      size_t first = 0, last = all.size(); while (first < last && all[first].s.kind == Stride::Wait) first++; while (last > first && (all[last - 1].s.kind == Stride::Wait || all[last - 1].s.kind == Stride::Signal || all[last - 1].s.kind == Stride::Effect)) last--; // a rest at either end is taken once
      for (size_t k = last; k-- > first;) { const Leg l = all[k]; if (l.s.kind == Stride::Signal || l.s.kind == Stride::Effect) continue; Leg r{l.s, l.b, l.a}; std::swap(r.s.in, r.s.out); r.s.turn = -r.s.turn; if (l.s.kind == Stride::Move || l.s.kind == Stride::Jump) r.s.to = l.a.at, r.s.size = l.a.size; if (l.s.placed()) r.s.shape = l.a.shape; all.push_back(r); }
    } else if (after == Again && !all.empty() && (at.at.length() > .001f || std::fabs(std::remainder(at.turn, 360.f)) > .01f || std::fabs(at.size - 1) > .001f || !at.shape.empty())) all.push_back({{Stride::Jump, {}, 0}, at, {}});
    float t = 0; for (auto& l : all) t += l.time(); if (t < .1f) all.push_back({{Stride::Wait, {}, .1f}, all.empty() ? Pose{} : all.back().b, all.empty() ? Pose{} : all.back().b}); // a round that takes no time never ends
  }
  return all;
}

float Motion::length() const { float t = 0; for (auto& l : round()) t += l.time(); return t; }

Motion::Pose Motion::pose(float t, bool bare) const {
  const auto all = round(); float whole = 0; for (auto& l : all) whole += l.time(); if (all.empty() || whole <= 0) return {};
  if (!waits && !bare) t += offset * whole; t = !loops() ? std::min(t, whole) : std::fmod(std::max(0.f, t), whole);
  for (auto& l : all) {
    const float d = l.time(); if (t >= d) { t -= d; if (&l == &all.back()) return l.b; continue; } const float k = t / d;
    if (l.s.kind == Stride::Wait) return l.a; if (l.s.kind == Stride::Shake) { Pose p = l.a; p.at = p.at + l.s.to * std::sin(TURN * k * float(shakes(l.s))); return p; } const float e = eased(k, l.s.in / 2, l.s.out / 2); Pose p{l.a.at + (l.b.at - l.a.at) * e, l.a.turn + (l.b.turn - l.a.turn) * e, l.a.size + (l.b.size - l.a.size) * e, l.a.shape};
    if (l.a.shape != l.b.shape) { p.shape.resize(std::max(l.a.shape.size(), l.b.shape.size())); for (size_t n = 0; n < p.shape.size(); n++) { const Vec2 a = n < l.a.shape.size() ? l.a.shape[n] : Vec2{}, b = n < l.b.shape.size() ? l.b.shape[n] : Vec2{}; p.shape[n] = a + (b - a) * e; } }
    if (l.s.kind == Stride::Circle) p.at = l.s.to + (l.a.at - l.s.to).turned(l.s.turn * TURN / 360 * e); return p;
  }
  return all.back().b;
}

/** The same movement written as steps, to go on from. */
void Motion::unfold() {
  if (kind == Steps) return; const bool line = kind == Line; steps.clear(); after = line ? waits ? Stay : Back : Again;
  if (kind == None) { steps.push_back({Stride::Move, {8, 0}, 3}); after = Back; } else { steps = {round()[0].s}; }
  kind = Steps;
}

std::vector<Motion::Spot> Motion::spots(const std::vector<GroundPoint>& of, const std::vector<Vec2>& at, bool closed) {
  std::vector<Spot> all; const size_t n = of.size(); if (n < 2) return all;
  for (Vec2 p : at) { Spot best{0, 0, 0}; float least = 1e30f;
    for (size_t k = 0; k + (closed ? 0 : 1) < n; k++) { const size_t e = (k + 1) % n; const Vec2 d = of[e].at - of[k].at, q = p - of[k].at; const float l = d.x * d.x + d.y * d.y, t = l > 0 ? std::clamp((q.x * d.x + q.y * d.y) / l, 0.f, 1.f) : 0, off = (q - d * t).length(); if (off < least - 1e-4f) least = off, best = {k, e, t}; }
    all.push_back(best); }
  return all;
}
void Motion::follow(const Motion& was, int k) {
  if (was.steps.size() != steps.size() || k < 0 || k >= int(steps.size())) return; const Stride &old = was.steps[size_t(k)], now = steps[size_t(k)];
  for (size_t n = size_t(k) + 1; n < steps.size(); n++) if (was.steps[n].placed()) { if (was.steps[n].shape != old.shape) break; steps[n].shape = now.shape; }
  if (old.kind == Stride::Move) for (size_t n = size_t(k) + 1; n < steps.size(); n++) if (was.steps[n].kind == Stride::Move) { if (was.steps[n].size != old.size) break; steps[n].size = now.size; }
}
void Motion::refit(const std::vector<GroundPoint>& was, const std::vector<GroundPoint>& now, bool closed) {
  if (!shapes()) return; std::vector<Vec2> at; for (auto& p : now) at.push_back(p.at); const auto all = spots(was, at, closed);
  for (auto& s : steps) if (!s.shape.empty()) { auto old = std::move(s.shape); old.resize(std::max<size_t>(was.size(), 1)); s.shape.clear(); for (auto& f : all) s.shape.push_back(f.on(old)); if (std::all_of(s.shape.begin(), s.shape.end(), [](Vec2 v) { return v == Vec2{}; })) s.shape.clear(); }
}

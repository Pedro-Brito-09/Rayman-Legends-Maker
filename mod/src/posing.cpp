// The usual handles for a step of an Advanced movement: while its timeline is open, the chosen thing stands where the chosen step ends, and what is done to it there changes that step.
#include "editor.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float PI = 3.14159265f;
float even(float v, float by) { return std::round(v / by) * by; }
/** From how the ground is drawn to where a point is at `p`, and back. */
Vec2 out(Vec2 v, Vec2 c, const Motion::Pose& p) { return c + p.at + ((v - c) * p.size).turned(p.turn * PI / 180); }
Vec2 back(Vec2 v, Vec2 c, const Motion::Pose& p) { return c + (v - c - p.at).turned(-p.turn * PI / 180) * (1 / std::max(.001f, p.size)); }
Vec2 over(Vec2 a, Vec2 b) { const float n = b.x * b.x + b.y * b.y; return Vec2{a.x * b.x + a.y * b.y, a.y * b.x - a.x * b.y} * (1 / n); }
Vec2 times(Vec2 a, Vec2 b) { return {a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x}; }
}

Item Editor::standing(const Item& i, const Motion::Pose& p, Vec2 c, bool own) {
  Item o = i; if (i.ground) { for (size_t k = 0; k < o.points.size(); k++) o.points[k].at = out(o.points[k].at + (own && k < p.shape.size() ? p.shape[k] : Vec2{}), c, p); return o; }
  o.pos = out(i.pos, c, p); o.angle += p.turn * PI / 180; o.scale = o.scale * p.size; return o;
}

/** The step that decides where the thing is at the end of the chosen one, or -1. */
int Editor::poseStep() const {
  if (!timed() || reel_.start || reel_.going || reel_.of != rider()->id) return -1; const auto& all = rider()->motion.steps; int k = std::min(stride_, int(all.size()) - 1);
  for (; k >= 0; k--) if (all[size_t(k)].placed()) break;
  return k;
}
float Editor::stepEnd(const Item& i, int k) const {
  const auto all = i.motion.round(); float t = 0; for (int n = 0; n <= k && n < int(all.size()); n++) t += all[size_t(n)].time(); const bool jumps = k + 1 < int(all.size()) && all[size_t(k) + 1].time() <= 0;
  return std::max(0.f, jumps || (i.motion.loops() && t >= i.motion.length() - .001f) ? t - .001f : t);
}
/** Chooses a step, or with -1 the thing itself, at its start. */
void Editor::pickStep(int k) {
  const Item* i = level_.find(reel_.of); if (!i || i->motion.steps.empty()) return; reel_.start = k < 0; reel_.going = false; stride_ = std::clamp(k, 0, int(i->motion.steps.size()) - 1); strideOf_ = i->id; reel_.at = k < 0 ? 0 : stepEnd(*i, stride_); posing_ = k >= 0;
}

bool Editor::poseIn() {
  if (drag_ == Drag::None) { posing_ = !ui_.in.alt; if (const Item* i = rider()) poseWas_ = i->motion; } const int k = poseStep(); if (!posing_ || k < 0) return false; Item* i = rider(); poseOf_ = k; poseDrag_ = drag_; standAt_ = level_.pivot(*i); const auto pose = i->motion.round()[size_t(k)].b; stands_.clear(); for (int id : level_.crew(*i)) if (Item* o = level_.find(id); o && id != i->id) stands_.push_back(*o), *o = standing(*o, pose, standAt_, false);
  stand_ = *i; *i = posed_ = standing(*i, pose, standAt_); return true;
}
void Editor::poseOut(bool keys) {
  const Item was = std::move(*stand_); stand_.reset(); for (auto& o : stands_) if (Item* k = level_.find(o.id)) { const float z = k->z; *k = o; k->z = z; } stands_.clear(); Item* i = level_.find(was.id); if (!i) return; const Item now = *i; i->pos = was.pos; i->angle = was.angle; i->scale = was.scale; i->points = was.points; if (poseDrag_ != Drag::Path) i->motion = was.motion;
  if (now.pos == posed_.pos && now.angle == posed_.angle && now.scale == posed_.scale && now.points == posed_.points) { if (poseDrag_ == Drag::Path) reel_.at = stepEnd(*i, stride_); return; }
  Motion& m = i->motion; if (poseOf_ >= int(m.steps.size())) return; Stride& s = m.steps[size_t(poseOf_)]; const auto leg = m.round()[size_t(poseOf_)]; const auto& p = leg.b; const Vec2 c = standAt_; const bool all_ = was.motion.whole; Vec2 by{}; float turn = 0, size = 1; bool shape = false;
  auto follow = [&] { m.follow(poseWas_, poseOf_); };
  auto drop = [&] { if (std::all_of(s.shape.begin(), s.shape.end(), [](Vec2 v) { return v == Vec2{}; })) s.shape.clear(); };
  if (!was.ground) {
    by = now.pos - posed_.pos; turn = std::remainder(now.angle - posed_.angle, 2 * PI); auto part = [](float a, float b) { return std::fabs(b) < .0001f ? 1.f : std::fabs(a / b); }; const float x = part(now.scale.x, posed_.scale.x), y = part(now.scale.y, posed_.scale.y); size = std::fabs(x - 1) > std::fabs(y - 1) ? x : y; if (all_) by = now.pos + times(c + p.at - posed_.pos, Vec2{size, 0}.turned(turn)) - c - p.at;
  } else if (now.points.size() != posed_.points.size()) { // a new point: the ground itself gets it, on the same edge
    std::vector<Vec2> at, base, bent; for (auto& q : was.points) base.push_back(q.at); for (auto& q : now.points) at.push_back(q.at); auto on = Motion::spots(posed_.points, at, was.closed); std::vector<GroundPoint> fresh = now.points; for (size_t k = 0; k < at.size(); k++) fresh[k].at = on[k].on(base), bent.push_back(back(at[k], c, p) - fresh[k].at);
    for (auto& t : m.steps) if (!t.shape.empty()) { auto old = std::move(t.shape); t.shape.clear(); for (auto& f : on) t.shape.push_back(f.on(old)); }
    i->points = fresh; for (Vec2& v : bent) v = {even(v.x, .0001f), even(v.y, .0001f)}; s.shape = bent; drop(); follow(); return;
  } else {
    Vec2 a{}, b{}; const float n = float(now.points.size()); for (size_t k = 0; k < now.points.size(); k++) a = a + posed_.points[k].at * (1 / n), b = b + now.points[k].at * (1 / n);
    Vec2 sum{}; float all = 0, off = 0; for (size_t k = 0; k < now.points.size(); k++) { const Vec2 u = posed_.points[k].at - a, v = now.points[k].at - b; sum = sum + Vec2{u.x * v.x + u.y * v.y, u.x * v.y - u.y * v.x}; all += u.x * u.x + u.y * u.y; }
    Vec2 k = all > 0 ? sum * (1 / all) : Vec2{1, 0}; if ((k - Vec2{1, 0}).length() < .0001f) k = {1, 0}; for (size_t q = 0; q < now.points.size(); q++) off = std::max(off, (times(posed_.points[q].at - a, k) + b - now.points[q].at).length());
    shape = !all_ && (poseDrag_ == Drag::Point || (keys && point_ >= 0) || off > .003f || (s.kind != Stride::Move && k != Vec2{1, 0})); // no mere moving, turning or resizing: the points go their own ways
    if (!shape) { by = b + times(c + p.at - a, k) - c - p.at; turn = std::atan2(k.y, k.x); size = k.length(); }
  }
  if (s.kind == Stride::Circle && !shape && (turn != 0 || std::fabs(size - 1) > .0001f)) say("A Circle keeps its angle and size. Use a Move step for that");
  if (s.kind == Stride::Jump && !shape && (turn != 0 || std::fabs(size - 1) > .0001f)) say("A Jump only changes the place. Use a short Move step to turn or resize");
  if (shape) { s.shape.clear(); for (size_t k = 0; k < now.points.size(); k++) { const Vec2 v = back(now.points[k].at, c, p) - was.points[k].at; s.shape.push_back({even(v.x, .0001f), even(v.y, .0001f)}); } drop(); }
  else {
    if (s.kind == Stride::Circle && std::fabs(std::remainder(s.turn, 360.f)) < 6) { // it ends where it began, so what goes along is all from the step before on
      int n = poseOf_; while (--n >= 0 && !(m.steps[size_t(n)].placed() && !(m.steps[size_t(n)].kind == Stride::Circle && std::fabs(std::remainder(m.steps[size_t(n)].turn, 360.f)) < 6))) {} if (n < 0) { for (int id : level_.crew(*i)) if (Item* o = level_.find(id)) o->shift(by); return; }
      if (Stride& q = m.steps[size_t(n)]; q.kind != Stride::Circle) q.to = q.to + by; else return;
    } else if (s.kind == Stride::Circle) by = over(by, Vec2{1, 0} - Vec2{1, 0}.turned(s.turn * PI / 180)); // its middle goes so that its end is there
    s.to = {even(s.to.x + by.x, .0001f), even(s.to.y + by.y, .0001f)}; if (s.kind == Stride::Move) s.turn = even(s.turn + turn * 180 / PI, .001f), s.size = std::clamp(even(s.size * size, .0001f), .05f, 20.f);
  }
  follow();
  reel_.at = stepEnd(*i, stride_);
}
void Editor::mouse() { const bool in = poseIn(); handle(); if (in) poseOut(); }
void Editor::overlay() { const auto was = posing_; const bool in = poseIn(); marks(); if (in) { if (const Item* i = level_.find(stand_->id)) *level_.find(i->id) = *stand_; stand_.reset(); for (auto& o : stands_) if (Item* k = level_.find(o.id)) *k = o; stands_.clear(); } posing_ = was; }

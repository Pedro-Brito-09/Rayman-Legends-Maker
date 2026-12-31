// The timeline of an Advanced movement, along the bottom of the editor: its steps as blocks as wide as they take time, with their easing, and a playhead that shows the thing at any moment.
#include "editor.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float PI = 3.14159265f, HIGH = 128; constexpr uint32_t BED = 0xff1a2c4a, HEAD = 0xffff5a3c;
constexpr const char* NAMES[] = {"Move", "Circle", "Wait", "Jump", "Set off", "Shake", "Effect"};
constexpr const char* TIPS[] = {"Goes to another place, and can turn and change its size on the way", "Goes round a point, all the way or a part of it", "Stays where it is for a while", "Is at another place at once", "Sets off what this object is linked to, like a trigger does", "Shakes left and right or up and down, very fast", "A sound, or dust, fire, confetti and more"};
constexpr uint32_t COLOURS[] = {0xff2f78c8, 0xff7a52c0, 0xff56657c, 0xffe08a28, 0xffe05ab0, 0xffc04038, 0xff3a9a5a};
bool quick(const Stride& s) { return s.quick(); }
bool eases(const Stride& s) { return s.kind == Stride::Move || s.kind == Stride::Circle; }
}

bool Editor::timed() const {
  if (page_ != Page::None || ghost_ || !stamp_.empty() || restyle_) return false; const Item* i = rider(); return i && !i->locked && !level_.rests(*i) && i->motion.kind == Motion::Steps && !i->motion.steps.empty();
}
float Editor::timelineHeight() const { return timed() ? HIGH + 4 + (ui_.w() < 1310 ? 28 : 0) : 0; }

void Editor::addStep(Item& i, int kind) {
  auto& all = i.motion.steps; if (all.size() >= Motion::MOST) return; Vec2 at, before; float big = 1; int n = 0; std::vector<Vec2> shape; if (reel_.start) stride_ = -1;
  for (auto& s : all) { if (n++ > stride_) break; before = at; at = Motion::end(s, at); if (s.kind == Stride::Move) big = s.size; if (s.placed()) shape = s.shape; }
  Vec2 by = at - before; by = by.length() > .3f ? by * (3 / by.length()) : Vec2{3, 0}; by = {std::round(by.x * 10) / 10, std::round(by.y * 10) / 10}; // on in the same direction
  Stride s; s.kind = kind; s.size = big; s.seconds = kind == Stride::Wait || kind == Stride::Shake ? 1.f : quick(s) ? 0.f : 2.f; if (kind == Stride::Move || kind == Stride::Jump) s.to = at + by; if (kind == Stride::Circle) s.to = at + by * (2 / 3.f), s.turn = 180; if (kind == Stride::Shake) s.to = {.1f, 0}, s.turn = 12; if (kind == Stride::Effect) s.size = 1, s.in = s.out = 0;
  stride_ = std::min(stride_ + 1, int(all.size())); if (s.placed()) s.shape = shape; all.insert(all.begin() + stride_, s); pickStep(stride_); ui_.noise(Sound::Place);
}
void Editor::copyStep(Item& i) { auto& all = i.motion.steps; if (all.size() >= Motion::MOST || stride_ >= int(all.size())) return; all.insert(all.begin() + stride_ + 1, Stride(all[size_t(stride_)])); pickStep(stride_ + 1); ui_.noise(Sound::Place); }
void Editor::dropStep(Item& i) {
  auto& all = i.motion.steps; if (all.size() < 2) return say("A movement needs a step. Choose Still to stop it", true); if (stride_ >= int(all.size())) return; all.erase(all.begin() + stride_); pickStep(std::max(0, stride_ - 1)); ui_.noise(Sound::Tick, .8f);
}
/** Cuts the step under the playhead in two, or the chosen one in the middle. */
void Editor::splitStep(Item& i) {
  auto& all = i.motion.steps; if (all.size() >= Motion::MOST) return; const auto legs = i.motion.round(); float t = 0, t0 = 0, part = .5f; int at = stride_; for (int k = 0; k < stride_ && k < int(legs.size()); k++) t0 += legs[size_t(k)].time();
  for (size_t k = 0; k < all.size() && k < legs.size(); k++) { const float d = legs[k].time(); if (reel_.at > t + .02f && reel_.at < t + d - .02f) { at = int(k), part = (reel_.at - t) / d, t0 = t; } t += d; }
  if (at >= int(all.size()) || quick(all[size_t(at)])) return say("Put the red line on the step to split", true);
  Stride a = all[size_t(at)], b = a; const auto& leg = legs[size_t(at)]; const float done = Motion::eased(part, a.in / 2, a.out / 2); a.seconds = leg.s.seconds * part; b.seconds = leg.s.seconds - a.seconds;
  if (a.kind == Stride::Move) a.to = leg.a.at + (leg.b.at - leg.a.at) * done, a.size = leg.a.size + (leg.b.size - leg.a.size) * done; if (a.placed()) a.shape = i.motion.pose(t0 + leg.s.seconds * part, true).shape; if (a.placed()) { a.turn = leg.s.turn * done; b.turn = leg.s.turn - a.turn; a.in = std::min(1.f, a.in / part); a.out = 0; b.in = 0; b.out = std::min(1.f, b.out / (1 - part)); }
  all[size_t(at)] = a; all.insert(all.begin() + at + 1, b); pickStep(at); ui_.noise(Sound::Tick);
}

/** The level with the chosen thing, and what is attached to it, where the playhead has it. */
bool Editor::previewed(Level& out) const {
  if (!timed() || (!reel_.going && reel_.at <= 0)) return false; const Item* own = rider(); Motion::Pose p = own->motion.pose(reel_.at, true); if (const int k = poseStep(); k >= 0 && std::fabs(reel_.at - stepEnd(*own, stride_)) < .0001f) p = own->motion.round()[size_t(k)].b; /* a Jump is over before its time can be shown */ const Vec2 c = pivotOf(*own); const float turn = p.turn * PI / 180; const auto crew = level_.crew(*own); auto grows = [&](int id) { return p.size != 1 && std::find(crew.begin(), crew.end(), id) != crew.end(); };
  out = level_; for (int id : level_.family(crew)) if (Item* i = out.find(id)) { auto way = [&](Vec2 v) { return c + p.at + ((v - c) * p.size).turned(turn); }; if (i->ground) for (size_t k = 0; k < i->points.size(); k++) { auto& q = i->points[k]; q.at = way(q.at + (id == own->id && k < p.shape.size() ? p.shape[k] : Vec2{})); } else { i->pos = way(i->pos); i->angle += turn; if (grows(id)) i->scale = i->scale * p.size; } }
  return true;
}

void Editor::timeline() {
  if (!timed()) { reel_ = {}; return; } Item& i = *rider(); Motion& m = i.motion; if (reel_.of != i.id || strideOf_ != i.id) { reel_ = {}; reel_.of = strideOf_ = i.id; stride_ = 0; }
  const Input& in = ui_.in; const float s = ui_.s, L = 250, W = ui_.w() - 268 - L, more = timelineHeight() - HIGH - 4, top = 686 - HIGH - more; ui_.panel({L, top, W, HIGH + more}); ui_.tipAbove(top); /* a narrow screen has its buttons in two rows */
  const Rect whole{L, top, W, HIGH + more}; if (in.pressed) reel_.mine = ui_.hover(whole) || (reel_.mine && ui_.overPanel()); stride_ = std::clamp(stride_, 0, int(m.steps.size()) - 1);
  // Buttons.
  const float x0 = L + 14, wide = W - 28; float x = x0, y = top + 10; const float fit = more > 0 ? 1.f : std::min(1.f, wide / 836);
  const float length = m.length(); Rect r{x, y, 34 * fit, 24}; bool play = ui_.button("tl-play", r, "", reel_.going); { const float mx = (r.x + r.w / 2) * s, my = (r.y + 12) * s; if (reel_.going) { gfx_.fill({mx - 5 * s, my - 6 * s, 4 * s, 12 * s}, WHITE); gfx_.fill({mx + 1 * s, my - 6 * s, 4 * s, 12 * s}, WHITE); } else gfx_.triangle({mx - 4 * s, my - 7 * s}, {mx + 7 * s, my}, {mx - 4 * s, my + 7 * s}, WHITE); }
  if (ui_.hover(r)) ui_.tip(reel_.going ? "Stop (Space)" : "Shows the movement here (Space)"); if (play) playReel(); x += 40 * fit;
  char t[120]; snprintf(t, sizeof t, "%.2f / %.4g s", double(reel_.at), double(length)); ui_.labelFit(t, x, y + 12, 86 * fit, 13, INK); x += 90 * fit; if (more > 0) x = x0, y += 28;
  for (int k = 0; k < 7; k++) { const float w = (k == 4 ? 66.f : 60.f) * fit; if (ui_.button(std::string("tl+") + NAMES[k], {x, y, w - 4, 24}, std::string("+ ") + NAMES[k], false, m.steps.size() < Motion::MOST)) addStep(i, k); if (ui_.hover({x, y, w - 4, 24})) ui_.tip(std::string("Adds a step after the chosen one. ") + TIPS[k]); x += w; }
  { const float w = 216 * fit; y = top + 10; float yy = y; if (int k = choose("sta", x0 + wide - w, yy, w, {"Go back", "Start over", "Stay"}, m.after); k >= 0) m.after = k; if (ui_.hover({x0 + wide - w, y, w, 24})) ui_.tip("After the last step. Go back: the same way back, then again. Start over: is at its start at once, then again. Stay: does it once"); }

  // The clock of the picture.
  if (reel_.going) { reel_.at += ui_.dt; if (reel_.at >= length) { if (m.loops()) reel_.at = std::fmod(reel_.at, length); else reel_.at = length, reel_.going = false; } }
  reel_.at = std::clamp(reel_.at, 0.f, length);
  const float want = std::max(.5f, length * 1.03f); using Grab = Reel::Grab; const bool busy = reel_.grab != Grab::None;
  if (reel_.span <= 0) reel_.span = want; if (reel_.fit && !busy) { reel_.span += (want - reel_.span) * std::min(1.f, ui_.dt * 14); reel_.from *= 1 - std::min(1.f, ui_.dt * 14); }
  const Rect all_{x0, top + 40 + more, wide, 78}, bed{x0 + 54, all_.y, wide - 54, 78}; { const Rect b{x0, top + 76 + more, 50, 38}; if (ui_.button("tl-start", b, "Start", reel_.start)) pickStep(-1); if (ui_.hover(b)) ui_.tip("The object itself, where it stands before it moves. Everything else is counted from here"); }; const bool over = ui_.hover(bed);
  if (over && in.wheel != 0 && !busy) { const float under = reel_.from + (in.x - bed.x) / bed.w * reel_.span; reel_.span = std::clamp(reel_.span * std::pow(.8f, in.wheel), .25f, want); reel_.fit = reel_.span >= want * .995f; reel_.from = reel_.fit ? 0 : under - (in.x - bed.x) / bed.w * reel_.span; }
  if (!reel_.fit && !busy) { if (reel_.going && (reel_.at < reel_.from || reel_.at > reel_.from + reel_.span * .9f)) reel_.from = reel_.at - reel_.span * .1f; reel_.from = std::clamp(reel_.from, 0.f, std::max(0.f, want - reel_.span)); }
  const float per = bed.w / reel_.span; auto tx = [&](float at) { return bed.x + (at - reel_.from) * per; }; const float line = top + 60 + more, track = top + 76 + more, high = 38; // the row of the quick steps, and the one of the others

  // Where all of it lies.
  struct Bit { int k; float a, b; bool quick, back; Motion::Leg leg; }; std::vector<Bit> bits; { float at = 0; int n = 0, row = 0; const int own = int(m.steps.size()); for (auto& l : m.round()) { const bool q = quick(l.s); const float a = at, b = at + l.time(); if (!q) row = 0; bits.push_back({n, q ? tx(a) + float(row) * 17 : tx(a), q ? tx(a) + float(row) * 17 : tx(b), q, n >= own, l}); if (q) row++; at = b; n++; } }
  auto bend = [&](const Bit& b, float k) { return track + high - 5 - (high - 17) * Motion::eased(k, b.leg.s.in / 2, b.leg.s.out / 2); };
  auto knob = [&](const Bit& b, bool first) { const float k = first ? b.leg.s.in / 2 : 1 - b.leg.s.out / 2; return Vec2{b.a + (b.b - b.a) * k, bend(b, k)}; };
  // What the mouse is on.
  int hot = -1; auto what = Grab::None;
  if (over && !busy) {
    float best = 8; auto take = [&](float d, int k, Grab g) { if (d < best) best = d, hot = k, what = g; };
    for (auto& b : bits) if (!b.back && !b.quick && eases(b.leg.s) && b.b - b.a > 34 && (b.k == stride_ || (in.x >= b.a && in.x <= b.b))) for (bool first : {true, false}) take((knob(b, first) - Vec2{in.x, in.y}).length() + (first == (in.x < (b.a + b.b) / 2) ? 0 : .01f), b.k, first ? Grab::In : Grab::Out);
    if (hot < 0) for (auto& b : bits) if (b.quick && !b.back) take(std::fabs(in.x - b.a) + std::max(0.f, std::fabs(in.y - (line + 7)) - 6), b.k, Grab::Order);
    if (hot < 0 && in.y > track) { best = 6; for (auto& b : bits) if (!b.back && !b.quick) take(std::fabs(in.x - b.b), b.k, Grab::Edge); if (hot < 0) for (auto& b : bits) if (!b.back && !b.quick && in.x >= b.a && in.x < b.b) hot = b.k, what = Grab::Order; }
    if (in.pressed) { reel_.moved = false; reel_.x = in.x; if (hot >= 0) { pickStep(hot); reel_.grab = what; reel_.was = m.steps[size_t(hot)].seconds; ui_.noise(Sound::Tick, 1.1f); } else { reel_.grab = Grab::Head; reel_.going = false; } }
    else if (in.rpressed || in.mpressed) { reel_.grab = Grab::Slide; reel_.x = in.x; }
  }
  if (reel_.grab != Grab::None) {
    reel_.moved |= std::fabs(in.x - reel_.x) > 4; Stride& st = m.steps[size_t(stride_)]; const Bit* own = nullptr; for (auto& b : bits) if (b.k == stride_) own = &b;
    if (reel_.grab == Grab::Slide) { if (!in.rdown && !in.mdown) reel_.grab = Grab::None; else { reel_.from = std::clamp(reel_.from - (in.x - reel_.x) / per, 0.f, std::max(0.f, want - reel_.span)); reel_.x = in.x; } }
    else if (!in.down) reel_.grab = Grab::None;
    else if (reel_.grab == Grab::Head) { float at = reel_.from + (in.x - bed.x) / per; if (snap_ && !in.ctrl) { float sum = 0, edge = -1; for (auto& b : bits) { sum += b.leg.time(); if (std::fabs(tx(sum) - in.x) < 5) edge = sum; } at = edge >= 0 ? edge : std::round(at * 20) / 20; } reel_.at = std::clamp(at, 0.f, m.loops() ? std::max(0.f, length - .001f) : length); }
    else if (reel_.grab == Grab::Edge && reel_.moved) { float v = reel_.was + (in.x - reel_.x) / per; const float grid = in.ctrl || !snap_ ? .01f : .1f; st.seconds = std::clamp(std::round(v / grid) * grid, grid, 600.f); }
    else if ((reel_.grab == Grab::In || reel_.grab == Grab::Out) && reel_.moved && own && own->b > own->a) { const float k = std::clamp((in.x - own->a) / (own->b - own->a), 0.f, 1.f); float& v = reel_.grab == Grab::In ? st.in : st.out; v = std::clamp((reel_.grab == Grab::In ? k : 1 - k) * 2, 0.f, 1.f); if (snap_ && !in.ctrl) v = std::round(v * 20) / 20; }
    else if (reel_.grab == Grab::Order && reel_.moved) { // past the middle of its neighbour they change places
      auto centre = [&](int k) { for (auto& b : bits) if (b.k == k) return (b.a + b.b) / 2; return 0.f; }; const int k = stride_; int to = k; if (k + 1 < int(m.steps.size()) && in.x > centre(k + 1)) to = k + 1; else if (k > 0 && in.x < centre(k - 1)) to = k - 1;
      if (to != k) { std::swap(m.steps[size_t(k)], m.steps[size_t(to)]); stride_ = to; ui_.noise(Sound::Tick); }
    }
  }

  // The picture of it.
  auto box = [&](float a, float b, float yy, float h, uint32_t c) { a = std::max(a, bed.x); b = std::min(b, bed.x + bed.w); if (b > a) gfx_.fill({a * s, yy * s, (b - a) * s, h * s}, c); }; auto inside = [&](float v) { return v >= bed.x - 1 && v <= bed.x + bed.w + 1; };
  gfx_.fill({bed.x * s, bed.y * s, bed.w * s, bed.h * s}, BED); static constexpr float EACH[] = {.05f, .1f, .25f, .5f, 1, 2, 5, 10, 30, 60, 120, 300}; float each = 600; for (float e : EACH) if (e * per >= 44) { each = e; break; }
  for (int k = int(reel_.from / each); float(k) * each <= reel_.from + reel_.span; k++) { const float at = float(k) * each, v = tx(at); if (!inside(v)) continue; box(v, v + 1, bed.y, bed.h, 0x30ffffff); snprintf(t, sizeof t, "%.4g s", double(at)); if (v < bed.x + bed.w - 26) ui_.label(t, v + 4, bed.y + 9, 10, 0xffa8c0e0); }
  for (auto& b : bits) {
    const uint32_t c = COLOURS[b.leg.s.kind]; const bool on = b.k == stride_ && !b.back && !reel_.start, lit = b.k == hot && !b.back;
    if (b.quick) { if (!inside(b.a)) continue; const Vec2 q{b.a * s, (line + 7) * s}; const float h = (on || lit ? 8.f : 6.5f) * s; auto gem = [&](float n, uint32_t k) { gfx_.triangle({q.x - n, q.y}, {q.x, q.y - n}, {q.x + n, q.y}, k); gfx_.triangle({q.x - n, q.y}, {q.x + n, q.y}, {q.x, q.y + n}, k); }; box(b.a - .5f, b.a + .5f, line + 7, track - line + high - 7, b.back ? fade(c, .4f) : c); if (on) gem(h + 3 * s, GOLD); gem(h, b.back ? fade(c, .4f) : c); if (!b.back) ui_.label(std::to_string(b.k + 1), b.a, line + 7, 9, WHITE, .5f); continue; }
    if (b.b < bed.x || b.a > bed.x + bed.w) continue; const float a = b.a + .75f, e = b.b - .75f; if (on) box(a - 2, e + 2, track - 2, high + 4, GOLD); box(a, e, track, high, b.back ? 0xff24385a : c); if (lit && !b.back) box(a, e, track, high, 0x28ffffff);
    if (eases(b.leg.s) && b.b - b.a > 8) { Vec2 was; const int n = std::clamp(int((b.b - b.a) / 4), 4, 120); for (int k = 0; k <= n; k++) { const float f = float(k) / float(n); const Vec2 p{b.a + (b.b - b.a) * f, bend(b, f)}; if (k && inside(was.x) && inside(p.x)) { box(was.x, p.x, p.y, track + high - p.y, b.back ? 0x10ffffff : 0x22ffffff); gfx_.line(was * s, p * s, 1.8f * s, b.back ? 0x50ffffff : 0xe0ffffff); } was = p; } }
    if (!b.back) {
      std::string name = std::to_string(b.k + 1) + " " + NAMES[b.leg.s.kind]; if (b.leg.s.kind == Stride::Shake && b.b - b.a > 8) { Vec2 was; const int n = std::clamp(int(b.b - b.a), 8, 400); const float waves = float(std::min(Motion::shakes(b.leg.s), n / 6)); for (int k = 0; k <= n; k++) { const float f = float(k) / float(n); const Vec2 p{b.a + (b.b - b.a) * f, track + high - 12 - 6 * std::sin(2 * PI * waves * f)}; if (k && inside(was.x) && inside(p.x)) gfx_.line(was * s, p * s, 1.5f * s, 0xc0ffffff); was = p; } } if (b.leg.s.kind == Stride::Move) { if (b.leg.s.turn != 0) { snprintf(t, sizeof t, ", %.4g deg", double(b.leg.s.turn)); name += t; } if (b.leg.b.size != b.leg.a.size) { snprintf(t, sizeof t, ", x %.3g", double(b.leg.b.size)); name += t; } } snprintf(t, sizeof t, "%.4g s", double(b.leg.s.seconds));
      const float l = std::max(a, bed.x) + 5, w = std::min(e, bed.x + bed.w) - l - 4; if (w > 22) ui_.labelFit(w > 44 ? name : std::to_string(b.k + 1), l, track + 8, w, 11, WHITE); if (w > 46) ui_.label(t, l + w, track + high - 7, 10, 0xe0ffffff, 1);
      if (eases(b.leg.s) && b.b - b.a > 34 && (on || lit)) for (bool first : {true, false}) if (const Vec2 p = knob(b, first); inside(p.x)) { const bool here = lit && what == (first ? Grab::In : Grab::Out); gfx_.circle(p * s, (here ? 6.5f : 5) * s, BED); gfx_.circle(p * s, (here ? 5.f : 3.5f) * s, here ? GOLD : WHITE); }
    }
  }
  float done = 0; for (auto& b : bits) if (!b.back) done += b.leg.time(); if (const float v = tx(done); v < bed.x + bed.w - 60) ui_.label(m.after == Motion::Back ? "and back" : m.after == Motion::Again ? "starts over" : "stays here", v + 6, m.after == Motion::Back ? track + 8 : track + high / 2, 10, 0xffa8c0e0);
  if (const float v = tx(reel_.at); inside(v)) { box(v - 1, v + 1, bed.y, bed.h, HEAD); gfx_.triangle({(v - 6) * s, bed.y * s}, {(v + 6) * s, bed.y * s}, {v * s, (bed.y + 9) * s}, HEAD); }
  if (!reel_.fit) box(bed.x + bed.w * reel_.from / want, bed.x + bed.w * (reel_.from + reel_.span) / want, bed.y + bed.h - 3, 3, 0xa0ffffff);
  if (reel_.grab == Grab::Edge) { snprintf(t, sizeof t, "%.4g s", double(m.steps[size_t(stride_)].seconds)); ui_.tip(t); } else if (reel_.grab == Grab::In || reel_.grab == Grab::Out) { const Stride& st = m.steps[size_t(stride_)]; snprintf(t, sizeof t, reel_.grab == Grab::In ? "Soft start %.0f%%" : "Soft stop %.0f%%", double((reel_.grab == Grab::In ? st.in : st.out) * 100)); ui_.tip(t); }
  else if (over && !busy) ui_.tip(what == Grab::Edge ? "Drag: how long this step takes" : what == Grab::In ? "Drag: how softly it starts" : what == Grab::Out ? "Drag: how softly it stops" : what == Grab::Order ? std::string(TIPS[m.steps[size_t(hot)].kind]) + ". Drag it to do it earlier or later" : "Drag the red line to see the object at that moment. Wheel: zoom");
}

void Editor::playReel() { const Item* i = level_.find(reel_.of); if (!i) return; if (!reel_.going && !i->motion.loops() && reel_.at >= i->motion.length() - .01f) reel_.at = 0; reel_.going = !reel_.going; }

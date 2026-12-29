// The big handles: arrows to move, a ring to turn, and handles to resize what is selected.
#include "editor.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float REACH = 84, PI = 3.14159265f; constexpr uint32_t SIDE = 0xffff5a4a, GREEN = 0xff6ee05a, DARK = 0xff14233c;
float apart(Vec2 p, Vec2 a, Vec2 b) { Vec2 d = b - a, q = p - a; float n = d.x * d.x + d.y * d.y, t = n > 0 ? std::clamp((q.x * d.x + q.y * d.y) / n, 0.f, 1.f) : 0; return (q - d * t).length(); }
}

bool Editor::gizmo(Gizmo& g) const {
  if (grips_ == Grips::Usual || tool_ != Tool::Select || ghost_ || !stamp_.empty() || restyle_) return false;
  const Item* lead = nullptr; for (int id : chosen_) if (const Item* i = level_.find(id); i && !i->locked && !lead) lead = i; if (!lead) return false;
  g = {}; g.at = middle(); g.z = lead->z;
  if (chosen_.size() == 1 && !lead->ground) {
    g.at = lead->pos + heart(*lead); const Entry* e = catalog_.find(lead->ref); if (grips_ == Grips::Size) g.angle = lead->angle;
    if (e && e->metres() && grips_ == Grips::Turn) g.no = "This cannot be turned";
    if (Chain c; grips_ == Grips::Size && const_cast<Editor*>(this)->chain(*lead, c) && c.lums) g.no = "Drag its points to resize it";
  }
  float front = ahead(g.at, g.z); if (front < 1.5f) return false;
  g.length = REACH * front / (unit() * cam_.z); return true; // the same size on the screen, however far away it is
}
Editor::Grip Editor::gripAt(const Gizmo& g, Vec2 m) const {
  if (g.no) return NoGrip; const Vec2 mid = screen(g.at, g.z);
  if (grips_ == Grips::Turn) {
    Vec2 a = screen(g.at + Vec2{g.length, 0}, g.z); for (int k = 1; k <= 48; k++) { float t = float(k) * PI / 24; Vec2 b = screen(g.at + Vec2{std::cos(t), std::sin(t)} * g.length, g.z); if (apart(m, a, b) < 9) return Ring; a = b; }
    return NoGrip;
  }
  if (std::fabs(m.x - mid.x) < 11 && std::fabs(m.y - mid.y) < 11) return Middle;
  for (Grip k : {Across, Upward}) if (Vec2 end = screen(g.at + g.way(k) * g.length, g.z); (end - mid).length() > 24 && apart(m, mid, end + (end - mid) * .1f) < 9) return k;
  return NoGrip;
}
/** Turns or resizes all that is selected, from how it was when the handle was taken. */
void Editor::pullWhole(Vec2 w) {
  const Input& in = ui_.in; const Gizmo& g = held3_; const Vec2 a = (under(from_, g.z) - g.at).turned(-g.angle), b = (under(w, g.z) - g.at).turned(-g.angle);
  for (int id : chosen_) if (Item* i = level_.find(id)) if (const Item* o = before_.find(id)) *i = *o;
  Item* one = only(); if (one && one->locked) return;
  if (grip_ == Ring) {
    float t = std::remainder(std::atan2(b.y, b.x) - std::atan2(a.y, a.x), 2 * PI); const float STEP = PI / 12; const bool even = snap_ && !in.ctrl;
    if (one && !one->ground) { const float was = one->angle; if (even) t = std::round((was + t) / STEP) * STEP - was; steady(*one, [&] { one->angle = std::remainder(was + t, 2 * PI); }); }
    else { if (even) t = std::round(t / STEP) * STEP; whole(false, t, 1); }
    pulled_ = std::remainder(t, 2 * PI);
  } else {
    auto part = [](float to, float from) { return std::clamp(std::fabs(from) < .001f ? 1.f : to / from, .05f, 50.f); };
    float k = grip_ == Across ? part(b.x, a.x) : grip_ == Upward ? part(b.y, a.y) : std::clamp(std::exp2((in.x - fromX_ - in.y + fromY_) / 90), .05f, 50.f); pulled_ = k;
    const Vec2 by{grip_ == Upward ? 1 : k, grip_ == Across ? 1 : k};
    if (one && one->ground) for (auto& p : one->points) { Vec2 d = p.at - g.at; p.at = g.at + Vec2{d.x * by.x, d.y * by.y}; }
    else if (one) {
      const Entry* e = catalog_.find(one->ref); const bool metres = e && e->metres();
      if (curved(*one)) resize(*one, by); else steady(*one, [&] { one->scale = {one->scale.x * by.x, one->scale.y * by.y}; for (float* v : {&one->scale.x, &one->scale.y}) { float n = std::clamp(std::fabs(*v), metres ? 1.f : .02f, metres ? 400.f : 200.f); *v = std::copysign(e && e->dig() ? std::round(n) : n, *v); } });
    } else whole(false, 0, k); // turned to all sides, so several keep their proportions
  }
  for (int id : chosen_) if (Item* i = level_.find(id); i && i->locked) if (const Item* o = before_.find(id)) *i = *o;
}
void Editor::drawGizmo() {
  Gizmo g; if (!gizmo(g)) return; const float s = ui_.s; const bool held = drag_ == Drag::Whole || (drag_ == Drag::Move && grip_);
  if (drag_ != Drag::None && !held) return; const Vec2 mid = screen(g.at, g.z);
  if (g.no) { ui_.label(g.no, mid.x, mid.y - 30, 14, WHITE, .5f); return; }
  auto lit = [&](int k) { return held ? grip_ == k : hoverPoint_ == 3000 + k; };
  if (grips_ == Grips::Turn) {
    for (float width : {7.f, 3.5f}) { Vec2 a = screen(g.at + Vec2{g.length, 0}, g.z); for (int k = 1; k <= 48; k++) { float t = float(k) * PI / 24; Vec2 b = screen(g.at + Vec2{std::cos(t), std::sin(t)} * g.length, g.z); gfx_.line(a * s, b * s, width * s, width > 4 ? DARK : lit(Ring) ? WHITE : GOLD); a = b; } }
    gfx_.circle(mid * s, 5 * s, DARK); gfx_.circle(mid * s, 3 * s, GOLD);
  } else {
    for (int k : {int(Across), int(Upward)}) {
      Vec2 end = screen(g.at + g.way(k) * g.length, g.z), d = end - mid; float n = d.length(); if (n < 24) continue; d = d * (1 / n); const Vec2 q{-d.y, d.x}; const uint32_t c = lit(k) ? WHITE : k == Across ? SIDE : GREEN;
      gfx_.line(mid * s, end * s, 7 * s, DARK); gfx_.line(mid * s, end * s, 3.5f * s, c);
      if (grips_ == Grips::Move) { gfx_.triangle((end + d * 14) * s, (end - d * 6 + q * 11) * s, (end - d * 6 - q * 11) * s, DARK); gfx_.triangle((end + d * 10) * s, (end - d * 4 + q * 8) * s, (end - d * 4 - q * 8) * s, c); }
      else { gfx_.line((end - d * 9) * s, (end + d * 9) * s, 18 * s, DARK); gfx_.line((end - d * 6.5f) * s, (end + d * 6.5f) * s, 13 * s, c); }
    }
    gfx_.fill({(mid.x - 9) * s, (mid.y - 9) * s, 18 * s, 18 * s}, DARK); gfx_.fill({(mid.x - 6.5f) * s, (mid.y - 6.5f) * s, 13 * s, 13 * s}, lit(Middle) ? WHITE : GOLD);
  }
  if (drag_ == Drag::Whole && moved_) { char t[32]; if (grip_ == Ring) snprintf(t, 32, "%.0f deg", double(pulled_ * 180 / PI)); else snprintf(t, 32, "x %.2f", double(pulled_)); ui_.label(t, ui_.in.x + 18, ui_.in.y - 14, 15, WHITE); }
}
void Editor::setGrips(Grips g) { grips_ = g; settings_.at("grips") = int(g); store_.saveSettings(settings_); }
void Editor::gripBar() {
  if (page_ != Page::None) return; float x = 252; ui_.cover({248, 52, 246, 34}); static const char* NAME[] = {"Normal", "Move", "Rotate", "Scale"};
  static const char* TIP[] = {"Drag an object to move it; small handles on its frame turn and resize it (M: next)", "Arrows that move the selection one way only (M: next)", "A ring that turns the selection. Hold Ctrl to turn freely (M: next)", "Handles for the width, the height and both at once (M: next)"};
  for (int k = 0; k < 4; k++) { Rect r{x, 56, 57, 26}; if (ui_.button("grip" + std::to_string(k), r, NAME[k], int(grips_) == k)) setGrips(Grips(k)); if (ui_.hover(r)) ui_.tip(TIP[k]); x += 60; }
}

// The Advanced movement: a list of steps in the panel, and its path with a handle for each step in the level.
#include "editor.h"
#include "effects.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float PI = 3.14159265f; constexpr uint32_t SOFT = 0xff7a5030, PATH = 0xff70e0ff, DARK = 0xff14233c;
constexpr const char* NAMES[] = {"Move", "Circle", "Wait", "Jump", "Set off", "Shake", "Effect"};
constexpr const char* TIPS[] = {"Goes to another place, and can turn and change its size on the way", "Goes round a point, all the way or a part of it", "Stays where it is for a while", "Is at another place at once", "Sets off what this object is linked to, like a trigger does", "Shakes left and right or up and down, very fast", "A sound, or dust, fire, confetti and more"};
bool placed(const Stride& s) { return s.kind == Stride::Move || s.kind == Stride::Circle || s.kind == Stride::Jump; }
}

void Editor::inspectSteps(Item& i, float x, float& y, float w) {
  Motion& m = i.motion; if (m.steps.empty()) return; const int count = int(m.steps.size()); stride_ = std::clamp(stride_, 0, count - 1); const int k = stride_; Stride& s = m.steps[size_t(k)]; const std::string id = "st" + std::to_string(k); char t[120];
  if (ui_.iconButton("stl", {x, y, 24, 24}, Icon::Left, false, !reel_.start)) pickStep(k - 1); if (ui_.iconButton("str", {x + w - 24, y, 24, 24}, Icon::Right, false, reel_.start || k + 1 < count)) pickStep(reel_.start ? 0 : k + 1);
  if (reel_.start) { ui_.label("Start", x + w / 2, y + 12, 14, INK, .5f); y += 32; for (const char* line : {"What you do in the level now changes", "the object itself. Click a step to", "change where it goes from there."}) { ui_.label(line, x, y + 6, 12, SOFT); y += 17; } y += 8; return; }
  snprintf(t, sizeof t, "Step %d of %d: %s", k + 1, count, NAMES[s.kind]); ui_.labelFit(t, x + w / 2, y + 12, w - 56, 14, INK, .5f); if (ui_.hover({x + 26, y, w - 52, 24})) ui_.tip(std::string(TIPS[s.kind]) + ". All steps are in the timeline below"); y += 30;
  if (placed(s)) {
    ui_.number(id + "x", {x, y, w / 2 - 3, 24}, s.to.x, .05f, -9999, 9999, "right %.2f m"); ui_.number(id + "y", {x + w / 2 + 3, y, w / 2 - 3, 24}, s.to.y, .05f, -9999, 9999, "up %.2f m");
    if (ui_.hover({x, y, w, 24})) ui_.tip(s.kind == Stride::Circle ? "The middle of the circle, counted from where the object stands. Or drag its handle in the level" : "Where it goes, counted from where the object stands. Below zero is left and down. Or drag its handle in the level"); y += 28;
  }
  if (s.kind == Stride::Circle) amount(id + "t", "How far round", "360 is once round, 180 is half. Below zero goes the other way round", x, y, w, s.turn, 1, -36000, 36000, "%.0f deg");
  if (s.kind == Stride::Move || s.kind == Stride::Circle || s.kind == Stride::Wait || s.kind == Stride::Shake) amount(id + "s", "Time", s.kind == Stride::Wait ? "How long it stays" : "How long this step takes. Or drag the end of its block in the timeline", x, y, w, s.seconds, .02f, .05f, 600, "%.2f s");
  if (s.kind == Stride::Move) {
    amount(id + "t", "Turn", "How far it turns on the way. Above zero is to the left, 360 is once round", x, y, w, s.turn, 1, -36000, 36000, "%.0f deg");
    const Motion was = m; amount(id + "z", "Size at the end", "1 is as big as it stands in the level, 2 is twice as big", x, y, w, s.size, .01f, .05f, 20, "x %.2f"); if (s.size != was.steps[size_t(k)].size) m.follow(was, k);
  }
  if (s.kind == Stride::Shake) {
    const float reach = s.to.length(); const bool up = std::fabs(s.to.y) > std::fabs(s.to.x) * 2, side = std::fabs(s.to.x) > std::fabs(s.to.y) * 2; if (const int e = choose("stw", x, y, w, {"Left and right", "Up and down"}, up ? 1 : side ? 0 : -1); e >= 0) s.to = e ? Vec2{0, std::max(.01f, reach)} : Vec2{std::max(.01f, reach), 0};
    float v = s.to.length(), often = std::fabs(s.turn); if (amount(id + "f", "How far", "How far it goes to each side. The game uses 0.03 to 0.2", x, y, w, v, .005f, .01f, 5, "%.2f m") == 1) s.to = s.to.length() > .0001f ? s.to * (v / s.to.length()) : Vec2{v, 0};
    if (amount(id + "h", "How fast", "How often it goes to and fro in a second", x, y, w, often, .1f, .5f, 30, "%.1f a s") == 1) s.turn = often;
  }
  if (s.kind == Stride::Effect) {
    static const auto STOCK = [] { std::vector<std::pair<int, const char*>> r; const char* last = ""; for (auto& e : EFFECTS) { if (std::string(last) != e.group) r.push_back({-1, last = e.group}); r.push_back({e.id, e.name}); } return r; }();
    const int is = int(std::round(s.size)); const Effect* e = effectOf(is); const auto own = tones(false); auto rows = STOCK; int now = is; if (!own.empty()) rows.push_back({-1, "Modded sounds"}); const Value* mine = i.setting(Cook::TONE); if (is == OWN) now = 9998; for (size_t n = 0; n < own.size(); n++) { rows.push_back({OWN + int(n), own[n]->name.c_str()}); if (is == OWN && mine && mine->str() == "@" + own[n]->id) now = OWN + int(n); } if (now == 9998) rows.push_back({9998, "Not installed"});
    const int k = pickRow("stfx", x, y, w, rows, now, "What is seen or heard, where the object is at that moment", [&](int n) { if (n >= OWN) previewTone("@" + own[size_t(n - OWN)]->id, own[size_t(n - OWN)]->name); else preview(n); }); if (k >= OWN && k < 9998) { s.size = float(OWN); s.in = 0; e = effectOf(OWN); i.set(Cook::TONE, Value("@" + own[size_t(k - OWN)]->id)); } else if (k > 0 && k < OWN) { s.size = float(k); if (!effectOf(k)->lasts) s.in = 0; e = effectOf(k); }
    if (e && e->lasts) { bool ends = s.in > .5f; if (ui_.checkbox("stfxe", {x, y, w, 24}, "Ends here", ends)) s.in = ends ? 1.f : 0.f; if (ui_.hover({x, y, w, 24})) ui_.tip("Ends the same effect of an earlier step"); y += 28; if (!ends) { const bool ended = std::any_of(m.steps.begin(), m.steps.end(), [&](const Stride& o) { return o.kind == Stride::Effect && int(std::round(o.size)) == is && o.in > .5f; }); if (!ended) for (const char* line : {"It goes on and on. To end it, add the", "same effect later and tick Ends here."}) { ui_.label(line, x, y + 6, 12, SOFT); y += 17; } } }
    y += 4;
  }
  if (s.kind == Stride::Move || s.kind == Stride::Circle) {
    static constexpr float SLOW[] = {0, 1, 0, 1}, CALM[] = {0, 0, 1, 1}; int now = -1; for (int e = 0; e < 4; e++) if (s.in == SLOW[e] && s.out == CALM[e]) now = e;
    ui_.label("Easing", x, y + 10, 13); y += 20; const float top = y; if (const int e = choose("ste", x, y, w, {"None", "In", "Out", "Both"}, now); e >= 0) s.in = SLOW[e], s.out = CALM[e];
    if (ui_.hover({x, top, w, 24})) ui_.tip("None: the same speed all the way. In: starts slowly. Out: slows down at the end. Or drag the dots on the curve in the timeline");
    for (float* v : {&s.in, &s.out}) {
      const bool a = v == &s.in; snprintf(t, sizeof t, "%s %.0f%%", a ? "Soft start" : "Soft stop", double(*v * 100)); ui_.label(t, x, y + 12, 13); ui_.slider(id + (a ? "i" : "o"), {x + w - 80, y, 80, 24}, *v, 0, 1);
      if (ui_.hover({x, y, w, 24})) ui_.tip(a ? "How slowly it gets going. 0 is at full speed at once" : "How slowly it comes to a stop. 0 stops at once. Set this and the soft start of the next step to 0 to go on without slowing down"); y += 27;
    }
  }
  if (!s.shape.empty()) { if (ui_.button("stform", {x, y, w, 24}, "Points back to normal")) { const Motion was = m; s.shape.clear(); m.follow(was, k); } if (ui_.hover({x, y, w, 24})) ui_.tip("This step changes the shape of the ground. Takes that back, also in the steps after it with the same shape"); y += 28; }
  if (s.kind == Stride::Jump) if (const auto all = m.round(); size_t(k) + 1 < all.size() ? all[size_t(k) + 1].time() <= 0 : m.loops()) { for (const char* line : {"Nothing waits after it, so it cannot", "be seen. Add a Wait or a Move."}) { ui_.label(line, x, y + 6, 12, 0xffa02818); y += 17; } y += 4; }
  if (s.kind == Stride::Signal) { const bool none = i.links.empty(); ui_.label(none ? "Links, below: choose what it sets off" : "Sets off what it is linked to, below", x, y + 6, 12, none ? 0xffa02818 : SOFT); y += 20; }
  const float third = (w - 8) / 3; const bool room = m.steps.size() < Motion::MOST; Rect r{x, y, third, 24};
  const bool copy = ui_.button("stcopy", r, "Copy", false, room); if (ui_.hover(r)) ui_.tip("The same step once more"); r.x += third + 4;
  const bool cut = ui_.button("stcut", r, "Split", false, room && !s.quick()); if (ui_.hover(r)) ui_.tip("Makes two steps of it, cut at the red line of the timeline"); r.x += third + 4;
  const bool gone = ui_.button("stgone", r, "Delete", false, count > 1); if (ui_.hover(r)) ui_.tip("Takes this step out"); y += 34;
  if (copy) copyStep(i); else if (cut) splitStep(i); else if (gone) dropStep(i);
}

int Editor::strideAt(const Item& i) const {
  if (i.motion.kind != Motion::Steps) return -1; const auto& v = i.motion.steps; const Vec2 mid = pivotOf(i), own = i.motion.whole ? Vec2{-1e6f, 0} : screen(i.centre(), i.z), mouse{ui_.in.x, ui_.in.y};
  auto hit = [&](int k) { const Stride& s = v[size_t(k)]; const Vec2 p = screen(mid + s.to, i.z); return placed(s) && (p - own).length() > 12 && (p - mouse).length() < 10; }; // what lies on the object itself would be in the way of moving that
  if (stride_ >= 0 && stride_ < int(v.size()) && hit(stride_)) return stride_; for (int k = int(v.size()); k-- > 0;) if (hit(k)) return k; return -1;
}

void Editor::drawSteps(const Item& i, bool sel) {
  const float s = ui_.s; const Vec2 c = pivotOf(i); const uint32_t line = sel ? PATH : 0x8070e0ff; auto at = [&](Vec2 v) { return screen(c + v, i.z) * s; }; auto flat = [&](Vec2 v) { return onto(c + v, i.z); }; const auto all = i.motion.round(); const size_t n = std::min(all.size(), i.motion.steps.size());
  for (size_t k = 0; k < n; k++) {
    const auto& l = all[k]; if (l.s.kind == Stride::Move) { if ((l.b.at - l.a.at).length() > .01f) arrow(flat(l.a.at), flat(l.b.at), line, 2); }
    else if (l.s.kind == Stride::Jump) { const Vec2 a = at(l.a.at), d = at(l.b.at) - a; const int bits = std::clamp(int(d.length() / (12 * s)), 1, 200); for (int b = 0; b < bits; b++) gfx_.line(a + d * (float(b) / float(bits)), a + d * ((float(b) + .5f) / float(bits)), 2 * s, line); }
    else if (l.s.kind == Stride::Circle) { const float turn = l.s.turn * PI / 180; const int bits = std::clamp(int(std::fabs(turn) * 8), 2, 100); Vec2 q = at(l.a.at); const Vec2 r = l.a.at - l.s.to; const float shown = std::clamp(turn, -2 * PI, 2 * PI); for (int b = 1; b <= bits; b++) { Vec2 p = at(l.s.to + r.turned(shown * float(b) / float(bits))); gfx_.line(q, p, 2 * s, line); q = p; } if (sel) gfx_.line(at(l.s.to), at(l.a.at), 1 * s, 0x6070e0ff); }
  }
  if (!sel) return; const int over = strideAt(i);
  for (size_t k = 0; k < n; k++) if (const Stride& st = i.motion.steps[k]; placed(st)) {
    const bool on = int(k) == stride_, hot = int(k) == over; const Vec2 h = at(st.to); if (on && st.kind != Stride::Circle && !stand_) for (int id : level_.crew(i)) if (const Item* o = level_.find(id)) { Item g = *o; g.shift(st.to); outline(g, 0x8070e0ff, 1.5f); }
    gfx_.circle(h, (hot ? 11 : 9.5f) * s, DARK); gfx_.circle(h, (hot ? 9 : 7.5f) * s, on ? GOLD : PATH); const std::string no = std::to_string(k + 1); ui_.label(no, h.x / s - (no.size() > 1 ? 6.f : 3.f), h.y / s, 11, DARK);
  }
}

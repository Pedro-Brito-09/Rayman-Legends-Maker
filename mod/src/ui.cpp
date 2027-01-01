#include "ui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
#define UIDIR "world/common/ui/"
constexpr const char* PARCHMENT = UIDIR "common/renderbox/parchmenthome.tga";
constexpr const char* TILE = UIDIR "menustart/pc/inputconfiguration/checkbox/animation/checkbox_pack_1_001_0.tga";
constexpr const char* RESET = UIDIR "menustart/pc/inputconfiguration/reset/animation/reset_pack_1_001_0.tga";
constexpr const char* PLAY = UIDIR "menustart/pc/inputconfiguration/arrow/animation/arrow_pack_p130620085114_001_0.tga"; constexpr Rect PLAY_SRC{51, 0, 30, 38}; // the same as Mark::Plays
constexpr const char* ARROW = UIDIR "common/arrowback/animation/arrowback_a1.tga";
constexpr Rect PARCHMENT_SRC{0, 40, 512, 170}, TILE_SRC{18, 29, 50, 55}, TICK_SRC{86, 29, 66, 62}, ARROW_SRC{1, 1, 122, 120};
uint32_t mix(uint32_t a, uint32_t b, float t) { uint32_t o = 0; for (int k = 0; k < 32; k += 8) { float x = float(a >> k & 255), y = float(b >> k & 255); o |= uint32_t(x + (y - x) * t + .5f) << k; } return o; }
}

Ui::State& Ui::state(const std::string& id, bool on) {
  State& a = states_[id]; if (a.seen + 1 < frame_) a = {0, on ? 1.f : 0.f, 1, 0, 0, 0}; a.seen = frame_; return a;
}
/** A soft sound when the mouse, not the page, moved onto something. */
void Ui::point(const std::string& id, bool over) { if (over && pointed_ != id) { pointed_ = id; if (stirred_ && !in.down) noise(Sound::Hover, .97f + .06f * float(rand()) / float(RAND_MAX)); } else if (!over && pointed_ == id) pointed_.clear(); }
void Ui::spring(State& a, float to) const { for (int k = 0; k < 2; k++) { float d = std::min(dt, .04f) / 2; a.v += ((to - a.x) * 520 - a.v * 24) * d; a.x += a.v * d; } }
float Ui::glow(const std::string& id, bool on, float speed) { State& a = state("glow/" + id, on); ease(a.on, on, speed); return a.on; }
float Ui::arrived(Rect r) const { return inRow_ ? 1 : (age_ - .03f - .16f * r.y / 720 - .06f * r.x / w()) / .24f; }
Pose Ui::pose(const Layer& l) const { float e = outBack(l.t), a = std::min(1.f, l.t * 1.8f); return Pose::of({w() / 2 * s, 360 * s}, l.scale + (1 - l.scale) * e, l.from * (s * (1 - e)), a); }
void Ui::layer(const std::string& id, Vec2 from, float scale, const std::function<bool()>& draw) {
  Layer& l = layers_[id]; if (l.seen + 1 < frame_) { l.age = 0; l.from = from; l.scale = scale; }
  l.seen = frame_; l.t = std::min(1.f, l.t + dt / .3f); l.age += dt; age_ = l.age;
  g.beginLayer(l.t < 1 ? pose(l) : Pose{}, &l.next); if (draw()) l.shown.swap(l.next); g.endLayer(); age_ = 9;
}
void Ui::rest() {
  for (auto& [id, l] : layers_) if (l.seen != frame_ && l.t > 0) { l.t -= dt / .17f; if (l.t <= 0) { l.t = 0; l.shown.clear(); l.next.clear(); continue; } Pose p = pose(l); float gone = 1 - l.t; p = Pose::of({w() / 2 * s, 360 * s}, 1 + (l.scale - 1) * gone, l.from * (s * gone * gone), l.t); g.play(l.shown, p); }
}
float Ui::fold(const std::string& id, bool on, float y, const std::function<float(float)>& body) {
  State& a = state("fold/" + id, on); if (on != (a.turn > 0)) { if (a.turn) noise(on ? Sound::Open : Sound::Close); a.turn = on ? 1.f : -1.f; } ease(a.on, on, 13); if (a.on <= 0) return 0; if (a.on >= 1) return heights_[id] = body(y);
  Rect was = clip_; float top = std::max(was.y, y), end = std::min(was.y + was.h, y + heights_[id] * a.on); clip_ = {was.x, top, was.w, std::max(0.f, end - top)}; Rect c = px(clip_); g.clip(&c);
  float full = body(y); clip_ = was; c = px(was); g.clip(&c); return (heights_[id] = full) * a.on;
}
Ui::Row Ui::row(const std::string& list, float y) {
  float age = time_ - born_[list], e = outCubic((age - std::clamp((y - 130) / 500, 0.f, 1.f) * .3f) / .28f); inRow_ = true; g.push(Pose::of({}, 1, {(1 - e) * 46 * s, 0}, e)); return {*this};
}
void Ui::burst(float x, float y, int n, float power) {
  auto r = [] { return float(rand()) / float(RAND_MAX); }; static const uint32_t C[] = {GOLD, 0xffe2742a, 0xff6fb4ff, 0xff70e070, 0xffff7ad0, WHITE};
  for (int k = 0; k < n && papers_.size() < 400; k++) { float a = r() * 6.2831853f, v = (120 + 380 * r()) * power; papers_.push_back({{x, y}, {std::cos(a) * v, std::sin(a) * v - 200 * power}, r() * 6, (r() - .5f) * 16, 5 + 6 * r(), 0, 1 + 1.1f * r(), C[k % 6]}); }
}
void Ui::ring(float x, float y, uint32_t c, float size) { rings_.push_back({{x, y}, 0, size, c}); }
void Ui::note(const std::string& t, float x, float y, float size, uint32_t c) {
  if (t.size() < 4 || t.compare(t.size() - 3, 3, "...")) return label(t, x, y, size, c, .5f);
  x -= g.textWidth(t, size * .78f) / 2; for (size_t k = 0; k < t.size(); k++) { std::string q(1, t[k]); label(q, x, y - std::max(0.f, std::sin(time_ * 7 - float(k) * .45f)) * size * .28f, size, c); x += g.textWidth(q, size * .78f); }
}

void Ui::begin(const Input& raw, float delta) {
  s = g.height() / 720; in = raw; in.x /= s; in.y /= s; stirred_ = std::fabs(in.x - mouse_.x) + std::fabs(in.y - mouse_.y) > .2f; mouse_ = {in.x, in.y}; dt = delta; over_ = false; tip_.clear(); tipTop_ = 0; time_ += dt; frame_++; age_ = 9; inRow_ = false; if (states_.size() > 900) std::erase_if(states_, [&](auto& x) { return x.second.seen + 2 < frame_; }); blink_ += dt;
  was_.clear(); if (in.pressed) { was_ = focus_; focus_.clear(); }
  if (picker_.seen + 1 < frame_) shut(); blocked_ = covered();
}
void Ui::end() {
  if (!in.down) hot_.clear();
  for (auto& r : rings_) { r.age += dt; float t = r.age / .45f; if (t >= 1) continue; float e = outCubic(t), rad = (8 + r.size * e) * s; Vec2 was{r.at.x * s + rad, r.at.y * s}; for (int k = 1; k <= 36; k++) { float a = float(k) * .17453293f; Vec2 n{r.at.x * s + std::cos(a) * rad, r.at.y * s + std::sin(a) * rad}; g.line(was, n, 4 * (1 - t) * s, fade(r.c, 1 - t)); was = n; } }
  std::erase_if(rings_, [](auto& r) { return r.age >= .45f; });
  for (auto& p : papers_) { p.age += dt; p.go.y += 760 * dt; p.go = p.go * std::exp(-1.5f * dt); p.at = p.at + p.go * dt; p.turn += p.spin * dt; Vec2 d = Vec2{p.size, 0}.turned(p.turn) * .5f; g.line((p.at - d) * s, (p.at + d) * s, p.size * (.15f + .55f * std::fabs(std::cos(p.turn * 1.7f))) * s, fade(p.c, std::min(1.f, (p.life - p.age) * 3))); }
  std::erase_if(papers_, [](auto& p) { return p.age >= p.life - .01f || p.at.y > 740; });
  if (tip_.empty()) { tipAge_ = 0; return; }
  tipAge_ += dt; float e = outCubic((tipAge_ - .1f) / .16f); if (e <= 0) return;
  float tw = g.textWidth(tip_, 13) + 20, x = std::min(in.x + 14, w() - tw - 6), y = std::min(in.y + 24, h() - 32) + (1 - e) * 8; if (tipTop_ > 0 && in.y > tipTop_ && in.x > 250 && in.x < w() - 268) y = tipTop_ - 30 + (1 - e) * 8;
  g.fill(px({x, y, tw, 26}), fade(0xf0162a48, e)); label(tip_, x + 10, y + 13, 13, fade(WHITE, e));
}
void Ui::panel(Rect r, const std::string& title) {
  g.fill(px({r.x + 4, r.y + 5, r.w, r.h}), 0x40000000);
  g.slices(g.texture(PARCHMENT), px(r), PARCHMENT_SRC, 60, 46, s * .62f);
  if (r.has(in.x, in.y)) over_ = true;
  if (!title.empty()) label(title, r.x + r.w / 2, r.y + 44, 20, INK, .5f);
}
bool Ui::area(const std::string& id, Rect r) {
#ifdef PANELS
  spots[id] = r;
#endif
  const bool over = hover(r); if (over && in.pressed) hot_ = id; if (!(over && in.released && hot_ == id)) return false; noise(Sound::Click); return true;
}
bool Ui::button(const std::string& id, Rect r, const std::string& text, bool active, bool enabled) {
#ifdef PANELS
  spots[id] = r;
#endif
  bool over = enabled && hover(r), click = false;
  if (over && in.pressed) hot_ = id;
  bool press = over && in.down && hot_ == id;
  if (over && in.released && hot_ == id) click = true;
  point(id, over); if (click) { static const char* const BACK[] = {"back", "close", "cancel", "no"}; bool back = false; for (auto* b : BACK) back |= id == b; if (back) noise(Sound::Back); else if (id.compare(0, 2, "g/") && id != "song") noise(Sound::Click); }
  State& a = state(id, active); ease(a.over, over, 16); ease(a.on, active, 14); if (click) a.v += 5;
  spring(a, press ? 1 - std::min(.09f, 7 / r.w) : over ? 1 + std::min(.07f, 5 / r.w) : 1);
  float come = arrived(r); if (come <= 0) return click; grow(r, a.x * (.7f + .3f * outBack(come)), std::min(1.f, come * 2));
  float glow = a.on * (.5f + .5f * std::sin(time_ * 3.2f)), b = 2 + glow * .9f;
  if (a.on > 0) g.slices(g.texture(TILE), px({r.x - b, r.y - b, r.w + 2 * b, r.h + 2 * b}), TILE_SRC, 10, 10, s * .8f, fade(GOLD, a.on));
  g.fill(px(r.inset(3)), mix(mix(0xff2a4a80, 0xff3f6fb4, a.over), mix(0xffe2742a, 0xfff08a3c, a.over), a.on));
  if (a.on < 1) g.slices(g.texture(TILE), px(r), TILE_SRC, 10, 10, s * .8f, fade(WHITE, (1 - .35f * a.over) * (1 - a.on)));
  float size = std::min(15.f, r.h * .5f);
  labelFit(text, r.x + r.w / 2, r.y + r.h / 2, r.w - 10, size, enabled ? WHITE : 0x70ffffff, .5f);
  g.pop(); return click;
}
bool Ui::iconButton(const std::string& id, Rect r, Icon icon, bool repeat, bool enabled) {
  bool over = enabled && hover(r), fire = false;
  if (over && in.pressed) { hot_ = id; hold_ = 0; fire = true; }
  else if (repeat && over && held(id)) { hold_ += dt; fire = hold_ > .3f; }
  point(id, over); if (fire) noise(Sound::Click, in.pressed ? 1.f : 1.15f, in.pressed ? 1.f : .5f);
  State& a = state(id, false); if (fire && in.pressed) a.turn = icon == Icon::Reset ? 6.2831853f : 0; ease(a.turn, 0, 7); spring(a, over && held(id) ? .86f : over ? 1.14f : 1);
  float come = arrived(r); if (come <= 0) return fire; grow(r, a.x * (.6f + .4f * outBack(come)), std::min(1.f, come * 2), -a.turn);
  uint32_t c = enabled ? WHITE : 0x60ffffff;
  if (icon == Icon::Reset) g.image(g.texture(RESET), px(r), {0, 0, 64, 64}, c);
  else if (icon == Icon::Play) { const float high = r.h * .8f, wide = high * PLAY_SRC.w / PLAY_SRC.h; g.image(g.texture(PLAY), px({r.x + (r.w - wide) / 2, r.y + (r.h - high) / 2, wide, high}), PLAY_SRC, enabled ? 0xffe8681c : 0x60e8681c); }
  else { static const float A[] = {0, 3.14159265f, 1.57079633f, -1.57079633f}; g.image(g.texture(ARROW), px(r), ARROW_SRC, c, A[int(icon)]); }
  g.pop(); return fire;
}
bool Ui::checkbox(const std::string& id, Rect r, const std::string& text, bool& v) {
  bool over = hover(r); Rect box{r.x, r.y + (r.h - 20) / 2, 20, 20};
  if (over && in.pressed) hot_ = id;
  point(id, over); State& a = state(id, v); a.on = std::clamp(a.on + (v ? dt : -dt) / .22f, 0.f, 1.f); spring(a, over && held(id) ? .85f : over ? 1.12f : 1);
  grow(box, a.x); g.image(g.texture(TILE), px(box), TILE_SRC, over ? 0xd0ffffff : WHITE);
  if (a.on > 0) { grow(box, v ? outBack(a.on) * 1.02f : a.on, std::min(1.f, a.on * 2), (1 - a.on) * -.6f); g.image(g.texture(TILE), px({box.x - 3, box.y - 3, 25, 26}), TICK_SRC, WHITE, 1.5707963f); g.pop(); } // it lies on its side in the picture
  g.pop();
  if (!text.empty()) labelFit(text, r.x + 28, r.y + r.h / 2, r.w - 28, 14, INK);
  if (over && in.released && hot_ == id) { v = !v; noise(Sound::Tick, v ? 1.12f : .88f); return true; }
  return false;
}
bool Ui::slider(const std::string& id, Rect r, float& v, float lo, float hi) {
  bool changed = false;
  if (hover(r) && in.pressed) hot_ = id;
  if (held(id)) { float n = lo + (hi - lo) * std::clamp((in.x - r.x - 7) / (r.w - 14), 0.f, 1.f); changed = n != v; int was = int((v - lo) / (hi - lo) * 24), is = int((n - lo) / (hi - lo) * 24); if (was != is) noise(Sound::Hover, .8f + float(is) / 40, .8f); v = n; }
  float y = r.y + r.h / 2, k = std::clamp((v - lo) / (hi - lo), 0.f, 1.f); bool fresh = states_[id].seen + 1 < frame_; State& a = state(id, false); if (fresh || held(id)) a.x = k; ease(a.x, k, 16); k = a.x; ease(a.over, held(id) ? 1.f : hover(r) ? .5f : 0.f, 16); float big = 2.5f * a.over;
  g.fill(px({r.x, y - 3, r.w, 6}), 0xff1c3560);
  g.fill(px({r.x, y - 3, 7 + (r.w - 14) * k, 6}), 0xff8fc4f2);
  g.circle({(r.x + 7 + (r.w - 14) * k) * s, y * s}, (9 + big) * s, 0xff1c3560); g.circle({(r.x + 7 + (r.w - 14) * k) * s, y * s}, (7 + big) * s, mix(WHITE, 0xffc4e2ff, a.over));
  return changed;
}
bool Ui::textField(const std::string& id, Rect r, std::string& v, const std::string& hint, size_t max) {
#ifdef PANELS
  spots[id] = r;
#endif
  if (hover(r) && in.pressed) { if (focus_ == id && in.dbl && !v.empty()) marked_ = id; else marked_.clear(); focus_ = id; blink_ = 0; }
  bool on = focus_ == id, changed = false; if (!on && marked_ == id) marked_.clear();
  if (on) {
    if (in.ctrl && in.key('A') && !v.empty()) marked_ = id; const bool marked = marked_ == id;
    if (marked && in.ctrl && (in.key('C') || in.key('X')) && OpenClipboard(nullptr)) {
      EmptyClipboard(); if (HGLOBAL m = GlobalAlloc(GMEM_MOVEABLE, v.size() + 1)) { memcpy(GlobalLock(m), v.c_str(), v.size() + 1); GlobalUnlock(m); if (!SetClipboardData(CF_TEXT, m)) GlobalFree(m); } CloseClipboard();
    }
    if (marked && (!in.typed.empty() || in.key(VK_BACK) || in.key(VK_DELETE) || (in.ctrl && (in.key('V') || in.key('X'))))) { v.clear(); marked_.clear(); changed = true; }
    else if (in.ctrl && in.key(VK_BACK)) { while (!v.empty() && v.back() == ' ') v.pop_back(); while (v.size() > 1 && v[v.size() - 2] != ' ') v.pop_back(); } // the last word, with the step below
    else if (marked && (in.key(VK_LEFT) || in.key(VK_RIGHT) || in.key(VK_END))) marked_.clear();
    for (char c : in.typed) if (c >= 32 && c < 127 && v.size() < max) { v += c; changed = true; }
    for (int k : in.keys) { if (k == VK_BACK && !v.empty()) { v.pop_back(); changed = true; } if (k == VK_RETURN || k == VK_ESCAPE) focus_.clear(); }
    if (in.ctrl && in.key('V') && OpenClipboard(nullptr)) {
      if (auto* t = static_cast<const char*>(GetClipboardData(CF_TEXT))) for (; *t && v.size() < max; t++) if (*t >= 32 && *t < 127) { v += *t; changed = true; }
      CloseClipboard();
    }
    if (changed) { blink_ = 0; noise(Sound::Type, .94f + .12f * float(rand()) / float(RAND_MAX)); }
  }
  bool fresh = states_["text/" + id].seen + 1 < frame_; State& a = state("text/" + id, on); ease(a.on, on, 14); ease(a.over, hover(r), 14);
  if (a.on > 0) g.fill(px(r.inset(-2.5f * a.on)), fade(GOLD, .4f * a.on)); g.fill(px(r), mix(mix(0xff7a4d22, 0xff3f6fb4, a.over), GOLD, a.on)); g.fill(px(r.inset(1.5f)), mix(0xfffff3d6, 0xfffffbf0, a.on));
  Rect c = px(r.inset(4)); g.clip(&c);
  float tw = g.textWidth(v, 14 * .78f), x = r.x + 8 - std::max(0.f, tw + 18 - r.w);
  if (marked_ == id) g.fill(px({x - 2, r.y + 5, tw + 4, r.h - 10}), 0x50406fb4);
  if (v.empty() && !on) label(hint, r.x + 8, r.y + r.h / 2, 14, 0x90704820); else label(v, x, r.y + r.h / 2, 14, INK);
  if (fresh) a.x = tw; ease(a.x, tw, 28); if (on) g.fill(px({x + a.x + 1, r.y + 6, 1.8f, r.h - 12}), fade(INK, std::clamp(.6f + 1.2f * std::cos(blink_ * 6.2831853f), 0.f, 1.f)));
  if (clipped_) { Rect k = px(clip_); g.clip(&k); } else g.clip(nullptr);
  return changed;
}
bool Ui::number(const std::string& id, Rect r, float& v, float per, float lo, float hi, const char* format) {
  char b[40];
  if (focus_ == id || was_ == id) {
    bool done = was_ == id || in.key(VK_RETURN) || in.key(VK_TAB), cancel = in.key(VK_ESCAPE); was_.clear();
    if (whole_ && (!in.typed.empty() || in.key(VK_BACK) || (in.ctrl && in.key('V')))) { text_.clear(); whole_ = false; }
    if (!done) { textField(id, r, text_, "", 12); if (whole_) g.fill(px({r.x + 6, r.y + 5, g.textWidth(text_, 14) + 4, r.h - 10}), 0x50406fb4); }
    if (cancel) focus_.clear();
    else if (done) { focus_.clear(); if (whole_) return false; char* e; float n = strtof(text_.c_str(), &e); if (e != text_.c_str() && n == n) { n = std::clamp(n, lo, hi); bool c = n != v; v = n; return c; } }
    return false;
  }
  bool over = hover(r), changed = false;
  if (over && in.pressed) { hot_ = id; grab_ = in.x; grabbed_ = v; dragged_ = false; }
  if (held(id)) { if (std::fabs(in.x - grab_) > 3) dragged_ = true; if (dragged_) { float n = std::clamp(grabbed_ + (in.x - grab_) * per * (in.shift ? .1f : 1), lo, hi); changed = n != v; v = n; } }
  if (over && in.released && hot_ == id && !dragged_) { snprintf(b, sizeof b, "%g", double(std::round(v * 1000) / 1000)); text_ = b; whole_ = true; focus(id); }
  float lit = glow(id, over || held(id)); g.fill(px(r.inset(-lit)), mix(0xff7a4d22, 0xff3f6fb4, lit)); g.fill(px(r.inset(1.5f)), 0xfffff3d6);
  snprintf(b, sizeof b, format, double(v)); label(b, r.x + r.w / 2, r.y + r.h / 2, 13, INK, .5f);
  if (lit > 0) { grow(r, .8f + .2f * lit, lit); g.triangle({(r.x + 4) * s, (r.y + r.h / 2) * s}, {(r.x + 8) * s, (r.y + r.h / 2 - 3) * s}, {(r.x + 8) * s, (r.y + r.h / 2 + 3) * s}, INK); float x = r.x + r.w; g.triangle({(x - 4) * s, (r.y + r.h / 2) * s}, {(x - 8) * s, (r.y + r.h / 2 - 3) * s}, {(x - 8) * s, (r.y + r.h / 2 + 3) * s}, INK); g.pop(); }
  return changed;
}
void Ui::label(const std::string& t, float x, float y, float size, uint32_t c, float align) { g.text(t, x * s, y * s, size * s * .78f, c, align); }
void Ui::labelFit(const std::string& t, float x, float y, float maxW, float size, uint32_t c, float align) {
  auto width = [&](const std::string& q) { return g.textWidth(q, size * .78f); };
  if (width(t) <= maxW) return label(t, x, y, size, c, align);
  if (float all = width(t); all * .8f <= maxW) return label(t, x, y, size * maxW / all * .99f, c, align); // a little smaller reads better than cut off
  std::string q = t; while (!q.empty() && width(q + "..") > maxW) q.pop_back();
  label(q + "..", x, y, size, c, align);
}
bool Ui::link(const std::string& id, const std::string& t, float x, float y, float maxW, float size, uint32_t c, float align) {
  float wide = std::min(maxW, g.textWidth(t, size * .78f)), left = x - wide * align; Rect r{left - 3, y - size * .62f, wide + 6, size * 1.24f}; bool over = hover(r), click = false;
  if (over && in.pressed) hot_ = id; if (over && in.released && hot_ == id) { click = true; noise(Sound::Click); } point(id, over);
  State& a = state(id, false); ease(a.over, over, 16); spring(a, over && in.down && hot_ == id ? .95f : over ? 1.05f : 1); uint32_t now = mix(c, 0xff2f62c0, a.over); grow(r, a.x);
  g.fill(px({left + wide * (1 - a.over) / 2, y + size * .5f, wide * a.over, 1.5f}), fade(now, a.over)); g.fill(px({left, y + size * .5f, wide, 1}), fade(c, .45f * (1 - a.over)));
  labelFit(t, x, y, maxW, size, now, align); g.pop(); return click;
}
void Ui::scroll(const std::string& id, Rect r, const std::function<float(float)>& body) {
  float &at = scroll_[id], &now = shown_[id]; ease(now, at, 20);
  clip_ = r; clipped_ = true; Rect c = px(r); g.clip(&c);
  float full = body(r.y - now);
  g.clip(nullptr); clipped_ = false;
  float most = std::max(0.f, full - r.h);
  if (!blocked_ && r.has(in.x, in.y)) at -= in.wheel * 48;
  if (most > 0) {
    float bh = std::max(24.f, r.h * r.h / full), by = r.y + (r.h - bh) * now / most;
    Rect bar{r.x + r.w - 8, r.y, 8, r.h};
    if (hover(bar) && in.pressed) hot_ = id + "/bar";
    if (held(id + "/bar")) at = (in.y - r.y - bh / 2) / (r.h - bh) * most;
    float fat = glow(id + "/bar", hover(bar) || held(id + "/bar"));
    g.fill(px(bar), 0x30402010); g.fill(px({bar.x - 2 * fat, std::clamp(by, r.y, r.y + r.h - bh), 8 + 2 * fat, bh}), mix(0xff2a4a80, 0xff3f6fb4, fat));
  }
  at = std::clamp(at, 0.f, most);
}

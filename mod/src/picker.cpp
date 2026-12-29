// The colour control: a swatch that opens a window with everything to choose a colour with.
#include <cstring>
#include "colour.h"
#include "photo.h"
#include "ui.h"

namespace {
constexpr float WIDE = 274, TALL = 352;
constexpr uint32_t READY[] = {0xffffff, 0x808080, 0x000000, 0xd83a2c, 0xf08a3c, 0xffd860, 0x5cb848, 0x40b8d0, 0x2f5fd0, 0x9a50c8};
uint32_t inkOn(uint32_t c) { return float(c >> 16 & 255) * .3f + float(c >> 8 & 255) * .59f + float(c & 255) * .11f > 140 ? INK : WHITE; }
}

bool Ui::picking() const { return picker_.open && !hot_.compare(0, 5, "pick/"); }
bool Ui::covered() const { return picker_.open && (picker_.dropping || picker_.at.has(in.x, in.y) || picking()); }
void Ui::shut() {
  Picker& p = picker_; if (!p.open) return; p.open = p.dropping = p.taking = p.typing = p.closing = false; p.at = {}; if (!focus_.compare(0, 5, "pick/")) focus_.clear(); noise(Sound::Close);
  if (p.rgb == p.old) return; std::erase(recent, p.rgb); recent.insert(recent.begin(), p.rgb); if (recent.size() > 10) recent.resize(10); p.news = true;
}

bool Ui::colour(const std::string& id, Rect r, uint32_t& c) {
  Picker& p = picker_; bool mine = p.open && p.id == id, changed = false; uint32_t now = c & 0xffffff;
  if (mine && now != p.base) { p.hsv = toHsv(now, p.hsv); p.rgb = p.base = now; } // changed by something else, such as undo
  else if (mine && p.rgb != p.base) { now = p.base = p.rgb; c = (c & 0xff000000) | now; changed = true; }
  bool seen = !clipped_ || (r.y + r.h > clip_.y && r.y < clip_.y + clip_.h); if (mine && seen) { p.seen = frame_; p.from = r; }
  bool over = hover(r); if (over && in.pressed) hot_ = id;
  if (over && in.released && hot_ == id) { if (mine) shut(); else { shut(); bool news = p.news; p = {}; p.news = news; p.open = true; p.id = id; p.old = p.rgb = p.base = now; p.hsv = toHsv(now); p.seen = frame_; p.from = r; noise(Sound::Open); } mine = p.open; }
  point(id, over); State& a = state(id, mine); ease(a.over, over, 16); ease(a.on, mine, 14); spring(a, over && held(id) ? .97f : over ? 1.02f : 1);
  float come = arrived(r); if (come <= 0) return changed; grow(r, a.x * (.7f + .3f * outBack(come)), std::min(1.f, come * 2)); float lit = std::max(a.on, a.over * .7f), m = r.y + r.h / 2, e = r.x + r.w - 15; uint32_t ink = inkOn(now);
  g.fill(px(r.inset(-2 * a.on)), 0xff7a4d22); g.fill(px(r.inset(-2 * a.on)), fade(GOLD, lit)); g.fill(px(r.inset(2)), now | 0xff000000);
  label(hexOf(now), r.x + 12, m, 13, ink); g.triangle({(e - 5) * s, (m - 3) * s}, {(e + 5) * s, (m - 3) * s}, {e * s, (m + 4) * s}, ink); g.pop();
  if (over && !mine) tip("Click to choose a colour"); return changed;
}

bool Ui::picker() {
  Picker& p = picker_; if (p.open && (p.seen != frame_ || p.closing)) shut();
  bool cover = blocked_; blocked_ = false; if (p.open) { if (p.dropping) drop(); else pickerWindow(); } blocked_ = cover;
  bool news = p.news; p.news = false; return news;
}
void Ui::pickerWindow() {
  Picker& p = picker_; auto give = [&](uint32_t c) { p.hsv = toHsv(c, p.hsv); p.rgb = c; }; auto take = [&](Hsv n) { p.hsv = n; p.rgb = toRgb(n); };
  bool typed = p.typing; uint32_t whole;
  if (in.pressed && !p.at.has(in.x, in.y) && !p.from.has(in.x, in.y)) { // a click elsewhere closes it, and does nothing more to the level
    if (!over_) in.pressed = in.dbl = false;
    if (typed && readHex(p.hex, whole, true) && whole != p.rgb) { give(whole); p.typing = false; p.closing = true; } else shut(); // the colour gets to its owner first
    return;
  }
  if (!typed && in.key(VK_ESCAPE)) { std::erase(in.keys, VK_ESCAPE); return shut(); }
  float x = p.from.x - WIDE - 22; if (x < 6) x = std::min(p.from.x + p.from.w + 22, w() - WIDE - 6);
  p.at = {std::max(6.f, x), std::clamp(p.from.y + p.from.h / 2 - TALL * .4f, 54.f, 684 - TALL), WIDE, TALL};
  constexpr float SMALL = .6f; Vec2 middle{p.from.x + p.from.w / 2 - w() / 2, p.from.y + p.from.h / 2 - 360}; // it grows out of the swatch
  layer("picker", middle * (1 - SMALL), SMALL, [&] {
    panel(p.at); float x = p.at.x + 21, y = p.at.y + 28, wide = WIDE - 42;
    Rect q{x, y, wide - 32, 140}, hue{x + wide - 20, y, 20, 140}; auto frame = [&](Rect r, const char* id) { float lit = glow(id, held(id) || hover(r)); g.fill(px(r.inset(-2)), 0xff7a4d22); g.fill(px(r.inset(-2)), fade(GOLD, .8f * lit)); return lit; };
    auto hold = [&](const char* id, Rect r) { if (hover(r) && in.pressed) hot_ = id; return held(id); }; auto tick = [&](float a, float b) { if (int(a * 24) != int(b * 24)) noise(Sound::Hover, .8f + b * .6f, .8f); };
    if (hold("pick/square", q)) { Hsv n = p.hsv; n.s = std::clamp((in.x - q.x) / q.w, 0.f, 1.f); n.v = 1 - std::clamp((in.y - q.y) / q.h, 0.f, 1.f); tick(p.hsv.s, n.s); if (n.s != p.hsv.s || n.v != p.hsv.v) take(n); }
    if (hold("pick/hue", hue)) { Hsv n = p.hsv; n.h = std::clamp((in.y - hue.y) / hue.h, 0.f, 1.f); tick(p.hsv.h, n.h); if (n.h != p.hsv.h) take(n); }
    float lit = frame(q, "pick/square"); uint32_t pure = toRgb({p.hsv.h, 1, 1}) | 0xff000000; g.gradient(px(q), WHITE, pure, pure, WHITE); g.gradient(px(q), 0, 0, 0xff000000, 0xff000000);
    Vec2 at{(q.x + q.w * p.hsv.s) * s, (q.y + q.h * (1 - p.hsv.v)) * s}; float big = held("pick/square") ? 3 : lit; g.circle(at, (7.5f + big) * s, 0xff14233c); g.circle(at, (6 + big) * s, WHITE); g.circle(at, (4 + big) * s, p.rgb | 0xff000000);
    lit = frame(hue, "pick/hue"); for (int k = 0; k < 6; k++) { uint32_t a = toRgb({float(k) / 6, 1, 1}) | 0xff000000, b = toRgb({float(k + 1) / 6, 1, 1}) | 0xff000000; g.gradient(px({hue.x, hue.y + hue.h * float(k) / 6, hue.w, hue.h / 6}), a, a, b, b); }
    float t = hue.y + hue.h * p.hsv.h, o = 3 + 1.5f * lit; g.fill(px({hue.x - o, t - 4, hue.w + 2 * o, 8}), 0xff14233c); g.fill(px({hue.x - o + 1.5f, t - 2.5f, hue.w + 2 * o - 3, 5}), WHITE); g.fill(px({hue.x, t - 1.5f, hue.w, 3}), pure); y += 152;

    auto patch = [&](const std::string& id, Rect r, uint32_t c, const char* say) {
      bool over = hover(r); if (over && in.pressed) hot_ = id; point(id, over); bool hit = over && in.released && hot_ == id; State& a = state(id, false); ease(a.over, over, 16); if (hit) a.v += 5; spring(a, over && held(id) ? .88f : over ? 1.14f : 1);
      grow(r, a.x); g.fill(px(r), 0xff7a4d22); g.fill(px(r), fade(GOLD, a.over)); g.fill(px(r.inset(1.5f)), c | 0xff000000); g.pop(); if (over) tip(say ? say : hexOf(c)); if (hit) { give(c); noise(Sound::Click); }
    };
    patch("pick/old", {x + 48, y, 48, 28}, p.old, "How it was. Click to go back to it"); g.fill(px({x, y, 49.5f, 28}), 0xff7a4d22); g.fill(px({x + 1.5f, y + 1.5f, 48, 25}), p.rgb | 0xff000000); if (hover({x, y, 48, 28})) tip("The new colour");
    Rect box{x + 108, y, wide - 108, 28}; bool on = focused("pick/hex"); if (!on && !typed) p.hex = hexOf(p.rgb);
    if (on && p.all && (!in.typed.empty() || in.key(VK_BACK) || (in.ctrl && in.key('V')))) { p.hex.clear(); p.all = false; } // typing takes the place of the whole code
    if (textField("pick/hex", box, p.hex, "", 200)) { p.hex = tidyHex(p.hex); if (readHex(p.hex, whole, false)) give(whole); }
    bool stays = focused("pick/hex"); if (stays && !on) { p.all = true; if (!typed) p.before = p.rgb; }
    if (stays && p.all) g.fill(px({box.x + 6, box.y + 6, g.textWidth(p.hex, 14 * .78f) + 4, box.h - 12}), 0x503f6fb4);
    if (typed && !stays) { if (in.key(VK_ESCAPE)) give(p.before); else if (readHex(p.hex, whole, true)) give(whole); p.hex = hexOf(p.rgb); }
    p.typing = stays; if (on || typed) in.keys.clear(); if (hover(box) && !stays) tip("Type or paste a code like #FF8800"); y += 40;

    float step = (wide - 20) / 9; for (int k = 0; k < 10; k++) patch("pick/r" + std::to_string(k), {x + step * float(k), y, 20, 20}, READY[k], nullptr); y += 27;
    label("Recent", x, y + 6, 12, 0xff7a5030); y += 15; if (recent.empty()) label("Colours you choose will be kept here", x, y + 10, 12, 0xff9a7850);
    for (size_t k = 0; k < recent.size(); k++) patch("pick/n" + std::to_string(k), {x + step * float(k), y, 20, 20}, recent[k], nullptr); y += 30;
    Rect b{x, y, 154, 28}; if (button("pick/drop", b, "Take from level")) { p.dropping = true; p.taking = p.sampled = false; } if (hover(b)) tip("Then click a place in the level to use its colour");
    if (button("pick/done", {x + 162, y, wide - 162, 28}, "Done", true)) p.closing = true;
    return true;
  });
}

// Taking a colour from the game's picture.
void Ui::drop() {
  Picker& p = picker_; auto stop = [&](Sound n) { p.dropping = p.taking = false; noise(n); };
  if (in.key(VK_ESCAPE)) { std::erase(in.keys, VK_ESCAPE); return stop(Sound::Back); } if (in.rpressed || (in.pressed && over_)) return stop(Sound::Back);
  if (in.pressed && !p.taking) { p.taking = true; p.spot = {in.x, in.y}; p.waited = 0; } if (p.taking && (p.waited += dt) > 1) return stop(Sound::Bad);
  constexpr int N = Dropper::SIDE; constexpr float CELL = 9, SIZE = CELL * N; uint32_t c = p.pixels[N * N / 2]; bool show = p.sampled && !over_;
  std::string t = over_ ? "Click a place in the level   Esc: back" : "Click to take this colour   Esc: back"; float tw = g.textWidth(t, 13 * .78f) + 20, high = (show ? SIZE + 30 : 0) + 26, x = std::min(in.x + 20, w() - std::max(tw, SIZE) - 8), y = in.y - high - 16; if (y < 6) y = std::min(in.y + 24, 714 - high);
  if (show) {
    g.fill(px({x - 3, y - 3, SIZE + 6, SIZE + 30}), 0xff14233c); for (int k = 0; k < N * N; k++) g.fill(px({x + CELL * float(k % N), y + CELL * float(k / N), CELL, CELL}), p.pixels[k] | 0xff000000);
    float m = CELL * (N / 2); Rect one{x + m, y + m, CELL, CELL}; g.fill(px({one.x - 2, one.y - 2, CELL + 4, 2}), WHITE); g.fill(px({one.x - 2, one.y + CELL, CELL + 4, 2}), WHITE); g.fill(px({one.x - 2, one.y, 2, CELL}), WHITE); g.fill(px({one.x + CELL, one.y, 2, CELL}), WHITE);
    g.fill(px({x, y + SIZE + 3, SIZE, 21}), c | 0xff000000); label(hexOf(c), x + SIZE / 2, y + SIZE + 13.5f, 13, inkOn(c), .5f); y += SIZE + 30;
  }
  g.fill(px({x - 3, y, tw, 26}), 0xf0162a48); label(t, x + 7, y + 13, 13, WHITE);
}
Vec2 Ui::dropAt() const { return (picker_.taking ? picker_.spot : Vec2{in.x, in.y}) * s; }
void Ui::dropped(int x, int y, const uint32_t* pixels) {
  Picker& p = picker_; if (!p.dropping) return; static_assert(sizeof p.pixels == sizeof(Dropper::pixels)); memcpy(p.pixels, pixels, sizeof p.pixels); p.sampled = true;
  if (!p.taking || x != int(p.spot.x * s) || y != int(p.spot.y * s)) return;
  uint32_t c = p.pixels[Dropper::SIDE * Dropper::SIDE / 2] & 0xffffff; p.hsv = toHsv(c, p.hsv); p.rgb = c; p.dropping = p.taking = false; ring(p.spot.x, p.spot.y, c | 0xff000000); noise(Sound::Place);
}

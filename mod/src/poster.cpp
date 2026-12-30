#include "poster.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float SIDE = 512;
Outline box(Vec2 c, Vec2 half) { return {{c.x - half.x, c.y - half.y}, {c.x + half.x, c.y - half.y}, {c.x + half.x, c.y + half.y}, {c.x - half.x, c.y + half.y}}; }
}

Canvas fromPixels(const std::vector<uint32_t>& p, int w, int h) {
  if (w <= 0 || h <= 0 || p.size() < size_t(w) * h) return {}; Canvas c(w, h);
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const uint32_t v = p[size_t(y) * w + x]; c.at(x, y) = {float(v >> 16 & 255) / 255, float(v >> 8 & 255) / 255, float(v & 255) / 255, 1}; }
  return c;
}
Canvas paintPoster(const Canvas& photo, const Canvas& skull, int hard) {
  Canvas out{int(SIDE), int(SIDE)}; const bool shows = photo.width() > 0 && photo.height() > 0; const float w = float(photo.width()), h = float(photo.height());
  // behind it the same picture again, large, out of focus and dark
  out.fill({box({SIDE / 2, SIDE / 2}, {SIDE / 2, SIDE / 2})}, [](Vec2 p) { const float t = p.y / SIDE; return Colour{.20f - .10f * t, .30f - .16f * t, .46f - .22f * t}; });
  if (shows) {
    Canvas tiny(16, 16); const float part = std::min(w, h); tiny.draw(photo, {(w - part) / 2, (h - part) / 2}, {(w + part) / 2, (h + part) / 2}, {{8, 8}, {16 / part, 16 / part}}); for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) if (Colour& c = tiny.at(x, y); c.a > 0) c = {c.r / c.a, c.g / c.a, c.b / c.a, 1};
    out.draw(tiny, {0, 0}, {16, 16}, {{SIDE / 2, SIDE / 2}, {SIDE / 16, SIDE / 16}}); out.recolour([](Colour c, Vec2) { return Colour{c.r * .5f, c.g * .5f, c.b * .55f, 1}; });
  }
  // the picture, with a golden edge
  const Vec2 at{SIDE / 2, 214}, half{204, 114.75f}; Canvas plate{int(SIDE), int(SIDE)}; plate.fill({box(at, half + Vec2{7, 7})}, [&](Vec2 p) { const float t = (p.y - at.y) / half.y * .5f + .5f; return Colour{.98f - .28f * t, .80f - .34f * t, .32f - .18f * t}; });
  out.over(plate.grown(2, 12, {0, 0, 0, .55f}), 0, 5); out.over(plate);
  if (shows) { const float k = std::max(half.x * 2 / w, half.y * 2 / h); const Vec2 seen{half.x / k, half.y / k}, mid{w / 2, h / 2}; out.draw(photo, mid - seen, mid + seen, {at, {k, k}}); }
  else out.fill({box(at, half)}, [&](Vec2 p) { const float t = (p.y - at.y) / half.y * .5f + .5f; return Colour{.45f + .3f * t, .68f + .14f * t, .88f - .06f * t}; });
  // how hard it is
  if (hard > 0 && skull.width() > 0) for (int k = 0; k < 5; k++) {
    constexpr float SIZE = 66, GAP = 74; Canvas one{int(SIDE), int(SIDE)}; const Vec2 all{float(skull.width()), float(skull.height())}; one.draw(skull, {0, 0}, all, {{SIDE / 2 + (float(k) - 2) * GAP, 400}, {SIZE / all.x, SIZE / all.y}});
    if (k >= hard) one.recolour([](Colour c, Vec2) { return Colour{.05f, .05f, .08f, c.a * .5f}; }); else out.over(one.grown(1, 6, {0, 0, 0, .6f}), 0, 3); out.over(one);
  }
  return out;
}

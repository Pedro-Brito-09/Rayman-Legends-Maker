#include "canvas.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
uint32_t le(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }
Colour mix(Colour a, Colour b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t}; }
Colour times(Colour c, float f) { return {c.r * f, c.g * f, c.b * f, c.a * f}; }
Colour on(Colour top, Colour under) { float k = 1 - top.a; return {top.r + under.r * k, top.g + under.g * k, top.b + under.b * k, top.a + under.a * k}; }
Colour from565(unsigned v) { return {float(v >> 11) / 31, float(v >> 5 & 63) / 63, float(v & 31) / 31}; }
unsigned to565(Colour c) { auto q = [](float v, int n) { return unsigned(std::clamp(v, 0.f, 1.f) * n + .5f); }; return q(c.r, 31) << 11 | q(c.g, 63) << 5 | q(c.b, 31); }
float apart(Colour a, Colour b) { float r = a.r - b.r, g = a.g - b.g, l = a.b - b.b; return r * r * .9f + g * g * 1.6f + l * l * .5f; }

/** One 4x4 block. Colours here are not multiplied by their alpha. */
void block(const Colour* c, uint8_t* out) {
  float low = 1, high = 0; for (int i = 0; i < 16; i++) { low = std::min(low, c[i].a); high = std::max(high, c[i].a); }
  int a0 = int(high * 255 + .5f), a1 = int(low * 255 + .5f); out[0] = uint8_t(a0); out[1] = uint8_t(a1); uint64_t bits = 0;
  if (a0 > a1) for (int i = 0; i < 16; i++) { int step = int((a0 - c[i].a * 255) * 7 / float(a0 - a1) + .5f); step = std::clamp(step, 0, 7); bits |= uint64_t(step == 0 ? 0 : step == 7 ? 1 : step + 1) << (3 * i); }
  for (int i = 0; i < 6; i++) out[2 + i] = uint8_t(bits >> (8 * i));
  Colour a = c[0], b = c[0]; float far_ = -1; // the two colours furthest apart are the ends
  for (int i = 0; i < 16; i++) for (int j = 0; j < i; j++) if (float d = apart(c[i], c[j]) * std::min(c[i].a + .1f, c[j].a + .1f); d > far_) { far_ = d; a = c[i]; b = c[j]; }
  unsigned p = to565(mix(a, b, .04f)), q = to565(mix(b, a, .04f)); if (p < q) std::swap(p, q); Colour u = from565(p), v = from565(q), four[4] = {u, v, mix(u, v, 1 / 3.f), mix(u, v, 2 / 3.f)}; uint32_t pick = 0;
  if (p != q) for (int i = 0; i < 16; i++) { int best = 0; for (int k = 1; k < 4; k++) if (apart(c[i], four[k]) < apart(c[i], four[best])) best = k; pick |= uint32_t(best) << (2 * i); }
  uint8_t r[8] = {uint8_t(p), uint8_t(p >> 8), uint8_t(q), uint8_t(q >> 8), uint8_t(pick), uint8_t(pick >> 8), uint8_t(pick >> 16), uint8_t(pick >> 24)}; memcpy(out + 8, r, 8);
}
}

bool Canvas::read(const Bytes& b) {
  size_t o = 0; while (o + 128 < b.size() && o < 512 && memcmp(&b[o], "DDS ", 4)) o++;
  if (o + 128 >= b.size() || memcmp(&b[o], "DDS ", 4)) return false;
  int h = int(le(&b[o + 12])), w = int(le(&b[o + 16])), kind = b[o + 87] - '0'; if (memcmp(&b[o + 84], "DXT", 3) || (kind != 1 && kind != 3 && kind != 5) || w < 4 || h < 4 || w > 4096 || h > 4096 || w % 4 || h % 4) return false;
  size_t each = kind == 1 ? 8 : 16; if (o + 128 + size_t(w) * h / 16 * each > b.size()) return false;
  *this = Canvas(w, h); const uint8_t* p = &b[o + 128];
  for (int y = 0; y < h; y += 4) for (int x = 0; x < w; x += 4, p += each) {
    float alpha[16]; std::fill(alpha, alpha + 16, 1.f); const uint8_t* c = p + each - 8;
    if (kind == 3) for (int i = 0; i < 16; i++) alpha[i] = float(p[i / 2] >> (i % 2 * 4) & 15) / 15;
    if (kind == 5) { float t[8] = {float(p[0]), float(p[1])}; for (int i = 1; i < 7; i++) t[i + 1] = p[0] > p[1] ? float((7 - i) * p[0] + i * p[1]) / 7 : i < 5 ? float((5 - i) * p[0] + i * p[1]) / 5 : i == 5 ? 0.f : 255.f; uint64_t bits = 0; for (int i = 0; i < 6; i++) bits |= uint64_t(p[2 + i]) << (8 * i); for (int i = 0; i < 16; i++) alpha[i] = t[bits >> (3 * i) & 7] / 255; }
    unsigned u = c[0] | c[1] << 8, v = c[2] | c[3] << 8; uint32_t pick = le(c + 4); bool clear = kind == 1 && u <= v; Colour f = from565(u), g = from565(v), four[4] = {f, g, clear ? mix(f, g, .5f) : mix(f, g, 1 / 3.f), clear ? Colour{0, 0, 0, 0} : mix(f, g, 2 / 3.f)};
    for (int i = 0; i < 16; i++) at(x + i % 4, y + i / 4) = times(four[pick >> (2 * i) & 3], alpha[i]);
  }
  return true;
}

Canvas Canvas::sized(int w, int h) const {
  auto weigh = [](int from, int to) { std::vector<std::vector<std::pair<int, float>>> all(static_cast<size_t>(to)); const double k = double(from) / to, r = std::max(1., k); for (int n = 0; n < to; n++) { const double c = (n + .5) * k - .5; double sum = 0; auto& l = all[size_t(n)]; for (int q = int(std::ceil(c - r)); q <= int(std::floor(c + r)); q++) if (const double v = 1 - std::fabs(q - c) / r; v > 0) { l.push_back({std::clamp(q, 0, from - 1), float(v)}); sum += v; } for (auto& e : l) e.second = float(e.second / sum); } return all; };
  auto add = [](Colour& to, const Colour& c, float v) { to.r += c.r * v; to.g += c.g * v; to.b += c.b * v; to.a += c.a * v; }; const auto across = weigh(w_, w), down = weigh(h_, h); Canvas mid(w, h_), out(w, h);
  for (int y = 0; y < h_; y++) for (int x = 0; x < w; x++) for (auto& [q, v] : across[size_t(x)]) add(mid.at(x, y), at(q, y), v); for (int y = 0; y < h; y++) for (auto& [q, v] : down[size_t(y)]) for (int x = 0; x < w; x++) add(out.at(x, y), mid.at(x, q), v); return out;
}
Bytes Canvas::cook(bool alone) const {
  Canvas now = *this; Bytes data(128); int levels = 0;
  for (;; levels++) {
    if (alone && now.w_ >= 8 && now.h_ >= 8) { auto part = [](Colour& p, Colour& q) { if (std::min(p.a, q.a) < .5f) p = q = {0, 0, 0, 0}; }; for (int y = 0; y < now.h_; y++) part(now.at(0, y), now.at(now.w_ - 1, y)); for (int x = 0; x < now.w_; x++) part(now.at(x, 0), now.at(x, now.h_ - 1)); }
    // see-through places take the colour next to them, or edges get a dark rim when the game smooths them
    std::vector<Colour> flat(now.px_.size()); std::vector<char> known(flat.size());
    for (size_t i = 0; i < flat.size(); i++) if (float a = now.px_[i].a; a > .02f) { flat[i] = times(now.px_[i], 1 / a); flat[i].a = a; known[i] = 1; } else flat[i] = {0, 0, 0, a};
    for (int pass = 0; pass < 8; pass++) { auto was = known; for (int y = 0; y < now.h_; y++) for (int x = 0; x < now.w_; x++) { size_t i = size_t(y) * now.w_ + x; if (was[i]) continue; Colour s{0, 0, 0, 0}; int n = 0; for (int j = std::max(0, y - 1); j <= std::min(now.h_ - 1, y + 1); j++) for (int k = std::max(0, x - 1); k <= std::min(now.w_ - 1, x + 1); k++) if (size_t q = size_t(j) * now.w_ + k; was[q]) { s.r += flat[q].r; s.g += flat[q].g; s.b += flat[q].b; n++; } if (n) { flat[i] = {s.r / n, s.g / n, s.b / n, flat[i].a}; known[i] = 1; } } }
    for (int y = 0; y < now.h_; y += 4) for (int x = 0; x < now.w_; x += 4) { Colour c[16]; for (int i = 0; i < 16; i++) c[i] = flat[size_t(std::min(now.h_ - 1, y + i / 4)) * now.w_ + std::min(now.w_ - 1, x + i % 4)]; size_t n = data.size(); data.resize(n + 16); block(c, &data[n]); }
    if (now.w_ == 1 && now.h_ == 1) { levels++; break; }
    Canvas half(std::max(1, now.w_ / 2), std::max(1, now.h_ / 2)); int sx = now.w_ / half.w_, sy = now.h_ / half.h_;
    for (int y = 0; y < half.h_; y++) for (int x = 0; x < half.w_; x++) { Colour s{0, 0, 0, 0}; for (int j = 0; j < sy; j++) for (int k = 0; k < sx; k++) { Colour c = now.at(x * sx + k, y * sy + j); s = {s.r + c.r, s.g + c.g, s.b + c.b, s.a + c.a}; } half.at(x, y) = times(s, 1.f / float(sx * sy)); }
    now = std::move(half);
  }
  auto put = [](Bytes& b, size_t p, uint32_t v) { for (int i = 0; i < 4; i++) b[p + i] = uint8_t(v >> (8 * i)); }; auto big = [](Bytes& b, size_t p, uint32_t v, int n = 4) { for (int i = 0; i < n; i++) b[p + i] = uint8_t(v >> (8 * (n - 1 - i))); };
  memcpy(&data[0], "DDS ", 4); uint32_t head[] = {124, 0xa1007, uint32_t(h_), uint32_t(w_), uint32_t(w_ * h_), 1, uint32_t(levels)}; for (int i = 0; i < 7; i++) put(data, 4 + 4 * i, head[i]);
  put(data, 76, 32); put(data, 80, 4); memcpy(&data[84], "DXT5", 4); put(data, 108, 0x401008);
  Bytes out(0x34); big(out, 0, 13); memcpy(&out[4], "TEX", 3); big(out, 8, 0x34); big(out, 12, uint32_t(data.size())); big(out, 16, uint32_t(w_), 2); big(out, 18, uint32_t(h_), 2); big(out, 20, 1, 2); out[22] = 0x18; out[23] = 1; big(out, 24, uint32_t(data.size())); big(out, 32, 0x10000); big(out, 44, 0xcccc); big(out, 48, 0x10203);
  out.insert(out.end(), data.begin(), data.end()); return out;
}

Colour Canvas::smooth(float x, float y) const {
  x -= .5f; y -= .5f; int i = int(std::floor(x)), j = int(std::floor(y)); auto p = [&](int a, int b) { return at(std::clamp(a, 0, w_ - 1), std::clamp(b, 0, h_ - 1)); };
  return mix(mix(p(i, j), p(i + 1, j), x - i), mix(p(i, j + 1), p(i + 1, j + 1), x - i), y - j);
}
void Canvas::draw(const Canvas& from, Vec2 low, Vec2 high, const Place& to) {
  Vec2 mid = (low + high) * .5f, half = (high - low) * .5f; float c = std::cos(to.angle), s = std::sin(to.angle), sx = std::fabs(to.scale.x), sy = std::fabs(to.scale.y);
  float ex = std::fabs(c) * half.x * sx + std::fabs(s) * half.y * sy + 1, ey = std::fabs(s) * half.x * sx + std::fabs(c) * half.y * sy + 1; int n = std::clamp(int(std::ceil(1 / std::min(sx, sy))) + 1, 2, 6);
  for (int y = std::max(0, int(to.centre.y - ey)); y < std::min(h_, int(to.centre.y + ey) + 1); y++) for (int x = std::max(0, int(to.centre.x - ex)); x < std::min(w_, int(to.centre.x + ex) + 1); x++) {
    Colour sum{0, 0, 0, 0};
    for (int k = 0; k < n * n; k++) { float dx = x + (k % n + .5f) / n - to.centre.x, dy = y + (k / n + .5f) / n - to.centre.y, u = (dx * c + dy * s) / to.scale.x, v = (dy * c - dx * s) / to.scale.y; if (std::fabs(u) > half.x || std::fabs(v) > half.y) continue; Colour q = from.smooth(mid.x + u, mid.y + v); sum = {sum.r + q.r, sum.g + q.g, sum.b + q.b, sum.a + q.a}; }
    if (sum.a > 0) at(x, y) = on(times(sum, to.alpha / float(n * n)), at(x, y));
  }
}
/** How much of each pixel the outlines cover. */
std::vector<float> Canvas::covered(const std::vector<Outline>& shape) const {
  constexpr int N = 4; std::vector<float> out(px_.size()); std::vector<char> row(size_t(w_) * N);
  for (int y = 0; y < h_ * N; y++) {
    std::fill(row.begin(), row.end(), 0); float at = (y + .5f) / N; bool any = false;
    for (auto& o : shape) { std::vector<float> xs; for (size_t i = 0; i < o.size(); i++) { Vec2 a = o[i], b = o[(i + 1) % o.size()]; if ((a.y <= at) != (b.y <= at)) xs.push_back(a.x + (b.x - a.x) * (at - a.y) / (b.y - a.y)); } std::sort(xs.begin(), xs.end());
      for (size_t i = 0; i + 1 < xs.size(); i += 2) for (int x = std::max(0, int(std::ceil(xs[i] * N - .5f))); x < w_ * N && x + .5f < xs[i + 1] * N; x++) row[size_t(x)] = 1, any = true; }
    if (any) for (int x = 0; x < w_ * N; x++) out[size_t(y / N) * w_ + x / N] += float(row[size_t(x)]) / (N * N);
  }
  return out;
}
void Canvas::fill(const std::vector<Outline>& shape, const std::function<Colour(Vec2)>& colour) {
  auto in = covered(shape); for (int y = 0; y < h_; y++) for (int x = 0; x < w_; x++) if (float k = in[size_t(y) * w_ + x]; k > 0) { Colour c = colour({x + .5f, y + .5f}); float a = c.a * k; at(x, y) = on({c.r * a, c.g * a, c.b * a, a}, at(x, y)); }
}
void Canvas::cut(const std::vector<Outline>& shape) { auto in = covered(shape); for (size_t i = 0; i < px_.size(); i++) px_[i] = times(px_[i], in[i]); }
void Canvas::recolour(const std::function<Colour(Colour, Vec2)>& f) { for (int y = 0; y < h_; y++) for (int x = 0; x < w_; x++) { Colour& c = at(x, y); if (c.a <= 0) continue; Colour q = times(c, 1 / c.a); q.a = c.a; q = f(q, {x + .5f, y + .5f}); c = {q.r * q.a, q.g * q.a, q.b * q.a, q.a}; } }

Canvas Canvas::grown(float by, float soft, Colour c) const {
  // squared distance to the nearest solid pixel, one direction after the other
  const float FAR = 1e9f; std::vector<float> d(px_.size()); for (size_t i = 0; i < d.size(); i++) d[i] = px_[i].a > .5f ? 0 : FAR; int reach = int(std::ceil(by + soft)) + 1;
  std::vector<float> e(d.size(), FAR); for (int y = 0; y < h_; y++) for (int x = 0; x < w_; x++) for (int k = std::max(0, x - reach); k <= std::min(w_ - 1, x + reach); k++) e[size_t(y) * w_ + x] = std::min(e[size_t(y) * w_ + x], d[size_t(y) * w_ + k] + float((k - x) * (k - x)));
  Canvas out(w_, h_); for (int y = 0; y < h_; y++) for (int x = 0; x < w_; x++) { float m = FAR; for (int k = std::max(0, y - reach); k <= std::min(h_ - 1, y + reach); k++) m = std::min(m, e[size_t(k) * w_ + x] + float((k - y) * (k - y))); float t = std::clamp((by + soft - std::sqrt(m)) / std::max(soft, 1.f), 0.f, 1.f), a = c.a * t * t * (3 - 2 * t); out.at(x, y) = {c.r * a, c.g * a, c.b * a, a}; }
  return out;
}
void Canvas::over(const Canvas& top, int dx, int dy) { for (int y = std::max(0, dy); y < std::min(h_, top.h_ + dy); y++) for (int x = std::max(0, dx); x < std::min(w_, top.w_ + dx); x++) at(x, y) = on(top.at(x - dx, y - dy), at(x, y)); }

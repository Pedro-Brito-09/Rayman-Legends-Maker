#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
struct Vec2 {
  float x = 0, y = 0;
  Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
  Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
  Vec2 operator*(float k) const { return {x * k, y * k}; }
  bool operator==(const Vec2&) const = default;
  float length() const { return std::sqrt(x * x + y * y); }
  Vec2 turned(float a) const { float c = std::cos(a), s = std::sin(a); return {x * c - y * s, x * s + y * c}; }
};
/** The game draws nothing inside of ground when corners far from each other lie on exactly one line, such as the feet of two bumps. Up to 2 mm apart is enough for it. `at(k)` is the place of corner k, of `n` without the one that closes the shape. */
template <class At> void offLine(size_t n, At at) {
  bool any = false; for (size_t a = 0; a < n && !any; a++) { const Vec2 p = at(a), d = at((a + 1) % n) - p; const float l = d.length(); if (l < .01f) continue; for (size_t k = 0; k + 2 < n && !any; k++) { const Vec2 q = at((a + 2 + k) % n) - p; any = std::fabs(d.x * q.y - d.y * q.x) / l < .0005f; } }
  if (any) for (size_t k = 0; k < n; k++) { const uint32_t h = uint32_t(k + 1) * 2654435761u; at(k).x += float(int(h >> 21) - 1024) * 2e-6f; at(k).y += float(int(h >> 10 & 2047) - 1024) * 2e-6f; }
}
struct Rect { float x, y, w, h; bool has(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; } Rect inset(float d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; } };

/** A place where a song starts: the thing that starts it, the thing that holds the set it is from, and half its size. */
struct SongSpot { std::string name, set; Vec2 half; unsigned tune = 0; float loud = 0; unsigned once = 0; }; // with a tune, that one plays in place of what the trigger asks for

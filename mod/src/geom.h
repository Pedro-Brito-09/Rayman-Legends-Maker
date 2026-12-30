#pragma once
#include <cmath>
#include <string>
struct Vec2 {
  float x = 0, y = 0;
  Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
  Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
  Vec2 operator*(float k) const { return {x * k, y * k}; }
  bool operator==(const Vec2&) const = default;
  float length() const { return std::sqrt(x * x + y * y); }
  Vec2 turned(float a) const { float c = std::cos(a), s = std::sin(a); return {x * c - y * s, x * s + y * c}; }
};
struct Rect { float x, y, w, h; bool has(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; } Rect inset(float d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; } };

/** A place where a song starts: the thing that starts it, the thing that holds the set it is from, and half its size. */
struct SongSpot { std::string name, set; Vec2 half; unsigned tune = 0; float loud = 0; unsigned once = 0; }; // with a tune, that one plays in place of what the trigger asks for

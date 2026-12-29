// Colours as people pick them: hue, how strong and how bright. And the #RRGGBB way of writing them.
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

/** All 0 to 1. A hue of 1 is red again. */
struct Hsv { float h = 0, s = 0, v = 0; };

inline uint32_t toRgb(Hsv c) {
  float h = c.h * 6; int part = int(h); float f = h - float(part), p = c.v * (1 - c.s), q = c.v * (1 - c.s * f), t = c.v * (1 - c.s * (1 - f)), r, g, b;
  switch (part % 6) { case 0: r = c.v; g = t; b = p; break; case 1: r = q; g = c.v; b = p; break; case 2: r = p; g = c.v; b = t; break; case 3: r = p; g = q; b = c.v; break; case 4: r = t; g = p; b = c.v; break; default: r = c.v; g = p; b = q; }
  auto byte = [](float x) { return uint32_t(std::clamp(x, 0.f, 1.f) * 255 + .5f); }; return byte(r) << 16 | byte(g) << 8 | byte(b);
}
/** Grey has no hue and black has no strength either; those stay as they were in `keep`. */
inline Hsv toHsv(uint32_t c, Hsv keep = {}) {
  float r = float(c >> 16 & 255) / 255, g = float(c >> 8 & 255) / 255, b = float(c & 255) / 255, hi = std::max({r, g, b}), d = hi - std::min({r, g, b});
  if (hi <= 0) return {keep.h, keep.s, 0}; if (d <= 0) return {keep.h, 0, hi};
  float h = hi == r ? (g - b) / d : hi == g ? 2 + (b - r) / d : 4 + (r - g) / d; if (h < 0) h += 6; h /= 6;
  return {h == 0 && keep.h == 1 ? 1.f : h, d / hi, hi}; // both ends of the strip are red
}
inline std::string hexOf(uint32_t c) { char b[8]; snprintf(b, 8, "#%06X", unsigned(c & 0xffffff)); return b; }
/** What was typed or pasted, down to "#" and at most six digits. */
inline std::string tidyHex(std::string s) {
  auto digit = [](char c) { return isxdigit(uint8_t(c)) != 0; };
  if (size_t at = s.rfind('#'); at != s.npos) s.erase(0, at + 1);
  else for (size_t k = 0, run = 0; k < s.size(); k++) { run = digit(s[k]) ? run + 1 : 0; if (run == 6) { s = s.substr(k - 5, 6); break; } } // a code somewhere in a sentence
  std::string o = "#"; for (char c : s) if (digit(c) && o.size() < 7) o += char(toupper(uint8_t(c))); return o;
}
/** `brief` also takes the three-digit way, #F80 for #FF8800. */
inline bool readHex(const std::string& text, uint32_t& c, bool brief) {
  std::string s = tidyHex(text).substr(1); if (brief && s.size() == 3) s = {s[0], s[0], s[1], s[1], s[2], s[2]};
  if (s.size() != 6) return false; c = uint32_t(std::stoul(s, nullptr, 16)); return true;
}

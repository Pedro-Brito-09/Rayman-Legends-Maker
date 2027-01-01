// What a made object does: the pictures it shows one after the other, and how it moves. Both are written as short texts, which pictures.mjs reads the same way.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

/** Pictures that stand in rows on one sheet: "8 4x2 12" or "8 4x2 12 back". Eight of them, four across and two down, twelve a second, and back again. */
struct Strip {
  static constexpr int MOST = 64, SIDE = 16, FAST = 30;
  int count = 1, across = 1, down = 1, rate = 12; bool back = false;
  bool on() const { return count > 1; }
  bool right() const { return count >= 2 && count <= MOST && across >= 1 && across <= SIDE && down >= 1 && down <= SIDE && count <= across * down && rate >= 1 && rate <= FAST; }
  std::string text() const { return on() ? std::to_string(count) + " " + std::to_string(across) + "x" + std::to_string(down) + " " + std::to_string(rate) + (back ? " back" : "") : ""; }
  /** Which one shows after so many seconds. */
  int at(double seconds) const { if (!on()) return 0; const long long n = (long long)std::floor(std::max(0., seconds) * rate + 1e-4); if (!back || count < 3) return int(n % count); const int k = int(n % (2 * count - 2)); return k < count ? k : 2 * count - 2 - k; }
  /** A single picture if the text is none of these. */
  static Strip of(const std::string& t) { Strip f; char end[8] = ""; int used = 0; const int n = t.size() > 24 ? 0 : sscanf(t.c_str(), "%2d %2dx%2d %2d%n", &f.count, &f.across, &f.down, &f.rate, &used); if (n == 4) snprintf(end, sizeof end, "%s", t.c_str() + used); f.back = !std::string(end).compare(" back"); return n == 4 && f.right() && f.text() == t ? f : Strip{}; }
  bool operator==(const Strip&) const = default;
};
/** Ground with edges, all on one sheet: "512x256 1.5 900 50". At its left are the strips for the top, the right wall, the left wall and the bottom, each 512 by 256 points and one and a half metres high,
 *  then the eight corners in two columns of squares as high as a strip. Right of them is what is inside, 900 points high. Players stand at 50 hundredths of a strip, from its inner side. */
struct Edge {
  static constexpr int LONG_ = 2048, HIGH = 512; int w = 0, h = 0; float tall = 1.5f; int fill = 0, feet = 50;
  bool on() const { return w > 0; }
  bool right() const { return w >= 16 && w <= LONG_ && h >= 16 && h <= HIGH && tall >= .2f && tall <= 8 && fill >= 1 && fill <= 8192 && feet >= 0 && feet <= 100; }
  int left() const { return std::max(w, 2 * h); }
  /** Whether a picture of this size can hold all of it. */
  bool fits(int across, int down) const { return across > left() && down >= std::max(8 * h, fill); }
  std::string text() const { if (!on()) return ""; const int t = int(std::lround(tall * 10)); return std::to_string(w) + "x" + std::to_string(h) + " " + std::to_string(t / 10) + (t % 10 ? "." + std::to_string(t % 10) : "") + " " + std::to_string(fill) + " " + std::to_string(feet); }
  /** Plain ground if the text is none of these. */
  static Edge of(const std::string& t) { Edge e; return t.size() <= 32 && sscanf(t.c_str(), "%4dx%3d %3f %4d %3d", &e.w, &e.h, &e.tall, &e.fill, &e.feet) == 5 && e.right() && e.text() == t ? e : Edge{}; }
  bool operator==(const Edge&) const = default;
};
/** "line 4,0 2": four to the right in two seconds, and back. "circle 3 4": round a point three to the right. "spin 3": once round. "swing 20 2": twenty degrees to each side. */
struct Moving {
  enum Kind { None, Line, Circle, Spin, Swing }; int kind = None; float x = 4, y = 0, seconds = 2;
  static constexpr const char* NAMES[] = {"", "line", "circle", "spin", "swing"};
  bool right() const { return kind >= None && kind <= Swing && seconds >= .1f && seconds <= 60 && std::fabs(x) <= 50 && std::fabs(y) <= 50 && (kind != Line || x || y) && ((kind != Circle && kind != Swing) || x >= .1f); }
  static std::string number(float v) { const long n = std::lround(v * 10); char b[16]; snprintf(b, sizeof b, n % 10 ? "%s%ld.%ld" : "%s%ld", n < 0 ? "-" : "", labs(n) / 10, labs(n) % 10); return b; }
  std::string text() const { if (kind == None) return ""; std::string t = std::string(NAMES[kind]) + " "; if (kind == Line) t += number(x) + "," + number(y) + " "; else if (kind != Spin) t += number(x) + " "; return t + number(seconds); }
  static Moving of(const std::string& t) {
    Moving m; if (t.size() > 32) return {}; for (int k = Line; k <= Swing; k++) if (t.starts_with(std::string(NAMES[k]) + " ")) { m.kind = k; const char* p = t.c_str() + std::string(NAMES[k]).size() + 1; char* e; auto next = [&](float& v) { v = strtof(p, &e); p = *e ? e + 1 : e; }; if (k != Spin) next(m.x); if (k == Line) next(m.y); next(m.seconds); break; }
    return m.kind && m.right() && m.text() == t ? m : Moving{};
  }
  bool operator==(const Moving&) const = default;
};
/** What players do to it: "break 3 lums 5 effect 5 sound 48" goes to pieces at the third hit, "collect lums 1" is picked up, "hit shake" answers each hit. Effect and sound are numbers of effects.h. */
struct Deed {
  enum Kind { None, Break, Collect, Hit }; int kind = None, hits = 1, how = 0, lums = 0, effect = 0, sound = 0;
  static constexpr int TOUGH = 9, RICH = 100, WAYS = 4; static constexpr const char *WAY[WAYS] = {"shake", "hop", "grow", "spin"};
  bool right() const { return kind >= None && kind <= Hit && hits >= 1 && hits <= TOUGH && how >= 0 && how < WAYS && lums >= 0 && lums <= (kind == Hit ? 0 : RICH) && effect >= 0 && effect < 1000 && sound >= 0 && sound < 1000; }
  std::string text() const { if (!kind) return ""; std::string t = kind == Break ? "break " + std::to_string(hits) : kind == Collect ? "collect" : std::string("hit ") + WAY[how]; for (auto& [name, n] : {std::pair{" lums ", lums}, {" effect ", effect}, {" sound ", sound}}) if (n) t += name + std::to_string(n); return t; }
  static Deed of(const std::string& t) {
    Deed d; if (t.size() > 48) return {}; size_t at = 0; auto word = [&] { const size_t end = std::min(t.find(' ', at), t.size()); std::string w = t.substr(at, end - at); at = std::min(end + 1, t.size()); return w; }; auto number = [&] { const std::string w = word(); return w.size() > 3 ? -1 : atoi(w.c_str()); };
    const std::string first = word(); if (first == "break") d.kind = Break, d.hits = number(); else if (first == "collect") d.kind = Collect; else if (first == "hit") { d.kind = Hit; const std::string w = word(); for (int k = 0; k < WAYS; k++) if (w == WAY[k]) d.how = k; }
    while (at < t.size()) { const std::string w = word(); const int n = number(); if (w == "lums") d.lums = n; else if (w == "effect") d.effect = n; else if (w == "sound") d.sound = n; else return {}; }
    return d.kind && d.right() && d.text() == t ? d : Deed{}; // one way to write each, so that what is read is what is meant
  }
  bool operator==(const Deed&) const = default;
};

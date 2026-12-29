// Runs recordings through the file and back, and feeds the reader damaged files. With a file: how small it gets.
#include "../src/replay.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <chrono>
static bool same(const Replay& a, const Replay& b) {
  if (a.ms != b.ms || a.tracks.size() != b.tracks.size()) return false;
  for (size_t t = 0; t < a.tracks.size(); t++) { auto &x = a.tracks[t], &y = b.tracks[t]; if (x.costume != y.costume || x.start != y.start || x.knobs != y.knobs || x.poses.size() != y.poses.size()) return false;
    for (size_t k = 0; k < x.poses.size(); k++) { auto &p = x.poses[k], &q = y.poses[k]; if (p.x != q.x || p.y != q.y || p.z != q.z || p.angle != q.angle || p.sx != q.sx || p.sy != q.sy || p.flip != q.flip || p.action != q.action || p.knobs != q.knobs) { printf("differs at %zu\n", k); return false; } } }
  return true;
}
static uint32_t bits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
int main() {
  std::mt19937 g(7); auto u = [&](int n) { return int(g() % unsigned(n)); }; int bad = 0, tried = 0;
  for (int round = 0; round < 60; round++) {
    Replay r; r.ms = g(); int tracks = 1 + u(4);
    for (int t = 0; t < tracks; t++) {
      Track k; k.costume = g(); k.start = uint32_t(u(1000)); int n = round % 3 ? u(128) : 0; for (int i = 0; i < n; i++) k.knobs.push_back({uint32_t(g()), u(2) == 1}); Pose60 p; p.knobs.resize(size_t(n)); float vx = 0, vy = 0;
      for (int f = 0, all = 1 + u(1500); f < all; f++) {
        if (u(20) == 0) { vx = float(u(200) - 100) / 300; vy = float(u(200) - 100) / 300; } p.x += vx; p.y += vy; if (u(300) == 0) { p.x = float(u(2000000) - 1000000) * .99f; p.angle = float(u(700) - 350) / 100; } if (u(50) == 0) p.flip = !p.flip; if (u(100) == 0) p.sx = float(u(300)) / 100; if (u(30) == 0) p.action = u(3) ? uint32_t(u(5)) * 0x1234567u : uint32_t(g());
        for (int i = 0; i < n; i++) if (u(15) == 0) p.knobs[size_t(i)] = k.knobs[size_t(i)].whole ? (u(5) ? uint32_t(u(2)) : uint32_t(g())) : u(9) ? bits(float(u(10000) - 5000) / 777) : u(4) ? bits(0) : uint32_t(g()); k.poses.push_back(p);
      }
      r.tracks.push_back(std::move(k));
    }
    std::string f = r.pack(); Replay b; tried++; if (f.empty() || !Replay::unpack(f, b) || !same(r.rounded(), b)) { bad++; printf("round %d does not come back\n", round); }
    if (b.pack() != f) { bad++; printf("round %d packs differently the second time\n", round); }
    for (size_t t = 0; t < r.tracks.size() && t < b.tracks.size(); t++) for (size_t k = 0; k < r.tracks[t].poses.size(); k++) if (std::fabs(r.tracks[t].poses[k].x - b.tracks[t].poses[k].x) > .07f) { bad++; printf("too far off\n"); break; }
    if (round < 12) for (int d = 0; d < 40; d++) { std::string s = f; if (d % 2) s.resize(size_t(u(int(s.size())))); else for (int q = 0; q < 1 + u(5); q++) s[size_t(3 + u(int(s.size()) - 3))] = char(g()); Replay any; Replay::unpack(s, any); }
  }
  for (int d = 0; d < 3000; d++) { std::string s = {'R', 'G', 1}; for (int k = u(300); k >= 0; k--) s += char(g()); Replay any; Replay::unpack(s, any); }
  { // ten minutes and the longest there is: how long the game would stand still
    for (int minutes : {10, 30}) { Replay r; r.ms = uint32_t(minutes) * 60000; Track t; for (int k = 0; k < 74; k++) t.knobs.push_back({uint32_t(k * 77777), k >= 25}); Pose60 p; p.knobs.resize(74); for (int f = 0; f < minutes * 3600; f++) { p.x += .1f; p.y = std::sin(float(f) / 20); for (int k = 0; k < 6; k++) p.knobs[size_t(k)] = bits(std::sin(float(f) / float(9 + k))); if (f % 20 == 0) { p.action = uint32_t(u(9)); p.knobs[size_t(25 + u(49))] = uint32_t(u(3)); } t.poses.push_back(p); } r.tracks.push_back(std::move(t));
      auto a = std::chrono::steady_clock::now(); std::string f = r.pack(); auto b = std::chrono::steady_clock::now(); Replay back; if (!Replay::unpack(f, back)) { bad++; puts("the long one does not come back"); } auto c = std::chrono::steady_clock::now(); auto ms = [](auto d) { return int(std::chrono::duration_cast<std::chrono::milliseconds>(d).count()); }; printf("%d minutes: %u bytes, packed in %d ms, unpacked in %d ms\n", minutes, unsigned(f.size()), ms(b - a), ms(c - b)); }
  }
  printf("%d recordings, %d bad\n", tried, bad); return bad != 0;
}

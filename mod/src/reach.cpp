// Shows how far and how high players get from a place, while R is held. Measured in the game with Rayman.
#include "editor.h"
#include <cmath>

namespace {
constexpr float HIGH = 3.3f, AIR = .95f, RUN = 5.f, SPRINT = 9.f; // metres and seconds, from the feet on flat ground
constexpr Vec2 GLIDE[] = {{0, 0}, {1, 1.7f}, {2, 2.75f}, {3, 3.25f}, {4.05f, 3.24f}, {5.4f, 2.96f}, {6.65f, 2.65f}, {7.85f, 2.2f}, {9, 1.6f}, {10.3f, .8f}, {11.5f, 0}, {12.7f, -.8f}}; // sprint, jump, hold jump again at the top
constexpr float PULL = 8 * HIGH / (AIR * AIR), UP = 4 * HIGH / AIR;
}

void Editor::drawReach() {
  Vec2 from = under(world(ui_.in.x, ui_.in.y), 0); float s = ui_.s, best = -1e9f; for (float y : floors(from.x)) if (y <= from.y + 1 && y > best) best = y; // the floor below the mouse
  if (best > from.y - 12) from.y = best;
  Vec2 foot = screen(from, 0); gfx_.circle(foot * s, 6 * s, 0xff14233c); gfx_.circle(foot * s, 4 * s, WHITE);
  for (float side : {-1.f, 1.f}) { Vec2 a = foot; for (auto& g : GLIDE) { Vec2 b = screen(from + Vec2{side * g.x, g.y}, 0); gfx_.line(a * s, b * s, 4 * s, 0x6014233c); gfx_.line(a * s, b * s, 2 * s, 0xff7ee08a); a = b; } Vec2 e = screen(from + Vec2{side * 11.5f, 0}, 0); ui_.label("11 m", e.x, e.y + 14, 14, 0xff7ee08a, .5f); }
  for (float speed : {SPRINT, RUN}) for (float side : {-1.f, 1.f}) {
    uint32_t c = speed == RUN ? 0xff70e0ff : 0xffffb050; Vec2 a = foot;
    for (float t = .04f; t < 1.75f; t += .04f) { float y = UP * t - PULL * t * t / 2; Vec2 w = from + Vec2{side * speed * t, y}, b = screen(w, 0); bool fall = t > AIR; gfx_.line(a * s, b * s, 4 * s, fall ? 0x3014233c : 0x8014233c); gfx_.line(a * s, b * s, 2 * s, fall ? (c & 0xffffff) | 0x70000000 : c); a = b; }
    Vec2 land = screen(from + Vec2{side * speed * AIR, 0}, 0); char t[24]; snprintf(t, 24, "%.0f m", double(speed * AIR)); ui_.label(t, land.x, land.y + 14, 14, c, .5f);
  }
  Vec2 top = screen(from + Vec2{0, HIGH}, 0); gfx_.line(foot * s, top * s, 2 * s, 0xc0ffffff); ui_.label("3.3 m", top.x, top.y - 12, 14, WHITE, .5f);
  ui_.label("Blue: running jump. Orange: sprinting jump. Green: sprinting, then gliding", ui_.w() / 2, 640, 15, WHITE, .5f);
}

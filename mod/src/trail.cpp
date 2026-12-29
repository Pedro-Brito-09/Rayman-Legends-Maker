// The way players took through the level the last time it was played, drawn over it while editing.
#include "editor.h"
#include <algorithm>
#include <cmath>

namespace { constexpr float EVERY = .05f; constexpr size_t MOST = 60000; constexpr uint32_t LINE[] = {0xff7ae0ff, 0xffffb050, 0xff9cff70, 0xffff8ae0}; }

void Editor::follow(float dt) {
  bool now = stage_ && stage_->state() == Stage::Playing && !watching_; if (now && !following_) { steps_.clear(); ends_.clear(); mourned_.clear(); stepTime_ = 0; } following_ = now; if (!now || stage_->reachedExit()) return; // the exit carries players off on its own
  if ((stepTime_ += dt) < EVERY || bridge::paused()) return; stepTime_ = std::fmod(stepTime_, EVERY);
  std::set<std::string> dying;
  for (auto& [name, at] : bridge::cast()) {
    if (name.rfind("death_fx", 0) == 0) { dying.insert(name); if (!mourned_.count(name) && ends_.size() < 400) ends_.push_back(at); continue; }
    auto& way = steps_[name]; if (way.size() >= MOST) continue; bool leap = way.empty() || (at - way.back().at).length() > 4; // farther than anyone gets in this time: back at a checkpoint, or through a portal
    if (leap || (at - way.back().at).length() > .02f || way.back().still < 1) way.push_back({at, leap, !leap && (at - way.back().at).length() <= .02f ? way.back().still + 1 : 0});
  }
  mourned_ = dying;
}
void Editor::drawTrail() {
  if (!showWay_ || steps_.empty()) return; float s = ui_.s; int k = 0;
  auto seen = [&](Vec2 p) { return p.x > -50 && p.x < ui_.w() + 50 && p.y > -50 && p.y < 770; };
  for (auto& [name, way] : steps_) {
    uint32_t c = LINE[k++ % 4]; Vec2 a = screen(way.front().at, 0); Vec2 last = a; float run = 0;
    for (size_t n = 1; n < way.size(); n++) {
      Vec2 b = screen(way[n].at, 0); if (way[n].jump) { last = a = b; continue; } if ((b - last).length() < 2.5f && n + 1 < way.size()) continue; // finer than the eye
      if (seen(last) || seen(b)) { gfx_.line(last * s, b * s, 4 * s, 0x5014233c); gfx_.line(last * s, b * s, 2 * s, (c & 0xffffff) | 0xc0000000); }
      if ((run += (b - last).length()) > 46) { run = 0; if (seen(b)) gfx_.circle(b * s, 3 * s, c); } last = b;
    }
  }
  for (Vec2 e : ends_) { Vec2 p = screen(e, 0); if (!seen(p)) continue; float r = 7; for (float w : {5.f, 2.5f}) { uint32_t c = w > 3 ? 0xff14233c : 0xffff5040; gfx_.line(Vec2{p.x - r, p.y - r} * s, Vec2{p.x + r, p.y + r} * s, w * s, c); gfx_.line(Vec2{p.x - r, p.y + r} * s, Vec2{p.x + r, p.y - r} * s, w * s, c); } }
}

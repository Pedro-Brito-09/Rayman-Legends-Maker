// Ground whose points move while playing. The game can only move ground as a whole, so its points are set here in every picture, by the clock of the run.
#include "stage.h"
#include <algorithm>
#include <cmath>

void Stage::bend(const std::vector<bridge::Object>& all) {
  const bridge::Camera eye = bridge::camera();
  for (auto& b : bent_) {
    const std::string name = Cook::liveName(b.own.id); std::vector<void*> own; const bridge::Object* clock = nullptr; for (auto& o : all) { if (o.kind == bridge::Kind::Ground && o.name == name) own.push_back(o.at); if (b.own.motion.waits && o.name == name + "c") clock = &o; } // lava is two of them
    const float t = !b.own.motion.waits ? float(bridge::runClock()) : clock ? std::max(0.f, clock->pos.x - b.own.centre().x) / Cook::CLOCK : 0.f;
    const auto pose = b.own.motion.pose(t); const auto& shape = pose.shape; std::vector<Vec2> now = b.base; for (size_t k = 0; k < now.size() && k < b.on.size(); k++) now[k] = now[k] + b.on[k].on(shape) * b.sign;
    if (!b.own.parent && !b.now.empty()) { float wide = 0; const Vec2 c = b.own.centre(); for (auto& p : b.own.points) wide = std::max(wide, (p.at - c).length()); for (Vec2 v : shape) wide = std::max(wide, v.length() * 2); if ((c + pose.at - Vec2{eye.x, eye.y}).length() > wide * std::max(1.f, pose.size) * 2 + eye.z * 2 + 40) { b.now.assign(1, {}); continue; } } // nobody is near it: it takes its shape when somebody comes
    void* first = own.empty() ? nullptr : own[0]; if (b.at == first && now == b.now) continue; b.at = first; b.now = now;
    for (size_t k = 0; k + 1 < now.size(); k++) if ((now[k + 1] - now[k]).length() < .02f) now[k + 1] = now[k + 1] + Vec2{.02f, 0}; // two points at one place break the game's picture of it
    for (void* p : own) bridge::setPoints(p, now);
  }
}

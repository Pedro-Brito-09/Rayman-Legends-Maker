#include "race.h"
#include <algorithm>
#include <cmath>

void Race::frame(double s) {
  if (!running_) { running_ = true; lines_.clear(); poses_ = 0; lost_ = false; even_ = s; pace_ = 1. / Replay::RATE; added_ = -1; }
  else { // The game steps evenly, but we are called a little early or late. An evened out clock keeps the steps of a recording even too.
    double dt = s - last_; if (dt > pace_ * .5 && dt < pace_ * 1.5) pace_ += (dt - pace_) * .05; double t = even_ + pace_, off = s - t; even_ = std::fabs(off) > .025 ? std::max(s, even_) : std::max(even_, t + off * .05);
  }
  record(even_); show(even_); last_ = s;
}
/** One pose for every 60th of a second, however often the game draws: what lies between two pictures is worked out. */
void Race::record(double s) {
  if (lost_) return;
  for (auto& r : bridge::runners()) {
    auto l = std::find_if(lines_.begin(), lines_.end(), [&](const Line& x) { return x.who == r.who; });
    if (l == lines_.end()) { if (lines_.size() >= Replay::MOST) continue; lines_.push_back({r.who, {}, r.pose, s}); l = lines_.end() - 1; l->track.costume = r.costume; l->track.start = uint32_t(std::max(0., s) * Replay::RATE); l->track.knobs = r.knobs; }
    Track& t = l->track;
    if (r.knobs != t.knobs) { // another body with other values: keep those it knows
      auto had = l->was.knobs; for (size_t k = 0; k < t.knobs.size(); k++) if (auto f = std::find(r.knobs.begin(), r.knobs.end(), t.knobs[k]); f != r.knobs.end()) had[k] = r.pose.knobs[size_t(f - r.knobs.begin())]; r.pose.knobs = std::move(had);
    }
    const Pose60 &was = l->was, &now = r.pose; double gap = s - l->at; bool away = gap > .25, near_by = std::hypot(now.x - was.x, now.y - was.y) < .5 + 90 * gap, turns = std::fabs(now.angle - was.angle) < 1.5f;
    for (double at; (at = double(t.start + t.poses.size()) / Replay::RATE) <= s;) {
      double part = gap > 0 ? std::clamp((at - l->at) / gap, 0., 1.) : 1; bool late = away ? part >= 1 : part >= .5; Pose60 p = late ? now : was; float f = float(part);
      if (!away && near_by) { p.x = was.x + (now.x - was.x) * f; p.y = was.y + (now.y - was.y) * f; if (turns) p.angle = was.angle + (now.angle - was.angle) * f; }
      t.poses.push_back(std::move(p)); if (++poses_ > Replay::LONGEST) { lost_ = true; lines_.clear(); return; }
    }
    l->was = std::move(r.pose); l->at = s;
  }
}
void Race::show(double s) {
  if (rival_.empty()) return;
  if (added_ < 0) { if (!bridge::Phantoms::begin()) return; added_ = 0; number_.assign(rival_.tracks.size(), -1); }
  double next = s + pace_; // what is set now shows with the next picture
  for (size_t k = 0; k < number_.size(); k++) {
    const Track& t = rival_.tracks[k]; double at = next * Replay::RATE - t.start; if (at < 0) continue;
    if (number_[k] < 0) { if (at < double(t.poses.size()) && bridge::Phantoms::add(t)) { number_[k] = added_++; logf("ghost %d of %u poses joins at %.2f s", number_[k], unsigned(t.poses.size()), s); } else continue; }
    bridge::Phantoms::show(number_[k], t, at);
  }
}
bool Race::stop() { running_ = false; if (added_ < 0) return true; if (!bridge::Phantoms::end()) return false; added_ = -1; return true; }
Replay Race::taken(double s) const {
  Replay r; if (lost_ || s <= 0) return r; r.ms = uint32_t(std::max(1LL, std::llround(s * 1000))); size_t end = size_t(s * Replay::RATE) + 1;
  for (auto& l : lines_) if (l.track.start < end && !l.track.poses.empty()) { Track t = l.track; if (t.poses.size() > end - t.start) t.poses.resize(end - t.start); r.tracks.push_back(std::move(t)); }
  return r;
}

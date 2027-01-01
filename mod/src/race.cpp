#include "race.h"
#include <algorithm>
#include <cmath>

double Steady::next(double s) {
  double dt = s - last; last = s; if (dt > pace * .5 && dt < pace * 1.5) pace += (dt - pace) * .05;
  double t = even + pace, off = s - t; return even = std::fabs(off) > .025 ? std::max(s, even) : std::max(even, t + off * .05);
}
bool Race::against(Replay r) {
  size_t n = r.tracks.size(); for (auto& o : rivals_) n += o.tracks.size(); if (r.empty() || n > Replay::MOST) return false;
  rivals_.push_back(std::move(r)); return true;
}
void Race::ready() { if (!waiting_) { waiting_ = true; added_ = -1; } show(0, true); bridge::hush(true, false); }
void Race::frame(double s) {
  if (!running_) { running_ = true; lines_.clear(); poses_ = 0; lost_ = false; clock_.begin(s); if (!waiting_) added_ = -1; waiting_ = false; } else clock_.next(s); // with even steps those of a recording are even too
  record(clock_.even); show(clock_.even + clock_.pace, false); // what is set now shows with the next picture
  bridge::hush(!bridge::Phantoms::shadowed(), false);
}
void Race::look(double s) { if (!running_) { running_ = true; lines_.clear(); lost_ = true; added_ = -1; } show(s, true); bridge::hush(false, true); }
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
void Race::show(double s, bool stay) {
  if (rivals_.empty()) return;
  if (bridge::Phantoms::shadowed()) { if (added_ >= 0) logf("the ghosts make way for Dark Rayman at %.2f s", s); added_ = -1; ran_ = false; number_.clear(); return; } // the game has them for one of both
  if (added_ > 0) { if (bridge::Phantoms::playing()) ran_ = true; else if (ran_) { logf("the game stopped the ghosts at %.2f s, they start again", s); added_ = -1; } } // none are added again whose run is over
  if (added_ < 0) { if (!bridge::Phantoms::begin()) return; added_ = 0; ran_ = false; number_.clear(); }
  size_t k = 0; for (auto& r : rivals_) for (auto& t : r.tracks) {
    if (k == number_.size()) number_.push_back(-1); int& number = number_[k++]; double at = s * Replay::RATE - t.start; const double end = double(t.poses.size());
    if (at < 0) { if (!stay || number < 0) continue; at = 0; } if (stay && at > end - 2) at = std::max(0., end - 2); // the game takes a character away after its last pose
    if (number < 0) { if (at < end && bridge::Phantoms::add(t)) { number = added_++; logf("ghost %d of %u poses joins at %.2f s", number, unsigned(t.poses.size()), s); } else continue; }
    bridge::Phantoms::show(number, t, at);
  }
}
bool Race::stop() { running_ = waiting_ = false; if (added_ < 0) return true; if (!bridge::Phantoms::end()) return false; added_ = -1; return true; }
Replay Race::taken(double s) const {
  Replay r; if (lost_ || s <= 0) return r; r.ms = uint32_t(std::max(1LL, std::llround(s * 1000))); size_t end = size_t(s * Replay::RATE) + 1;
  for (auto& l : lines_) if (l.track.start < end && !l.track.poses.empty()) { Track t = l.track; if (t.poses.size() > end - t.start) t.poses.resize(end - t.start); r.tracks.push_back(std::move(t)); }
  return r;
}

// Looking on at the runs of others, or one's own: nobody plays, the ghosts run and the view goes along with one of them.
#include "editor.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace {
constexpr uint32_t COLOURS[] = {0xffffc93c, 0xff7ae0ff, 0xff9cff70, 0xffff8ae0};
constexpr float SPEEDS[] = {.25f, .5f, 1, 2};
/** Where a run is at a time: its first character that is there. False if none is there yet. */
bool placeAt(const Replay& r, double s, Vec2& out) {
  const Track* best = nullptr; for (auto& t : r.tracks) if (!t.poses.empty() && (!best || (double(best->start) > s * Replay::RATE && t.start < best->start))) best = &t;
  if (!best) return false; double at = s * Replay::RATE - best->start; const size_t last = best->poses.size() - 1, k = size_t(std::clamp(at, 0., double(last))); const Pose60 &a = best->poses[k], &b = best->poses[std::min(k + 1, last)];
  float part = float(std::clamp(at - double(k), 0., 1.)); if (std::hypot(b.x - a.x, b.y - a.y) > 1.5f) part = 0; out = {a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part}; return at >= 0;
}
}

/** Gets these runs of a level, then the level, and shows them. */
void Editor::watch(const std::string& id, const std::vector<Rival>& picks) {
  struct Got { std::vector<Run> runs; size_t left; std::string why; }; auto got = std::make_shared<Got>(); got->runs.resize(picks.size()); got->left = picks.size();
  raceNobody(); say(picks.size() == 1 ? "Getting the run..." : "Getting the runs...");
  for (size_t k = 0; k < picks.size(); k++) fetchRun(id, picks[k], [this, id, got, k, name = picks[k].name](Replay r, const std::string& why) {
    if (r.empty()) got->why = why; got->runs[k] = {name, std::move(r)}; if (--got->left) return;
    std::erase_if(got->runs, [](const Run& x) { return x.run.empty(); }); if (got->runs.empty()) return say(got->why, true); fetchLevel(id, true, got->runs);
  });
}
/** The level is there: opens it with nobody playing. */
void Editor::startWatching(std::vector<Run> runs) {
  raceNobody(); for (auto& r : runs) raceWith(std::move(r.run), r.name); if (racing_.empty()) return;
  watched_ = 0; watchZoom_ = 22; watchSpeed_ = 1; watchAgain();
}
/** From the start, with a level that is new too. */
void Editor::watchAgain() {
  watching_ = false; play(false, true); if (open_) return;
  watching_ = true; watchPaused_ = watchOff_ = watchRuns_ = false; watchAt_ = watchWas_ = 0; watchIdle_ = 0; held_.clear(); Vec2 at; placeAt(stage_->race.rivals()[size_t(watched_)], 0, at); cam_ = {at.x, at.y + 1.5f, watchZoom_};
}
void Editor::stopWatching() { watching_ = false; raceNobody(); findStart(); startEditing(); endVisit(); }
double Editor::watchEnd() const { uint32_t ms = 0; for (auto& r : stage_->race.rivals()) ms = std::max(ms, r.ms); return double(ms) / 1000; }
void Editor::watchTo(double s) { watchAt_ = std::clamp(s, 0., watchEnd()); watchOff_ = true; watchIdle_ = 0; }
/** Before the level's own step of this frame: moves the time on, and the view. */
void Editor::watchStep(float dt) {
  if (!watching_) return; const auto& runs = stage_->race.rivals(); if (runs.empty()) return stopWatching(); const double end = watchEnd(); watched_ = std::clamp(watched_, 0, int(runs.size()) - 1); watchWas_ = watchAt_;
  if (stage_->state() == Stage::Playing) {
    if (!watchRuns_) { watchRuns_ = true; watchReal_ = 0; watchClock_.begin(0); }
    const double was = watchClock_.even, step = watchClock_.next(watchReal_ += dt) - was; if (!watchPaused_) watchAt_ += step * double(watchSpeed_);
    if (watchAt_ >= end) { watchAt_ = end; watchPaused_ = true; } if (watchPaused_) bridge::still(true); else bridge::pace(watchSpeed_);
  }
  stage_->watchAt(watchAt_);
  // It looks where the run goes in the next moments, which keeps the view calm. Not beyond a leap to another place.
  Vec2 now; placeAt(runs[size_t(watched_)], watchAt_, now); Vec2 sum, was = now; int n = 0; for (int k = 0; k <= 10; k++) { Vec2 p; placeAt(runs[size_t(watched_)], watchAt_ + k * .07, p); if ((p - was).length() > 6) break; sum = sum + p; was = p; n++; }
  Vec2 to = sum * (1.f / float(n)) + Vec2{0, 1.5f}, off = to - Vec2{cam_.x, cam_.y}; float k = off.length() > 25 ? 1 : 1 - std::exp(-dt * 7 * std::max(1.f, watchPaused_ ? 1.f : watchSpeed_)); cam_.x += off.x * k; cam_.y += off.y * k; cam_.z += (watchZoom_ - cam_.z) * (1 - std::exp(-dt * 12)); cam_.turn = cam_.tilt = cam_.depth = 0;
}
/** With several ghosts: whose is whose. The view must be the one the picture was made with. */
void Editor::nameGhosts(double s) {
  if (racing_.size() < 2) return; const auto& runs = stage_->race.rivals();
  for (size_t k = 0; k < runs.size() && k < racing_.size(); k++) {
    Vec2 at; if (!placeAt(runs[k], s, at) || (!watching_ && s * 1000 > runs[k].ms)) continue; Vec2 p = screen({at.x, at.y + 2.1f}, 0); if (p.x < -60 || p.x > ui_.w() + 60 || p.y < -20 || p.y > 740) continue;
    const std::string name = racing_[k].name.empty() ? "You" : racing_[k].name.substr(0, 20); const float w = gfx_.textWidth(name, 14 * .78f) + 16, q = ui_.s; gfx_.fill({(p.x - w / 2) * q, (p.y - 10) * q, w * q, 20 * q}, 0xa014233c); gfx_.fill({(p.x - w / 2) * q, (p.y + 8) * q, w * q, 2 * q}, COLOURS[k % 4]); ui_.label(name, p.x, p.y - 1, 14, WHITE, .5f);
  }
}
void Editor::watchBar() {
  if (!watching_ || stage_->state() != Stage::Playing) return; const Input& in = ui_.in; const double end = watchEnd(); const bool over = watchAt_ >= end;
  if (std::fabs(in.x - watchX_) + std::fabs(in.y - watchY_) > 1 || in.pressed || in.wheel || !in.keys.empty()) watchIdle_ = 0; else watchIdle_ += ui_.dt; watchX_ = in.x; watchY_ = in.y;
  { auto now = cam_; if (held_.size() > late_) cam_ = held_[held_.size() - 1 - late_]; nameGhosts(watchWas_); cam_ = now; }
  auto next = [&](int by) { const int n = int(racing_.size()); if (n > 1) { watched_ = (watched_ + by + n) % n; ui_.noise(Sound::Swipe); } }; auto speed = [&](int by) { int k = 0; while (k < 3 && SPEEDS[k] != watchSpeed_) k++; if (by == 9) k = (k + 1) % 4; else k = std::clamp(k + by, 0, 3); watchSpeed_ = SPEEDS[k]; };
  if (in.key(VK_ESCAPE)) return stopWatching(); if (in.key('R')) return watchAgain(); if (in.key(VK_SPACE)) { if (over) return watchAgain(); watchPaused_ = !watchPaused_; ui_.noise(Sound::Click); }
  if (in.key(VK_LEFT)) { watchTo(watchAt_ - 5); if (over) watchPaused_ = false; } if (in.key(VK_RIGHT)) watchTo(watchAt_ + 5); if (in.key(VK_TAB)) next(in.shift ? -1 : 1); if (in.key(VK_UP)) speed(1); if (in.key(VK_DOWN)) speed(-1);
  if (in.wheel) watchZoom_ = std::clamp(watchZoom_ * std::pow(.87f, in.wheel), 8.f, 90.f);
  const Rect r{ui_.w() / 2 - 385, 566, 770, 138}; if (!(watchIdle_ < 3 || watchPaused_ || r.has(in.x, in.y) || ui_.held("wtime"))) return;
  int act = 0; ui_.layer("watch", {0, 140}, 1, [&] {
    ui_.panel(r); float y = r.y + 16; const size_t n = racing_.size(); auto named = [&](const Racing& q) { return (q.name.empty() ? "You" : q.name.substr(0, 40)) + ", " + clock(double(q.ms) / 1000); };
    if (n == 1) ui_.labelFit(named(racing_[0]), r.x + r.w / 2, y + 13, r.w - 60, 18, INK, .5f);
    else { const float w = (r.w - 40 - 8 * float(n - 1)) / float(n); for (size_t k = 0; k < n; k++) { Rect b{r.x + 20 + (w + 8) * float(k), y, w, 28}; if (ui_.button("wrun" + std::to_string(k), b, named(racing_[k]), watched_ == int(k))) watched_ = int(k); gfx_.fill({(b.x + 6) * ui_.s, (b.y + b.h + 1) * ui_.s, (b.w - 12) * ui_.s, 3 * ui_.s}, COLOURS[k % 4]); if (ui_.hover(b)) ui_.tip("Go along with this one (Tab: the next)"); } }
    y += 40; float x = r.x + 20;
    if (ui_.button("wpause", {x, y, 92, 34}, over ? "Again" : watchPaused_ ? "Play" : "Pause", true)) { if (over) act = 1; else watchPaused_ = !watchPaused_; } x += 104;
    ui_.label(clock(watchAt_), x, y + 17, 15, INK); x += 82; float v = float(watchAt_); if (ui_.slider("wtime", {x, y, 196, 34}, v, 0, float(end))) { watchTo(v); if (over && watchAt_ < end) watchPaused_ = false; } x += 206; ui_.label(clock(end), x, y + 17, 15, 0xff7a5030); x += 80;
    char t[12]; snprintf(t, 12, "%gx", double(watchSpeed_)); if (ui_.button("wspeed", {x, y, 58, 34}, t, watchSpeed_ != 1)) speed(9); if (ui_.hover({x, y, 58, 34})) ui_.tip("How fast it plays (Up and Down)"); x += 66;
    if (ui_.button("wagain", {x, y, 106, 34}, "Start over")) act = 1; x += 114; if (ui_.button("wstop", {x, y, 74, 34}, "Stop")) act = 2;
    ui_.label(watchOff_ ? "You skipped, so enemies and things that were touched can be out of step. Start over fixes that" : n > 1 ? "Space: pause   Left, Right: skip 5 s   Tab: the next ghost   Wheel: zoom   Esc: stop" : "Space: pause   Left, Right: skip 5 s   Up, Down: speed   Wheel: zoom   Esc: stop", r.x + r.w / 2, r.y + r.h - 29, 13, watchOff_ ? 0xffb05a00 : 0xff7a5030, .5f);
    return watching_;
  });
  if (act == 1) watchAgain(); else if (act == 2) stopWatching();
}

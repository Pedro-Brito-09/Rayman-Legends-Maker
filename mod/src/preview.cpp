// Shows effects and plays sounds before they are chosen. They need a game that runs, and the editor holds the level still. So they play at an empty place far away: the camera goes there while a copy of the view stays on the screen, and a small box shows what it sees.
#include "editor.h"
#include "effects.h"

void Editor::ask(Demo d) { if (!editing() || !stage_ || stage_->state() != Stage::Editing || framing_ != Page::None) return; d.going = demo_.going; d.tail = demo_.tail; d.was = demo_.was; d.asked = true; demo_ = std::move(d); }
void Editor::preview(int effect, int sound) {
  Demo d; for (int id : {effect, sound}) if (const Effect* e = id ? effectOf(id) : nullptr) { d.effects.push_back(id); d.looks |= strcmp(e->group, "Sounds") != 0; d.name += (d.name.empty() ? "" : ", ") + std::string(e->name); d.left = std::max(d.left, e->lasts ? 4.f : strcmp(e->group, "Sounds") ? 2.5f : 3.f); } if (!d.effects.empty()) ask(std::move(d));
}
void Editor::previewTone(const std::string& tone, const std::string& name) { Demo d; d.tone = tone; d.name = name; d.left = tone.starts_with("song:") ? 10.f : 6.f; ask(std::move(d)); }
/** Before anything else is drawn: the screen holds only the game's own picture. */
void Editor::demoStep(float dt) {
  constexpr int LATE = 8; /* frames until the game shows where the camera was sent */ const auto& c = cam_; Demo& d = demo_; const bool here = stage_ && stage_->state() == Stage::Editing && open_ && framing_ == Page::None;
  if (d.asked) { d.asked = false; if (!d.going && d.tail <= 0) { gfx_.grab(0); d.was = c; } d.seen = 0; d.going = here && stage_->demo(d.effects, d.tone); if (const float t = d.going ? float(stage_->demoLasts()) : 0; t > 0) d.left = std::min(d.left, t + .2f); if (!d.going) d.tail = LATE; }
  else if (d.going) { d.seen++; if (d.seen > LATE) d.left -= dt; if (d.left <= 0 || !here || c.x != d.was.x || c.y != d.was.y || c.z != d.was.z) { d.going = false; d.tail = LATE; if (stage_) stage_->endDemo(); } else gfx_.grab(1); } else if (d.tail > 0) d.tail--;
  if (!here) d.tail = 0; if (!d.going && d.tail <= 0) return; if (const Texture& t = gfx_.grabbed(0)) gfx_.image(t, {0, 0, gfx_.width(), gfx_.height()}, {0, 0, t.w, t.h});
}
void Editor::demoBox() {
  if (!demo_.going || demo_.seen <= 8) return; const float s = ui_.s; const bool page = page_ != Page::None && page_ != Page::Mood; const float w = page ? 244 : 300, h = demo_.looks ? w * 9 / 16 : 0; const Rect r{page ? ui_.w() - w - 8 : ui_.w() - (page_ == Page::Mood ? 346 : 290) - w, page ? 200.f : 92.f, w, h}; // a sound has no picture, only its name
  gfx_.fill({(r.x - 4) * s, (r.y - 4) * s, (r.w + 8) * s, (r.h + 34) * s}, 0xff14233c); if (const Texture& t = gfx_.grabbed(1); t && demo_.looks) gfx_.image(t, {r.x * s, r.y * s, r.w * s, r.h * s}, {t.w * .15f, t.h * .15f, t.w * .7f, t.h * .7f}); /* the game shows its counters in the corners */ ui_.labelFit(demo_.looks ? demo_.name : "Playing: " + demo_.name, r.x + r.w / 2, r.y + r.h + 15, r.w - 8, 14, WHITE, .5f);
}

// "monkey <seconds> <seed>" in a test build: clicks, drags and presses keys at random in the editor, to find what breaks it. It stays away from the pages that go online or open folders.
#ifdef EDITOR_TEST
#include <cmath>
#include <random>
#include <sstream>
#include "editor.h"
static std::mt19937 dice; static DWORD monkeyEnd, playedAt; static int rest, turns; static float dragX, dragY;
void Editor::monkeyStart(const std::string& line) { std::istringstream w(line); float s = 60; unsigned seed = 1; w >> s >> seed; dice.seed(seed); monkeyEnd = GetTickCount() + DWORD(s * 1000); turns = 0; faking_ = true; }
bool Editor::monkeyFrame() {
  if (!monkeyEnd) return false; const DWORD now = GetTickCount(); auto roll = [](int n) { return int(dice() % unsigned(n)); }; auto real = [&](float a, float b) { return a + (b - a) * float(roll(10001)) / 10000; };
  faking_ = true; fake_.wheel = 0;
  if (now > monkeyEnd && stage_->state() == Stage::Editing) {
    monkeyEnd = 0; fake_ = {}; cancel(); remember(); const std::string was = level_.save(); const size_t n = undo_.size(); redo_.clear();
    auto odd = [&](const char* when, const Level& a, const Level& b) { if (a == b) return; if (a.items.size() != b.items.size()) logf("odd %s: %u and %u things", when, unsigned(a.items.size()), unsigned(b.items.size())); for (size_t k = 0; k < std::min(a.items.size(), b.items.size()); k++) if (!(a.items[k] == b.items[k])) { const Item &p = a.items[k], &q = b.items[k]; logf("odd %s: %d %s at %f %f z %f turn %f scale %f %f points %u group %d links %u, other %d %s at %f %f z %f turn %f scale %f %f points %u group %d links %u; self %d settings %d motion %d", when, p.id, p.name.c_str(), double(p.pos.x), double(p.pos.y), double(p.z), double(p.angle), double(p.scale.x), double(p.scale.y), unsigned(p.points.size()), p.group, unsigned(p.links.size()), q.id, q.name.c_str(), double(q.pos.x), double(q.pos.y), double(q.z), double(q.angle), double(q.scale.x), double(q.scale.y), unsigned(q.points.size()), q.group, unsigned(q.links.size()), p == p, p.settings == q.settings, p.motion == q.motion); break; } };
    odd("start", level_, kept_); while (!undo_.empty()) { const size_t u = undo_.size(); Level top = undo_.back(); undo(false); if (undo_.size() + 1 != u) { logf("odd undo at %u", unsigned(u)); odd("undo", level_, top); } } size_t back = redo_.size(); while (!redo_.empty()) undo(true);
    { Level l; std::string why; l.load(was, why); odd("end", l, level_); } if (level_.save() != was || back != n) logf("MONKEY BAD undo and redo: %u steps, %u back, same %d", unsigned(n), unsigned(back), level_.save() == was); else logf("monkey: %u steps undone and redone", unsigned(n));
    logf("monkey: over after %d steps, %u things", turns, unsigned(level_.items.size())); return false; }
  if (stage_->state() == Stage::Playing || stage_->state() == Stage::Starting) { if (!playedAt) playedAt = now; fake_ = {}; if (stage_->state() == Stage::Playing && now - playedAt > 2500) { playedAt = 0; fake_.keys = {VK_F2}; logf("m back"); } return true; }
  playedAt = 0; if (stage_->state() != Stage::Editing) { fake_.down = fake_.rdown = fake_.mdown = false; return true; }
  if (page_ != Page::None && page_ != Page::Mood && page_ != Page::Help && page_ != Page::Level && page_ != Page::Preset) page_ = Page::None;
  if (!open_) { open_ = true; } level_.cleared.clear(); shooting_ = false;
  if (level_.items.size() > 350) { logf("m new"); newLevel(roll(11), "Monkey"); return true; }
  for (auto& i : level_.items) { bool ok = std::isfinite(i.pos.x + i.pos.y + i.z + i.angle + i.scale.x + i.scale.y) && i.id > 0; for (auto& p : i.points) ok = ok && std::isfinite(p.at.x + p.at.y); if (!ok) { logf("MONKEY BAD thing %d %s", i.id, i.name.c_str()); monkeyEnd = 0; return false; } }
  if (turns % 50 == 49 && !rest) { Level l; std::string why; if (!l.load(level_.save(), why)) logf("MONKEY BAD level does not load again: %s", why.c_str()); else if (l.items.size() != level_.items.size() || l.fingerprint() != level_.fingerprint()) logf("MONKEY BAD level comes back different"); }
  if (rest-- > 0) { if (fake_.down) { fake_.x += dragX; fake_.y += dragY; } return true; }
  if (fake_.down) { fake_.down = false; fake_.released = true; rest = roll(3); return true; }
  fake_.rdown = fake_.mdown = fake_.ctrl = fake_.shift = fake_.alt = false; turns++; rest = 1 + roll(4);
  const float k = gfx_.height() / 720, w = gfx_.width() / k; auto at = [&](float x, float y) { fake_.x = x * k; fake_.y = y * k; };
  const int what = roll(100);
  if (what < 55) { // the mouse: mostly in the level, else on a panel
    const int where = roll(10); if (where < 6) at(real(250, w - 270), real(60, 680)); else if (where < 8) at(real(w - 255, w - 10), real(60, 670)); else if (where == 8) at(real(10, 240), real(165, 670)); else at(real(10, w - 10), real(5, 45));
    if (!chosen_.empty() && roll(3) == 0) if (const Item* i = level_.find(chosen_[size_t(roll(int(chosen_.size())))])) { Vec2 s = screen(bounds(*i).lo + Vec2{real(-.3f, 1.3f) * (bounds(*i).hi.x - bounds(*i).lo.x), real(-.3f, 1.3f) * (bounds(*i).hi.y - bounds(*i).lo.y)}); if (s.x > 240 && s.x < w - 260 && s.y > 55 && s.y < 690) at(s.x, s.y); }
    const float x = fake_.x / k, y = fake_.y / k; if (x < 245 && y > 125 && y < 165) return true; // the button that photographs everything
    if (roll(8) == 0) { fake_.rdown = fake_.rpressed = true; logf("m right %.0f %.0f", double(x), double(y)); return true; }
    fake_.ctrl = roll(8) == 0; fake_.shift = roll(8) == 0; fake_.alt = roll(12) == 0; fake_.dbl = roll(10) == 0; fake_.down = fake_.pressed = true; const bool drag = roll(2); rest = 1 + roll(drag ? 14 : 2); dragX = drag ? real(-18, 18) * k : 0; dragY = drag ? real(-14, 14) * k : 0;
    logf("m %s %.0f %.0f%s%s%s%s page %d tool %d things %u", drag ? "drag" : "click", double(x), double(y), fake_.ctrl ? " ctrl" : "", fake_.shift ? " shift" : "", fake_.alt ? " alt" : "", fake_.dbl ? " double" : "", int(page_), int(tool_), unsigned(level_.items.size()));
  } else if (what < 88) {
    static const int KEYS[] = {'Q', 'E', 'H', 'T', 'K', 'I', 'G', 'F', 'L', 'V', 'B', 'N', 'J', 'M', '1', '2', '3', VK_OEM_COMMA, VK_OEM_PERIOD, VK_OEM_PLUS, VK_OEM_MINUS, VK_DELETE, VK_RETURN, VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN, VK_PRIOR, VK_NEXT, VK_ESCAPE, VK_TAB};
    const int v = KEYS[roll(int(std::size(KEYS)))]; if (v == VK_ESCAPE && chosen_.empty() && !ghost_) return true; fake_.shift = roll(5) == 0; fake_.keys = {v}; logf("m key %x%s", unsigned(v), fake_.shift ? " shift" : "");
  } else if (what < 96) { static const char CTRL[] = "ZZZZYYCVVDDGAX"; const int v = CTRL[roll(int(sizeof CTRL) - 1)]; fake_.ctrl = true; fake_.shift = v == 'G' && roll(2); fake_.keys = {v}; logf("m ctrl %c%s", v, fake_.shift ? " shift" : ""); }
  else if (what < 98) { at(real(10, w - 10), real(60, 680)); fake_.wheel = real(-3, 3); logf("m wheel"); }
  else if (what == 98) { static const char* WORDS[] = {"3", "-12.5", "99999999", "abc", "", "1e9", "0", "frog", "#FF8800"}; fake_.typed = WORDS[roll(int(std::size(WORDS)))]; if (roll(2)) fake_.keys = {VK_RETURN}; logf("m type %s", fake_.typed.c_str()); }
  else if (roll(20) == 0) { fake_.keys = {VK_F5}; logf("m play"); }
  return true;
}
#endif

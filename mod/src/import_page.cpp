// The page that opens levels made with other tools.
#include "editor.h"
#include <shellapi.h>
#include <algorithm>

namespace {
std::string lower(std::string s) { for (char& c : s) c = char(tolower(uint8_t(c))); return s; }
std::string title(const std::string& scene) { size_t a = scene.rfind('/') + 1; return scene.substr(a, scene.rfind('.') - a); }
/** 0: a whole level. 1: something else that may be one. 2: a part of a level. */
int rank(const std::string& s) { if (s.find("/subscene/") != s.npos || s.find("/page/") != s.npos || s.find("/brick") != s.npos) return 2; return s.find("/level/") != s.npos || s.find('/') == s.npos ? 0 : 1; }
std::string many(int n, const char* one, const char* more) { return std::to_string(n) + (n == 1 ? one : more); }
}

void Editor::importPage(Rect r) {
  float x = r.x + 40, w = r.w - 80, m = r.x + r.w / 2; auto& s = import_.state(); std::unique_lock hold(s.lock);
  if (importing_ && s.done) { bool open = importReport(r); hold.unlock(); if (open) openImport(); return; }
  ui_.label("Import a level", m, r.y + 42, 24, INK, .5f);
  if (importing_) { static const char* DOTS[] = {"", ".", "..", "..."}; ui_.label(std::string("Reading the level") + DOTS[int(ui_.time() * 3) % 4], m, r.y + 270, 18, INK, .5f); if (ui_.button("istop", {m - 80, r.y + 320, 160, 34}, "Cancel")) importing_ = false; return; }
  if (ui_.button("ifolder", {x, r.y + 70, 170, 34}, "Import folder", true)) { std::wstring f = folder_ + L"\\LevelEditor\\import"; CreateDirectoryW(f.c_str(), nullptr); ShellExecuteW(nullptr, L"open", f.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
  bool again = ui_.button("iagain", {x + 180, r.y + 70, 120, 34}, "Look again", false, !s.busy);
  ui_.textField("ifind", {x + 310, r.y + 73, 240, 28}, importFind_, "Search"); if (ui_.button("iback", {r.x + r.w - 40 - 110, r.y + 70, 110, 34}, "Back")) { page_ = Page::Levels; ui_.unfocus(); return; }
  ui_.label("Put the .ipk, .isc.ckd or cache folder from Ubi-Canvas in the import folder, then press Look again.", m, r.y + 124, 14, INK, .5f);
  if (again) { hold.unlock(); import_.look(folder_); return; }
  if (s.busy) return ui_.label("Looking for levels...", m, r.y + 290, 18, INK, .5f);
  std::string want = lower(importFind_); std::vector<const ImportJob::Found*> show; for (auto& f : s.found) if (want.empty() || lower(f.scene + " " + f.from).find(want) != std::string::npos) show.push_back(&f);
  if (show.empty()) return ui_.label(s.found.empty() ? "Nothing to import yet" : "Nothing with that name", m, r.y + 290, 18, INK, .5f);
  std::stable_sort(show.begin(), show.end(), [](auto* a, auto* b) { return rank(a->scene) < rank(b->scene); });
  float y = r.y + 146; const ImportJob::Found* pick = nullptr;
  ui_.scroll("imports", {x, y, w, r.y + r.h - 30 - y}, [&](float t) {
    float t0 = t; int last = -1;
    for (size_t k = 0; k < show.size(); k++) {
      auto& f = *show[k]; int now = rank(f.scene); if (now != last) { last = now; ui_.label(now == 0 ? "Levels" : now == 1 ? "Other scenes" : "Parts of levels", x + 4, t + 14, 15); t += 28; }
      if (t > r.y && t < r.y + r.h) {
        std::string id = std::to_string(k); auto row = ui_.row("imports", t); float lit = ui_.glow("im" + f.scene + f.from, ui_.hover({x, t, w - 14, 42})); gfx_.fill({x * ui_.s, t * ui_.s, (w - 14) * ui_.s, 42 * ui_.s}, fade(0xff406fb4, .2f * lit));
        ui_.labelFit(title(f.scene), x + 10 + 5 * lit, t + 14, 420, 16, INK); ui_.labelFit("From " + f.from + (f.added ? "" : ", a changed level of the game"), x + 10 + 5 * lit, t + 31, 480, 12, 0xff7a5030);
        if (ui_.button("im" + id, {x + w - 114, t + 6, 96, 30}, "Import")) pick = &f;
      }
      t += 46;
    }
    return t - t0;
  });
  if (pick) { ImportJob::Found f = *pick; importing_ = true; ui_.unfocus(); hold.unlock(); import_.open(folder_, f); }
}

/** What came along and what did not; true when it should be opened. The state is locked by the caller. */
bool Editor::importReport(Rect r) {
  auto& s = import_.state(); float m = r.x + r.w / 2, x = r.x + 90, y = r.y + 130;
  if (!s.error.empty()) {
    ui_.label("It cannot be imported", m, r.y + 42, 24, INK, .5f); ui_.label("Because " + s.error + ".", m, r.y + 250, 17, INK, .5f); if (ui_.button("rback", {m - 80, r.y + 320, 160, 36}, "Back")) importing_ = false; return false;
  }
  auto& q = s.report; ui_.label("Ready to open", m, r.y + 42, 24, INK, .5f); ui_.labelFit(s.level.name, m, r.y + 82, r.w - 100, 19, INK, .5f);
  auto line = [&](const std::string& t, bool good) { gfx_.fill({(x - 18) * ui_.s, (y - 5) * ui_.s, 10 * ui_.s, 10 * ui_.s}, good ? 0xff4d9a3c : 0xffe2742a); ui_.label(t, x, y, 15); y += 30; };
  line(many(q.objects, " object and ", " objects and ") + many(q.grounds, " piece of ground or scenery", " pieces of ground and scenery"), true);
  if (q.moving) line(many(q.moving, " object keeps its movement", " objects keep their movement"), true);
  if (q.still) line(many(q.still, " object moved in a way the editor cannot do. It stands still", " objects moved in a way the editor cannot do. They stand still"), false);
  if (q.simplified) line(many(q.simplified, " object had a special setting that was lost", " objects had special settings that were lost"), false);
  if (q.unknown) line(many(q.unknown, " object the editor does not know was left out", " objects the editor does not know were left out"), false);
  if (q.cut) line(many(q.cut, " object was left out: a level holds 5,000", " objects were left out: a level holds 5,000"), false);
  line("Music is not brought along. Choose it under Mood", false);
  if (!q.start) line("It has no Start. Place one before you play", false);
  if (!q.exit) line("It has no exit. Place one so it can be finished", false);
  ui_.label("This makes a new level. The file it came from stays as it is.", m, r.y + r.h - 100, 14, INK, .5f);
  if (ui_.button("ropen", {m - 170, r.y + r.h - 70, 160, 38}, "Open it", true)) { auto go = [this] { openImport(); }; if (stage_->state() == Stage::Editing && dirty_) { confirmText_ = "Leave the open level without saving it?"; confirm_ = go; page_ = Page::Confirm; } else return true; }
  if (ui_.button("rno", {m + 10, r.y + r.h - 70, 160, 38}, "Back")) importing_ = false;
  return false;
}
void Editor::openImport() {
  Level l; { auto& s = import_.state(); std::lock_guard g(s.lock); if (!s.done) return; l = std::move(s.level); s.done = false; }
  importing_ = false; cancel(); level_ = kept_ = l; forget(); chosen_.clear(); file_.clear(); dirty_ = true; visiting_ = false; page_ = Page::None; findStart(); startEditing();
}

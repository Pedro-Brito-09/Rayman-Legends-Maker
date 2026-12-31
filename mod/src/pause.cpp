// The editor's own pause menu, and its settings.
#include "editor.h"
#include <algorithm>
#include "changes.h"
#include "version.h"

void Editor::pauseMenu() { cancel(); pauseAt_ = 0; page_ = Page::Pause; }
void Editor::leaveEditor() {
  auto go = [this] { backToGame(); }; if (!dirty_) return go();
  confirmText_ = "Save \"" + level_.name.substr(0, 40) + "\" before you leave?"; confirm_ = [this, go] { save(); if (dirty_) page_ = Page::Pause; else go(); }; other_ = go; page_ = Page::Confirm;
}
void Editor::pausePage(Rect r) {
  struct Choice { const char *id, *text, *tip; bool can; };
  bool ready = level_.shareable() && problems_.empty();
  const Choice all[] = {{"resume", "Resume", "Back to editing (Esc)", true}, {"play", "Play level", "From the start (F5)", true}, {"save", dirty_ ? "Save *" : "Save", "Ctrl+S", true},
    {"share", level_.online.empty() ? "Share online" : "Update online", ready ? "Everyone can find and play it" : "First fix what About level lists, and finish it from the start", true}, {"mine", "My levels", "Open, create and import levels", true}, {"online", "Online levels", "Play what others made", true},
    {"settings", "Settings", "Sounds, grid and snapping", true}, {"help", "Controls", "Everything the mouse and keys do (F1)", true}, {"news", "What's new", "What changed in each version", true}, {"leave", "Exit to gallery", "Back to the game. Asks about unsaved changes", true}};
  constexpr int N = int(std::size(all)); float cx = r.x + r.w / 2, y = r.y + 78; ui_.label("Pause", cx, r.y + 38, 26, INK, .5f); ui_.labelFit(level_.name, cx, r.y + 62, r.w - 60, 14, 0xff7a5030, .5f);
  int go = -1; if (ui_.in.key(VK_DOWN)) { pauseAt_ = (pauseAt_ + 1) % N; ui_.noise(Sound::Hover); } if (ui_.in.key(VK_UP)) { pauseAt_ = (pauseAt_ + N - 1) % N; ui_.noise(Sound::Hover); } if (ui_.in.key(VK_RETURN)) { go = pauseAt_; ui_.noise(Sound::Click); }
  bool stirred = ui_.in.x != pauseX_ || ui_.in.y != pauseY_; pauseX_ = ui_.in.x; pauseY_ = ui_.in.y; // the mouse only chooses when it moves, so that it does not fight the arrow keys
  for (int k = 0; k < N; k++, y += 45) {
    Rect b{cx - 130, y, 260, 38}; if (stirred && ui_.hover(b)) pauseAt_ = k; if (ui_.hover(b)) ui_.tip(all[k].tip); float lit = ui_.glow(std::string("pm") + all[k].id, pauseAt_ == k);
    ui_.grow(b, 1 + .05f * lit); if (ui_.button(std::string("p") + all[k].id, b, all[k].text, pauseAt_ == k, all[k].can)) go = k; ui_.g.pop();
  }
  if (go < 0) return; std::string id = all[go].id;
  if (id == "resume") page_ = Page::None; else if (id == "play") { page_ = Page::None; play(false); } else if (id == "save") save(); else if (id == "share") { goLevelPage(); if (ready) share(); }
  else if (id == "mine") goLevels(false); else if (id == "online") goBrowse(); else if (id == "settings") page_ = Page::Settings; else if (id == "help") page_ = Page::Help; else if (id == "news") openNews(); else leaveEditor();
}
void Editor::changesPage(Rect r) {
  const float x = r.x + 60, w = r.w - 120, top = r.y + 76; ui_.label("What's new", r.x + r.w / 2, r.y + 42, 24, INK, .5f);
  ui_.scroll("news", {x, top, w, r.y + r.h - 76 - top}, [&](float y) {
    const float from = y;
    for (auto& c : CHANGES) {
      auto row = ui_.row("news", y); const bool now = !strcmp(c.version, EDITOR_VERSION); ui_.label(std::string("Version ") + c.version + (now ? "  (this one)" : ""), x + 6, y + 14, 19, now ? 0xffb05a00 : 0xff1c4a90); y += 34;
      for (auto* l : c.lines) { gfx_.fill({(x + 14) * ui_.s, (y + 9) * ui_.s, 5 * ui_.s, 5 * ui_.s}, 0xff7a5030); ui_.labelFit(l, x + 30, y + 11, w - 56, 16, INK); y += 25; } y += 16;
    }
    return y - from;
  });
  if (ui_.button("back", {r.x + r.w / 2 - 70, r.y + r.h - 58, 140, 36}, "Back", true)) page_ = newsFrom_;
}
void Editor::openNews() { newsFrom_ = page_; page_ = Page::Changes; ui_.scrollTo("news", 0); ui_.replay("news"); }
void Editor::settingsPage(Rect r) {
  float cx = r.x + r.w / 2, x = cx - 130, y = r.y + 92; ui_.label("Settings", cx, r.y + 42, 26, INK, .5f); auto keep = [&](const char* name, Value v) { settings_.at(name) = v; store_.saveSettings(settings_); };
  bool on = !settings_.find("sounds") || settings_["sounds"].truthy(); if (ui_.checkbox("psounds", {x, y, 260, 26}, "Editor sounds", on)) { keep("sounds", on); if (on) { sounds_.volume = bridge::effectsVolume(); ui_.noise(Sound::Place); } } y += 44;
  if (ui_.checkbox("psnap", {x, y, 260, 26}, "Snap objects to the grid", snap_)) keep("snap", snap_); y += 44;
  if (bool shown = grid_; ui_.checkbox("pgrid", {x, y, 260, 26}, "Show the grid", shown)) showGrid(shown); y += 50;
  ui_.label("Size of the grid", x, y + 14, 15); char t[24]; snprintf(t, 24, "%g", double(step_)); ui_.label(t, x + 205, y + 14, 17, INK, .5f);
  if (ui_.iconButton("pless", {x + 146, y, 28, 28}, Icon::Left, false, step_ > .25f)) { step_ /= 2; keep("step", step_); } if (ui_.iconButton("pmore", {x + 236, y, 28, 28}, Icon::Right, false, step_ < 4)) { step_ *= 2; keep("step", step_); }
  y += 46; const bool own = !settings_.find("update") || settings_["update"].truthy(); if (bool to = own; ui_.checkbox("pupdate", {x, y, 260, 26}, "Update by itself", to)) { keep("update", to); if (to) lookForUpdate(true); } if (ui_.hover({x, y, 260, 26})) ui_.tip("Asks GitHub for a newer version when the game starts and every 5 minutes while it is open");
  y += 44; if (bool to = presenceOn_; ui_.checkbox("ppresence", {x, y, 260, 26}, "Show in Discord", to)) { keep("presence", to); presenceOn_ = to; } if (ui_.hover({x, y, 260, 26})) ui_.tip("Your Discord status says which level you play, or that you are in the editor");
  ui_.labelFit(updateState(), cx, y + 46, r.w - 50, 14, 0xff7a5030, .5f);
  if (ui_.button("back", {cx - 70, r.y + r.h - 60, 140, 36}, "Back", true)) page_ = Page::Pause;
}

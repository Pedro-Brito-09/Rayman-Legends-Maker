// The mod keeps itself up to date: with every start of the game and every five minutes from then on it asks GitHub, and puts a newer version in place for the next start.
#include "editor.h"
#include <windows.h>
#include <mutex>
#include <thread>
#include "release.h"
#include "version.h"

#ifdef RELEASE_TEST
constexpr uint64_t EVERY = 15'000;
#else
constexpr uint64_t EVERY = 5 * 60'000;
#endif

struct Editor::Update { std::mutex lock; bool busy = false; std::string ready, bad; uint64_t next = 0; }; // ready: the version that waits for the next start
/** Does not keep the game waiting. */
void Editor::lookForUpdate(bool asked) {
  if (!update_) { update_ = std::make_shared<Update>(); release::tidy(folder_); }
  static_assert(EVERY >= 15'000); update_->next = GetTickCount64() + EVERY; // a member of Editor by the same name once made it ask without end
#if defined(EDITOR_TEST) && !defined(RELEASE_TEST)
  return; // a test build must not turn into another one
#endif
  if (!asked) { const Value s = store_.settings(false); if (s.find("update") && !s["update"].truthy()) return; }
  { std::lock_guard<std::mutex> hold(update_->lock); if (update_->busy) return; update_->busy = true; update_->bad.clear(); }
  std::string had; { std::lock_guard<std::mutex> hold(update_->lock); had = update_->ready; } // one can come out while another already waits
  std::thread([u = update_, folder = folder_, had] {
    release::Found f; Bytes dll; std::string bad = release::newest(f), done = had;
    if (bad.empty() && release::newer(f.version, had.empty() ? EDITOR_VERSION : had)) {
      const std::string there = release::installed(folder);
      if (there == f.version) done = there; else if (there != EDITOR_VERSION && there != had) bad = "dinput8.dll was changed meanwhile"; else if (bad = release::get(f, dll); bad.empty()) if (bad = release::put(folder, dll); bad.empty()) done = f.version;
    }
    logf("update: %s", !bad.empty() ? bad.c_str() : done == had ? "nothing newer" : (done + " is in place for the next start").c_str());
    std::lock_guard<std::mutex> hold(u->lock); u->busy = false; u->ready = done; u->bad = bad;
  }).detach();
}
/** Looks again when it is time, and says it once for each version, as soon as the editor is open. */
void Editor::tellUpdate() {
  if (update_ && GetTickCount64() >= update_->next) lookForUpdate();
  if (!open_ || !update_ || messageTime_ > 0) return; std::lock_guard<std::mutex> hold(update_->lock); if (update_->ready == updateTold_) return;
  updateTold_ = update_->ready; say("Version " + update_->ready + " is installed. Restart the game to use it"); messageTime_ = 8;
}
/** For the settings. */
std::string Editor::updateState() const {
  const std::string now = "Version " EDITOR_VERSION; if (!update_) return now; std::lock_guard<std::mutex> hold(update_->lock);
  return update_->busy ? now + ", looking for a newer one..." : !update_->ready.empty() ? now + ". " + update_->ready + " comes with the next start" : !update_->bad.empty() ? now + ". Could not look for a newer one" : now;
}

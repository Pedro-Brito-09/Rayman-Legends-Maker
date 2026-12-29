// Runs to race against on the levels of others: keeping one's own, sending it to the level server, and choosing whose ghost runs along.
#include "editor.h"
#include <windows.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr size_t MOST_SENT = 256 << 10; // the server takes no bigger ones
long long msOf(double s) { return std::llround(s * 1000); }
}

std::wstring Editor::runFile(const std::string& name) const { std::wstring n; for (char c : name.substr(0, 60)) n += isalnum(uint8_t(c)) || c == '-' || c == '_' ? wchar_t(c) : L'_'; return store_.runs() + n + L".ghost"; }
/** Keeps the run of a best time, in place of an older one. Without a recording the old one goes, as it no longer shows the best time. */
bool Editor::keepRun(const std::string& name, const Replay& run) {
  if (name.empty()) return false; if (run.empty()) { DeleteFileW(runFile(name).c_str()); return false; }
  CreateDirectoryW(store_.runs().c_str(), nullptr); return Store::write(runFile(name), run.pack());
}
/** Remembers that the server does not have this run yet. */
void Editor::owe(const std::string& id, int rev) { settings_.at("unsent").at(id) = rev; store_.saveSettings(settings_); }
/** Sends a run with the time it took. `done` hears whether the server has the time now. */
void Editor::sendRun(const std::string& id, std::function<void(int status)> done) {
  std::string bytes; int rev = settings_["unsent"][id.c_str()].i(); auto paid = [this, id] { if (settings_["unsent"].find(id)) { settings_.at("unsent").erase(id); store_.saveSettings(settings_); } };
  if (!Store::read(runFile(id), bytes) || bytes.empty() || bytes.size() > MOST_SENT) { paid(); return done(400); }
  online_.ask("POST", "/levels/" + id + "/ghost?rev=" + std::to_string(rev), bytes, [paid, done](int status, const Value&, const std::string&) { if (status == 200 || status == 400 || status == 403 || status == 404) paid(); done(status); }, true);
}
/** One after the other, those that could not be sent when they were made. */
void Editor::sendUnsent() {
  if (!ghosts_ || who_.empty() || sendingRuns_ || !settings_["unsent"].isObject() || !settings_["unsent"].size()) return;
  sendingRuns_ = true; std::string id = settings_["unsent"].members().front().first; sendRun(id, [this](int status) { sendingRuns_ = false; if (status == 200 || status == 400 || status == 403 || status == 404) sendUnsent(); });
}
void Editor::raceNobody() { raceAsk_++; rivalMs_ = 0; rivalName_.clear(); if (stage_) stage_->race.against({}); }
void Editor::raceWith(Replay run, const std::string& name) { rivalMs_ = run.ms; rivalName_ = name; stage_->race.against(std::move(run)); if (!open_) sayRival(); }
void Editor::sayRival() { if (rivalMs_) say(rivalName_.empty() ? "Racing your best, " + clock(double(rivalMs_) / 1000) : "Racing " + rivalName_ + ", " + clock(double(rivalMs_) / 1000)); }
void Editor::fetchRun(const std::string& id, const std::string& who, const std::string& name, std::function<void()> failed) {
  int mine = raceAsk_; online_.ask("GET", "/levels/" + id + "/ghost/" + Online::escape(who), "", [this, mine, name, failed](int status, const Value& v, const std::string& bytes) {
    if (mine != raceAsk_) return; Replay r; if (status == 200 && Replay::unpack(bytes, r) && !r.empty()) return raceWith(std::move(r), name);
    if (failed) failed(); else say(status == 200 ? "This ghost needs a newer version of the editor" : "No ghost: " + v["error"].str(), true);
  }, true);
}
/** Before a level of the browser is played. The ghost may also come a little after the start; it then joins where it would be. */
void Editor::chooseRival(const std::string& id) {
  raceNobody(); Rival pick = std::move(pick_); pick_ = {}; if (!pick.who.empty()) return fetchRun(id, pick.who, pick.name);
  if (raceMode() == 1) {
    auto here = [this, id] { std::string b; Replay r; if (Store::read(runFile(id), b) && Replay::unpack(b, r) && !r.empty()) raceWith(std::move(r), ""); };
    std::string b; Replay r; bool have = Store::read(runFile(id), b) && Replay::unpack(b, r) && !r.empty(); double best = bestOf(id).time; if (best <= 0) return;
    if (have && msOf(best) == r.ms) return raceWith(std::move(r), ""); if (ghosts_ && !me_.empty()) fetchRun(id, me_, "", here); else if (have) raceWith(std::move(r), ""); // the best one may be from another PC
  } else if (raceMode() == 2 && ghosts_) {
    int mine = raceAsk_; online_.ask("GET", "/levels/" + id + "/times", "", [this, id, mine](int status, const Value& v, const std::string&) {
      if (mine != raceAsk_ || status != 200) return; for (auto& t : v["times"].items()) if (t["ghost"].truthy()) return fetchRun(id, t["who"].str().substr(0, 10), t["you"].truthy() ? "" : t["name"].str().substr(0, 40));
    });
  }
}
int Editor::raceMode() const { const Value* v = settings_.find("race"); return v ? std::clamp(v->i(), 0, 2) : 1; }
void Editor::raceButton(Rect r) {
  constexpr const char* WHO[] = {"Ghost: nobody", "Ghost: your best", "Ghost: the fastest"}; int m = raceMode();
  if (ui_.button("race", r, WHO[m], m > 0)) { settings_.at("race") = (m + 1) % 3; store_.saveSettings(settings_); }
  if (ui_.hover(r)) ui_.tip("Who runs along when you play. Click for the next, or press Race next to a time");
}

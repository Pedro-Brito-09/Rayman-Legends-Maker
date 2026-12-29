// Runs to race against on the levels of others: keeping one's own, sending it to the level server, and choosing whose ghost runs along.
#include "editor.h"
#include <windows.h>
#include <algorithm>
#include <cmath>

namespace {
long long msOf(double s) { return std::llround(s * 1000); }
}

std::wstring Editor::runFile(const std::string& name) const { std::wstring n; for (char c : name.substr(0, 60)) n += isalnum(uint8_t(c)) || c == '-' || c == '_' ? wchar_t(c) : L'_'; return store_.runs() + n + L".ghost"; }
/** Keeps the run of a best time, in place of an older one. Without a recording the old one goes, as it no longer shows the best time. */
bool Editor::keepRun(const std::string& name, const Replay& run) {
  if (name.empty()) return false; if (run.empty()) { DeleteFileW(runFile(name).c_str()); return false; }
  CreateDirectoryW(store_.runs().c_str(), nullptr); return Store::write(runFile(name), run.pack());
}
/** The times, in thousandths, that are this player's best on some list of a level. */
std::vector<long long> Editor::bestTimes(const std::string& id) const { std::vector<long long> all; for (double t : {bestOf(id).time, specialOf(id, AllTeensies).time, specialOf(id, MostLums).time}) if (t > 0 && std::find(all.begin(), all.end(), msOf(t)) == all.end()) all.push_back(msOf(t)); return all; }
/** The run of one's own that took this long, packed. Until version 1.9.8 there was one for each level, in a file without the time. */
std::string Editor::runOf(const std::string& id, long long ms) const {
  for (auto& name : {id + "-" + std::to_string(ms), id}) { std::string b; Replay r; if (Store::read(runFile(name), b) && Replay::unpack(b, r) && !r.empty() && r.ms == ms) return b; } return "";
}
/** After the bests of a level changed: keeps the new run if it made one of them, once however many, and lets go of runs that are nobody's best now. */
void Editor::keepRuns(const std::string& id, const std::vector<long long>& before, const Replay& run) {
  const auto now = bestTimes(id); auto held = [&](long long ms) { return std::find(now.begin(), now.end(), ms) != now.end(); };
  if (!run.empty() && held(run.ms)) keepRun(id + "-" + std::to_string(run.ms), run);
  for (long long ms : before) if (!held(ms)) { if (!runOf(id, ms).empty()) DeleteFileW(runFile(id).c_str()); DeleteFileW(runFile(id + "-" + std::to_string(ms)).c_str()); }
}
/** Remembers that the server does not have this run yet. */
void Editor::owe(const std::string& id, int rev) { settings_.at("unsent").at(id) = rev; store_.saveSettings(settings_); }
/** Sends a run with the time it took. `done` hears whether the server has the time now. */
void Editor::sendRun(const std::string& id, std::function<void(int status)> done) {
  std::string bytes = runOf(id, msOf(bestOf(id).time)); int rev = settings_["unsent"][id.c_str()].i(); auto paid = [this, id] { if (settings_["unsent"].find(id)) { settings_.at("unsent").erase(id); store_.saveSettings(settings_); } };
  if (bytes.empty() || bytes.size() > MOST_SENT) { paid(); return done(400); }
  online_.ask("POST", "/levels/" + id + "/ghost?rev=" + std::to_string(rev), bytes, [paid, done](int status, const Value&, const std::string&) { if (status == 200 || status == 400 || status == 403 || status == 404) paid(); done(status); }, true);
}
/** Sends the runs of the other lists, one after the other. `done` hears whether the server answered all of them. */
void Editor::sendRuns(const std::string& id, std::vector<Upload> all, std::function<void(bool sent)> done) {
  if (all.empty()) return done(true); Upload u = std::move(all.back()); all.pop_back();
  online_.ask("POST", "/levels/" + id + "/ghost?" + u.query, u.bytes, [this, id, all, done](int status, const Value&, const std::string&) { if (status == 200 || status == 400 || status == 403 || status == 404) sendRuns(id, all, done); else done(false); }, true);
}
/** One after the other, those that could not be sent when they were made. */
void Editor::sendUnsent() {
  if (!ghosts_ || who_.empty() || sendingRuns_ || !settings_["unsent"].isObject() || !settings_["unsent"].size()) return;
  sendingRuns_ = true; std::string id = settings_["unsent"].members().front().first; sendRun(id, [this](int status) { sendingRuns_ = false; if (status == 200 || status == 400 || status == 403 || status == 404) sendUnsent(); });
}
void Editor::raceNobody() { raceAsk_++; racing_.clear(); if (stage_) stage_->race.alone(); }
void Editor::raceWith(Replay run, const std::string& name) {
  const uint32_t ms = run.ms; for (auto& r : racing_) if (r.name == name && r.ms == ms) return; // the same run, from another list
  if (!stage_->race.against(std::move(run))) return say("No room for the ghost of " + (name.empty() ? "you" : name) + ". Four characters fit", true);
  racing_.push_back({name, ms}); if (!open_ && !watching_) sayRival();
}
void Editor::sayRival() {
  if (racing_.empty()) return; if (racing_.size() == 1) return say((racing_[0].name.empty() ? "Racing your best, " : "Racing " + racing_[0].name + ", ") + clock(double(racing_[0].ms) / 1000));
  std::string all; for (size_t k = 0; k < racing_.size(); k++) all += (!k ? "" : k + 1 == racing_.size() ? " and " : ", ") + (racing_[k].name.empty() ? "your best" : racing_[k].name.substr(0, 20)); say("Racing " + all);
}
std::string Editor::beaten(double seconds) const {
  const long long ms = msOf(seconds); if (racing_.empty() || (racing_.size() == 1 && racing_[0].name.empty())) return "";
  if (racing_.size() > 1) { size_t n = 0; for (auto& r : racing_) n += ms < r.ms; return ". You beat " + (n == racing_.size() ? n == 2 ? "both" : "all " + std::to_string(n) : std::to_string(n) + " of " + std::to_string(racing_.size())) + " ghosts"; }
  const long long apart = ms - racing_[0].ms; if (!apart) return ". As fast as " + racing_[0].name; char b[32]; snprintf(b, sizeof b, "%lld.%03lld s ", std::abs(apart) / 1000, std::abs(apart) % 1000); return ". " + std::string(b) + (apart < 0 ? "faster than " : "slower than ") + racing_[0].name;
}
void Editor::fetchRun(const std::string& id, const Rival& of, std::function<void(Replay, const std::string&)> done) {
  int mine = raceAsk_; online_.ask("GET", "/levels/" + id + "/ghost/" + Online::escape(of.who) + (of.list == AllTeensies ? "?of=all" : of.list == MostLums ? "?of=lums" : ""), "", [this, mine, done](int status, const Value& v, const std::string& bytes) {
    if (mine != raceAsk_) return; Replay r; if (status == 200 && Replay::unpack(bytes, r) && !r.empty()) return done(std::move(r), "");
    done({}, status == 200 ? "This ghost needs a newer version of the editor" : "No ghost: " + v["error"].str());
  }, true);
}
/** Before a level of the browser is played. The ghost may also come a little after the start; it then joins where it would be. */
void Editor::chooseRival(const std::string& id) {
  raceNobody(); const auto picks = std::move(pick_); pick_.clear(); auto race = [this](const std::string& name) { return [this, name](Replay r, const std::string& why) { if (r.empty()) say(why, true); else raceWith(std::move(r), name); }; };
  if (!picks.empty()) { for (auto& p : picks) fetchRun(id, p, race(p.name)); return; }
  if (raceMode() == 1) {
    double best = bestOf(id).time; if (best <= 0) return; Replay r; if (std::string b = runOf(id, msOf(best)); !b.empty() && Replay::unpack(b, r)) return raceWith(std::move(r), "");
    auto here = [this, id] { std::string b; Replay old; if (Store::read(runFile(id), b) && Replay::unpack(b, old) && !old.empty()) raceWith(std::move(old), ""); }; if (ghosts_ && !me_.empty()) fetchRun(id, {me_, ""}, [this, here](Replay r, const std::string&) { if (r.empty()) here(); else raceWith(std::move(r), ""); }); else here(); // the best one may be from another PC
  } else if (raceMode() == 2 && ghosts_) {
    int mine = raceAsk_; online_.ask("GET", "/levels/" + id + "/times", "", [this, id, mine, race](int status, const Value& v, const std::string&) {
      if (mine != raceAsk_ || status != 200) return; for (auto& t : v["times"].items()) if (t["ghost"].truthy()) { const std::string name = t["you"].truthy() ? "" : t["name"].str().substr(0, 40); return fetchRun(id, {t["who"].str().substr(0, 10), name}, race(name)); }
    });
  }
}
int Editor::raceMode() const { const Value* v = settings_.find("race"); return v ? std::clamp(v->i(), 0, 2) : 1; }
void Editor::raceButton(Rect r) {
  constexpr const char* WHO[] = {"Ghost: nobody", "Ghost: your best", "Ghost: the fastest"}; int m = raceMode();
  if (ui_.button("race", r, WHO[m], m > 0)) { settings_.at("race") = (m + 1) % 3; store_.saveSettings(settings_); }
  if (ui_.hover(r)) ui_.tip("Who runs along when you play. Click for the next, or press Race next to a time");
}

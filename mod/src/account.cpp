// The player's Discord account: linking it, and the best times that belong to it.
#include "editor.h"
#include <shellapi.h>
#include <objbase.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <thread>

namespace {
constexpr uint32_t BROWN = 0xff7a5030;
bool plain(const std::string& s, const char* set, size_t most) { return !s.empty() && s.size() <= most && s.find_first_not_of(set) == std::string::npos; }
}

/** Reads the account for the server in use. A sign-in never goes to another server than the one it came from. */
void Editor::readAccount() {
  if (accountOf_ == server_) return;
  accountOf_ = server_; synced_ = false; const Value& a = settings_["accounts"].find(server_) ? *settings_["accounts"].find(server_) : Value(); std::string token = Online::unlock(a["token"].str());
  who_ = token.empty() ? "" : a["name"].str().substr(0, 40); online_.signIn(token);
}
void Editor::forgetAccount() { if (settings_["accounts"].find(server_)) { settings_.at("accounts").erase(server_); store_.saveSettings(settings_); } who_.clear(); online_.signIn(""); }
/** True if the server wants to know who this is; then the player is asked to link. */
bool Editor::needsAccount(int status) {
  if (status != 401) return false;
  if (page_ != Page::Link) startLink(); return true;
}
void Editor::openLink() {
  std::string url = server_ + "/login/" + link_; bool web = url.starts_with("https://") || url.starts_with("http://"); for (char c : url) web &= isalnum(uint8_t(c)) || strchr(":/.-_[]", c);
  if (!web) return say("That server address does not work in a browser", true);
  openWeb(url);
}
/** At the bottom right of the pages with levels. */
void Editor::discordButton(Rect page) { Rect b{page.x + page.w - 176, page.y + page.h - 54, 136, 28}; if (ui_.button("discord", b, "Discord server")) openWeb("https://discord.gg/FPz3BGuKuG"); if (ui_.hover(b)) ui_.tip("Opens the mod's Discord server in your browser"); }
void Editor::openWeb(const std::string& url) {
  openPath(std::wstring(url.begin(), url.end()));
}
/** Opens a page, file or folder as Windows would. The only place that does, so that tests never open anything. */
void Editor::openPath(const std::wstring& what, const std::wstring& with) {
#if defined(EDITOR_TEST) || defined(PANELS)
  logf("LINK %ls %ls", what.c_str(), with.c_str());
#else
  std::thread([what, with] { CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); ShellExecuteW(nullptr, L"open", what.c_str(), with.empty() ? nullptr : with.c_str(), nullptr, SW_SHOWNORMAL); CoUninitialize(); }).detach();
#endif
}
void Editor::startLink() {
  connect(); if (page_ != Page::Link) linkFrom_ = page_; page_ = Page::Link; link_.clear(); online_.ticket.clear(); int mine = ++linkAsk_;
  online_.ask("POST", "/login", "", [this, mine](int status, const Value& v, const std::string&) {
    if (mine != linkAsk_ || page_ != Page::Link) return;
    if (status != 200 || !plain(v["link"].str(), "0123456789abcdef", 32) || !plain(v["ticket"].str(), "0123456789abcdef.", 80)) { page_ = linkFrom_; return say(status == 200 ? "The level server answered something unknown" : v["error"].str(), true); }
    link_ = v["link"].str(); linkCode_ = v["code"].str().substr(0, 8); online_.ticket = v["ticket"].str(); linkNext_ = GetTickCount() + 2000; openLink();
  });
}
/** Every frame: asks now and then whether the player is done in the browser. */
void Editor::watchLink() {
  if (link_.empty()) return;
  if (page_ != Page::Link) { link_.clear(); online_.ticket.clear(); linkAsk_++; return; } // given up
  if (int(GetTickCount() - linkNext_) < 0) return;
  linkNext_ = GetTickCount() + 60000; int mine = linkAsk_;
  online_.ask("GET", "/login", "", [this, mine](int status, const Value& v, const std::string&) {
    if (mine != linkAsk_) return;
    if (status == 200 && v["waiting"].truthy()) { linkNext_ = GetTickCount() + 2000; return; } if (status == 0) { linkNext_ = GetTickCount() + 5000; return; }
    link_.clear(); online_.ticket.clear(); linkAsk_++; if (page_ == Page::Link) page_ = linkFrom_;
    if (status != 200 || !plain(v["token"].str(), "0123456789abcdef.", 200)) return say(status == 200 ? "The level server answered something unknown" : v["error"].str(), true);
    Value a = Value::object({{"name", v["name"].str().substr(0, 40)}, {"token", Online::lock(v["token"].str())}}); settings_.at("accounts").at(server_) = a; who_ = a["name"].str(); online_.signIn(v["token"].str());
    learnTimes(v); store_.saveSettings(settings_); synced_ = false; syncTimes(); bool again = page_ == Page::Profile; say(again ? "Your profile is up to date" : linkFrom_ == Page::Level ? "Linked. Hello, " + who_ + ". Now share your level" : "Linked. Hello, " + who_); if (page_ == Page::Browse || (page_ == Page::Levels && mineShown())) listWait_ = .1f; if (page_ == Page::Details) fetchTimes(timesOf_); if (page_ == Page::Profile && !me_.empty()) { profile_ = Value(); fetchProfile(me_); }
  });
}
Editor::Best Editor::bestOf(const std::string& id) const { const Value& v = settings_["done"][id.c_str()]; return v.isArray() ? Best{v[0].num(), v[1].i(), std::clamp(v[2].i(), 0, 5)} : Best{v.num(), 0}; }
void Editor::keepBest(const std::string& id, Best b) { settings_.at("done").at(id) = b.vote ? Value::array({b.time, b.rev, b.vote}) : Value::array({b.time, b.rev}); }
/** A moderator took these times off: this player starts over on that level, here too. */
void Editor::forgetTime(const std::string& id, const Value& off) {
  long long mine = std::llround(bestOf(id).time * 1000); if (mine <= 0) return; const auto before = bestTimes(id);
  for (auto& t : off.items()) if (std::llround(t.num() * 1000) == mine) { settings_.at("done").erase(id); if (settings_["unsent"].find(id)) settings_.at("unsent").erase(id); if (settings_["runs"].find(id)) settings_.at("runs").erase(id); keepRuns(id, before, {}); store_.saveSettings(settings_); return; }
}
static const char* const SPECIAL[] = {"", "all", "lums"};
Editor::Special Editor::specialOf(const std::string& id, List list) const { const Value& v = settings_["runs"][id.c_str()][SPECIAL[list]]; return {v[0].num(), v[1].i(), v[2].i()}; }
void Editor::keepSpecial(const std::string& id, List list, const Special& s) { Value& v = settings_.at("runs").at(id); if (s.time > 0) v.at(SPECIAL[list]) = Value::array({s.time, s.rev, s.lums}); else if (v.find(SPECIAL[list])) v.erase(SPECIAL[list]); }
int Editor::noteSpecials(const std::string& id, double time, int rev, Stage::Haul haul) {
  int better = 0; const Special all = specialOf(id, AllTeensies), lums = specialOf(id, MostLums);
  if (haul.all && !(all.time > 0 && all.time <= time)) { keepSpecial(id, AllTeensies, {time, rev, 0}); better |= NewAll; }
  if (haul.lums >= 0 && !(lums.time > 0 && (lums.lums > haul.lums || (lums.lums == haul.lums && lums.time <= time)))) { keepSpecial(id, MostLums, {time, rev, haul.lums}); better |= NewLums; }
  if (better) { settings_.at("runs").at(id).at("owed") = better | settings_["runs"][id.c_str()]["owed"].i(); store_.saveSettings(settings_); } return better;
}
/** Sends what the server does not have yet of those two. */
void Editor::sendSpecials(const std::string& id, std::function<void()> done) {
  const int owed = settings_["runs"][id.c_str()]["owed"].i(); if (!categories_ || who_.empty() || !owed) { if (done) done(); return; }
  const Special all = specialOf(id, AllTeensies), lums = specialOf(id, MostLums); auto ms = [](double t) { return std::llround(t * 1000); }; const bool tellAll = (owed & NewAll) && all.time > 0, tellLums = (owed & NewLums) && lums.time > 0;
  std::vector<Upload> runs; auto add = [&](const Special& s, const std::string& of) { if (ms(s.time) == ms(bestOf(id).time)) return; std::string b = runOf(id, ms(s.time)); if (!b.empty() && b.size() <= MOST_SENT) runs.push_back({"rev=" + std::to_string(s.rev) + of, std::move(b)}); }; // the run of the best time goes by itself
  const std::string count = "&lums=" + std::to_string(lums.lums); const bool one = tellAll && tellLums && ms(all.time) == ms(lums.time); if (listRuns_) { if (tellAll) add(all, "&all=1" + (one ? count : "")); if (tellLums && !one) add(lums, count); }
  Value v = Value::object(); if (tellAll) v.at("all") = Value::array({all.time, all.rev}); if (tellLums) v.at("lums") = Value::array({lums.lums, lums.time, lums.rev});
  sendRuns(id, std::move(runs), [this, id, v, all, lums, done](bool sent) { if (!sent) { if (done) done(); return; } // all of it again with the next start
  online_.ask("POST", "/levels/" + id + "/run", v.dump(), [this, id, all, lums, done](int status, const Value&, const std::string&) {
    const Special a = specialOf(id, AllTeensies), l = specialOf(id, MostLums); const bool same = a.time == all.time && l.time == lums.time && l.lums == lums.lums; // or there is a newer one by now
    if (same && (status == 200 || status == 400 || status == 403 || status == 404) && settings_["runs"].find(id)) { settings_.at("runs").at(id).erase("owed"); store_.saveSettings(settings_); } if (done) done();
  }); });
}
/** Takes over from a leaderboard what the server has of this player: made on another PC, or taken off by a moderator. */
void Editor::learnSpecials(const std::string& id, const Value& v) {
  constexpr size_t SHOWN = 50; if (who_.empty() || !v["lums"].isArray() || settings_["runs"][id.c_str()]["owed"].i()) return; bool changed = false; const auto before = bestTimes(id);
  for (List list : {AllTeensies, MostLums}) { const auto& rows = v[SPECIAL[list]].items(); Special s; for (auto& t : rows) if (t["you"].truthy()) s = {t["time"].num(), t["rev"].i(), t["lums"].i()}; const Special was = specialOf(id, list); if ((s.time <= 0 && (rows.size() >= SHOWN || was.time <= 0)) || (s.time == was.time && s.lums == was.lums)) continue; keepSpecial(id, list, s); changed = true; }
  if (changed) { keepRuns(id, before, {}); store_.saveSettings(settings_); }
}
/** Takes over better times from the server, so that they are there on every PC. */
void Editor::learnTimes(const Value& v) { maker_ = v["code"].str().substr(0, 12); me_ = v["who"].str().substr(0, 10); for (auto& [id, t] : v["off"].members()) forgetTime(id, t); for (auto& [id, t] : v["done"].members()) if (id.size() < 40 && t[0].num() > 0) { Best b = bestOf(id); if (!(b.time > 0 && b.time <= t[0].num())) { b.time = t[0].num(); b.rev = t[1].i(); } b.vote = std::clamp(t[2].i(), 0, 5); const auto before = bestTimes(id); keepBest(id, b); if (bestTimes(id) != before) keepRuns(id, before, {}); } }
/** Once per start: sends the best times made here, also those from before linking. */
void Editor::syncTimes() {
  if (synced_ || who_.empty()) return;
  synced_ = true; Value done = settings_["done"].isObject() ? settings_["done"] : Value::object();
  online_.ask("POST", "/me", Value::object({{"done", done}}).dump(), [this](int status, const Value& v, const std::string&) { if (status == 200) { learnTimes(v); store_.saveSettings(settings_); sendUnsent(); std::vector<std::string> owed; for (auto& [id, r] : settings_["runs"].members()) if (r["owed"].i() && owed.size() < 20) owed.push_back(id); for (auto& id : owed) sendSpecials(id); } else if (status != 401) synced_ = false; });
}
/** A level from the browser was finished. */
void Editor::finishedOnline(const std::string& id, float seconds, int rev, const Replay& run, Stage::Haul haul) {
  if (id.empty() || seconds <= 0) return;
  const auto before = bestTimes(id); int vote = bestOf(id).vote; double was = bestOf(id).time, now = std::max(1LL, std::llround(double(seconds) * 1000)) / 1000.; bool better = !(was > 0 && was <= now); std::string text = "Finished in " + clock(now) + (haul.lums > 0 ? " with " + std::to_string(haul.lums) + (haul.lums == 1 ? " lum" : " lums") : ""); const Special lumsWas = specialOf(id, MostLums), allWas = specialOf(id, AllTeensies); const int special = noteSpecials(id, now, rev, haul), tell = special | (better ? NewTime : 0);
  if (better) { cheer(was > 0 ? "New best!" : "Level finished!", now); keepBest(id, {now, rev, vote}); if (!run.empty()) owe(id, rev); else if (settings_["unsent"].find(id)) settings_.at("unsent").erase(id); store_.saveSettings(settings_); } if (tell) keepRuns(id, before, run); if (better ? was > 0 : !special) text += better ? ". A new best! It was " + clock(was) : ". Your best is " + clock(was);
  if (!categories_ || who_.empty()) { if ((special & NewLums) && lumsWas.time > 0) text += lumsWas.lums < haul.lums ? ". Your most lums yet" : ". Your fastest with that many lums"; if (special & NewAll) text += allWas.time > 0 ? ". Your fastest with every Teensy" : ". You freed every Teensy"; } // otherwise the places on the lists follow and say it
  say(text + beaten(now));
  if (skullsOn_ && !vote && !who_.empty() && page_ == Page::Details && !detail_["mine"].truthy()) page_ = Page::Rate;
  if (who_.empty()) return fetchTimes(id); auto rest = [this, id, tell](bool sent) { sendSpecials(id, [this, id, tell, sent] { fetchTimes(id, sent ? tell : tell & ~NewTime); }); }; if (!better) return rest(true);
  auto plainly = [this, id, now, rev, rest] { online_.ask("POST", "/me", Value::object({{"done", Value::object({{id, Value::array({now, rev})}})}}).dump(), [this, rest](int status, const Value&, const std::string&) { if (status != 200) synced_ = false; rest(status == 200); }); }; // if that failed, all go again later
  if (ghosts_ && settings_["unsent"].find(id)) sendRun(id, [rest, plainly](int status) { if (status == 200) rest(true); else plainly(); }); else plainly();
}
/** `tell`: also says which place this player has now on these lists, see `Better`. While the page of another level is open its times stay: a finished level may ask late. */
void Editor::fetchTimes(const std::string& id, int tell) {
  if (page_ == Page::Details && detail_["id"].str().substr(0, 40) != id) return; const int mine = ++timesAsk_;
  if (timesOf_ != id) { times_ = Value(); timesOf_ = id; } if (tell) ui_.replay("times"); timesNote_ = "Looking for times...";
  online_.ask("GET", "/levels/" + id + "/times", "", [this, id, tell, mine](int status, const Value& v, const std::string&) {
    if (status == 200) { forgetTime(id, v["off"]); learnSpecials(id, v); }
    if (mine != timesAsk_) return;
    if (status != 200) { timesNote_ = v["error"].str(); return; } if (times_.isNull()) ui_.replay("times"); times_ = v; timesNote_.clear();
    std::string places; for (int k = 0; k < 3; k++) { static const char* const ON[] = {"times", "all", "lums"}; static const char* const FOR[] = {"", " with every Teensy", " for most lums"}; const auto& rows = v[ON[k]].items(); if (!(tell & (1 << k))) continue; const Value* me = nullptr; for (auto& t : rows) if (t["you"].truthy()) me = &t; if (!me) continue; int place = 0, on = 0; for (auto& t : rows) if (t["rev"].i() == (*me)["rev"].i()) { on++; if (&t == me) place = on; } /* among the times on the same version */ places += (places.empty() ? ". Place " : ", ") + std::to_string(place) + (k ? "" : " of " + std::to_string(on == int(rows.size()) ? std::max<int>(v["count"].i(), on) : on)) + FOR[k]; }
    if (!places.empty()) say(message_ + places);
  });
}
void Editor::openDetails(const Value& l) { if (page_ != Page::Details || detail_["id"].str() != l["id"].str()) follow(); detail_ = l; tools_ = talk_ = false; version_ = NEWEST_VERSION; page_ = Page::Details; if (l["hub"].truthy()) return; fetchTimes(l["id"].str().substr(0, 40)); }
int Editor::newestVersion() const { int n = detail_["rev"].i(); for (auto* list : {"times", "all", "lums"}) for (auto& t : times_[list].items()) n = std::max(n, t["rev"].i()); return n; }
int Editor::pickVersion(float x, float y) {
  const int newest = newestVersion(); std::vector<int> all{newest}; for (auto* list : {"times", "all", "lums"}) for (auto& t : times_[list].items()) all.push_back(t["rev"].i()); // those with times on them, and the newest
  std::sort(all.begin(), all.end()); all.erase(std::unique(all.begin(), all.end()), all.end()); if (all.size() < 2) { version_ = NEWEST_VERSION; return ALL_VERSIONS; } all.push_back(ALL_VERSIONS);
  size_t at = size_t(std::find(all.begin(), all.end(), version_ == NEWEST_VERSION ? newest : version_) - all.begin()); if (at >= all.size()) at = all.size() - 2; const size_t was = at; constexpr float W = 144;
  if (ui_.iconButton("older", {x, y, 27, 27}, Icon::Left, false, at > 0)) at--; if (ui_.iconButton("newer", {x + W - 27, y, 27, 27}, Icon::Right, false, at + 1 < all.size())) at++;
  const int now = all[at]; if (at != was) { version_ = now == newest ? NEWEST_VERSION : now; ui_.replay("times"); ui_.scrollTo("times", 0); }
  ui_.label(now == ALL_VERSIONS ? "All versions" : "Version " + std::to_string(now + 1), x + W / 2, y + 14, 14, INK, .5f); if (ui_.hover({x, y, W, 27})) ui_.tip(now == ALL_VERSIONS ? "Times on every version of this level" : now == newest ? "Times on the newest version. The arrows show older ones, or all" : "Times on an older version of this level");
  return now;
}
void Editor::leaderboard(Rect r) {
  if (const std::string shown = detail_["id"].str().substr(0, 40); timesOf_ != shown) fetchTimes(shown); // some ways lead here without asking, such as leaving a level that was played from the list
  static const struct { const char *key, *name, *none; } LISTS[] = {{"times", "Fastest", "Nobody finished it yet. Be the first!"}, {"all", "All Teensies", "Nobody freed every Teensy yet. Be the first!"}, {"lums", "Most lums", "Nobody is on this list yet. Be the first!"}};
  const bool several = categories_ && times_["lums"].isArray(); if (!several) list_ = Fastest; const bool byLums = list_ == MostLums; const Value* held = list_ == AllTeensies && detail_["id"].str().substr(0, 40) == timesOf_ ? detail_.find("teensies") : nullptr; const std::string freed = held ? std::to_string(held->i()) : "";
  constexpr uint32_t GREEN = 0xff287a30; std::vector<Rival> chosen; bool look = false; float w = r.w; bool on = false; std::string id = timesOf_, gone; if (tickedOf_ != id) { tickedOf_ = id; ticked_.clear(); } constexpr float ROOM = 64; // for the buttons
  if (several) { float x = r.x; for (int k = 0; k < 3; k++) { const float wide = k == 1 ? 128.f : 108.f; if (ui_.button("list" + std::to_string(k), {x, r.y - 6, wide, 27}, LISTS[k].name, list_ == k) && list_ != k) { list_ = List(k); ui_.replay("times"); ui_.scrollTo("times", 0); return; } x += wide + 8; } } else ui_.label("Best times", r.x, r.y + 8, 18, INK);
  const int version = pickVersion(r.x + (several ? 376.f : 110.f), r.y - 6); std::vector<const Value*> all; for (auto& t : times_[LISTS[list_].key].items()) if (version == ALL_VERSIONS || t["rev"].i() == version) all.push_back(&t);
  if (const int count = version == ALL_VERSIONS ? times_["count"].i() : int(all.size())) ui_.label(amount(count, "player", "players") + (version == ALL_VERSIONS ? " finished it" : " on it"), r.x + w, r.y + 8, 14, BROWN, 1);
  for (auto* t : all) on |= (*t)["you"].truthy(); Best mine = bestOf(id); int myLums = 0; if (list_) { const Special s = specialOf(id, list_); mine = {s.time, s.rev, 0}; myLums = s.lums; } const std::string note = !timesNote_.empty() || times_.isNull() ? timesNote_ : version == ALL_VERSIONS ? LISTS[list_].none : "Nobody is on this list with version " + std::to_string(version + 1) + " yet"; bool foot = !ticked_.empty() || (!on && (mine.time > 0 || who_.empty())); float top = r.y + 26, high = r.h - 26 - (foot ? 38 : 0);
  if (all.empty()) ui_.note(note, r.x + w / 2, top + high / 2, 16, INK);
  else ui_.scroll("times", {r.x, top, w, high}, [&](float y) {
    float y0 = y; for (size_t k = 0; k < all.size(); k++, y += 26) {
      if (y < top - 26 || y > top + high) continue; const Value& t = *all[k]; bool you = t["you"].truthy(); float s = ui_.s, in = w - 14, beat = .5f + .5f * std::sin(ui_.time() * 4); auto row = ui_.row("times", y);
      gfx_.fill({r.x * s, y * s, in * s, 24 * s}, you ? fade(0xffffc93c, .5f + .3f * beat) : k % 2 ? 0x10406fb4 : 0x20406fb4); ui_.label(std::to_string(k + 1), r.x + 34, y + 12, 15, k < 3 ? 0xffb05a00 : BROWN, 1); nameLink("who" + std::to_string(k), t["who"].str(), t["name"].str().substr(0, 40), r.x + 50, y + 12, (moderator_ ? 280.f : 330.f) - (list_ ? 64 : 0) - ROOM, 15, INK);
      // a picture, and right of it the number, which ends at `end`
      auto tell = [&](Mark m, const std::string& n, float end, float room, uint32_t color, const std::string& tip) { const float wide = std::max(room, n.empty() ? 0.f : gfx_.textWidth(n, 15 * .78f) + 4); { const float big = m == Mark::Lums ? 26.f : 20.f; mark(m, {r.x + end - wide - big, y + 12 - big / 2, big, big}); } if (!n.empty()) ui_.label(n, r.x + end, y + 12, 15, color, 1); if (ui_.hover({r.x + end - wide - 20, y, wide + 20, 24})) ui_.tip(tip); };
      if (byLums) tell(Mark::Lums, std::to_string(t["lums"].i()), in - 208 - ROOM, 0, 0xffb05a00, amount(t["lums"].i(), "lum", "lums") + " in one run"); else ui_.label("v" + std::to_string(t["rev"].i() + 1), r.x + in - 208 - ROOM, y + 12, 13, BROWN, 1);
      if (list_ == AllTeensies) tell(Mark::Teensies, freed, in - 240 - ROOM, 0, 0xffb05a00, "Freed every Teensy"); tell(Mark::Time, clock(t["time"].num()), in - 96 - ROOM, 80, INK, "Finished in " + clock(t["time"].num()));
      if (moderator_ && !t["who"].str().empty() && ui_.button("untime" + std::to_string(k), {r.x + in - (list_ ? 376 : 318) - ROOM, y + 1, 80, 22}, "Take off")) gone = t["who"].str().substr(0, 10);
      if (!t["ghost"].truthy() && !t["own"].truthy()) continue;
      const Rival who{t["who"].str().substr(0, 10), you ? "" : t["name"].str().substr(0, 40), list_}; const std::string at = std::to_string(k); const float b = r.x + in - 152;
      if (ui_.button("race" + at, {b, y + 1, 54, 22}, "Race")) chosen = {who}; if (ui_.hover({b, y, 54, 24})) ui_.tip("Play the level with this ghost");
      if (ui_.button("look" + at, {b + 58, y + 1, 60, 22}, "Watch")) chosen = {who}, look = true; if (ui_.hover({b + 58, y, 60, 24})) ui_.tip("Look on at this run without playing");
      bool tick = std::find(ticked_.begin(), ticked_.end(), who) != ticked_.end(); if (ui_.checkbox("tick" + at, {b + 125, y + 2, 20, 20}, "", tick)) { if (!tick) std::erase(ticked_, who); else if (ticked_.size() < Replay::MOST) ticked_.push_back(who); else say("Four ghosts are the most the game can show"); }
      if (ui_.hover({b + 125, y, 22, 24})) ui_.tip("Choose several, to race or watch them together");
    }
    return y - y0;
  });
  if (page_ != Page::Details) return; // a name was clicked
  if (!ticked_.empty()) {
    const float y = r.y + r.h - 32, x = r.x + w; ui_.label(amount(int(ticked_.size()), "ghost", "ghosts") + " chosen", r.x + 10, y + 15, 15, GREEN);
    if (ui_.button("tickr", {x - 336, y, 104, 30}, "Race them", true)) chosen = ticked_; if (ui_.button("tickw", {x - 224, y, 114, 30}, "Watch them", true)) chosen = ticked_, look = true; if (ui_.button("tickn", {x - 102, y, 88, 30}, "Clear")) ticked_.clear();
  }
  if (!chosen.empty()) { leaveFor([this, id, chosen, look] { if (look) return watch(id, chosen); pick_ = chosen; fetchLevel(id, true); }); return; }
  if (foot && ticked_.empty()) { float y = r.y + r.h - 16; if (mine.time > 0) { ui_.label("You", r.x + 10, y, 15, GREEN); float at = r.x + 50; if (byLums) at = fact(Mark::Lums, std::to_string(myLums), at, y, 15, GREEN, amount(myLums, "lum", "lums") + " in one run"); if (list_ == AllTeensies) at = fact(Mark::Teensies, freed, at, y, 15, GREEN, "You freed every Teensy"); at = fact(Mark::Time, clock(mine.time), at, y, 15, GREEN, "Your time"); ui_.label("v" + std::to_string(mine.rev + 1), at, y, 13, GREEN); } if (who_.empty()) { ui_.label("Link Discord to get on this list", r.x + w - 170, y, 14, BROWN, 1); if (ui_.button("linkt", {r.x + w - 160, y - 15, 146, 30}, "Link Discord")) startLink(); } }
  if (!gone.empty()) { const std::string of = list_ ? std::string("?of=") + LISTS[list_].key : ""; confirmText_ = list_ ? std::string("Take this player off \"") + LISTS[list_].name + "\"? Their best time stays" : "Take this time off the leaderboard? The player can set a new one"; confirm_ = [this, id, gone, of] { page_ = Page::Details; online_.ask("DELETE", "/levels/" + id + "/times/" + Online::escape(gone) + of, "", [this, id](int status, const Value& v, const std::string&) { if (status != 200) return say(v["error"].str(), true); fetchTimes(id); }); }; page_ = Page::Confirm; }
}
void Editor::helloPage(Rect r) {
  if (!listed_.isNull() && !accounts_) { page_ = Page::Browse; return; } // this server has none
  float m = r.x + r.w / 2, x = r.x + 90, w = r.w - 180, y = r.y + 128; ui_.label("Link your Discord account?", m, r.y + 44, 26, INK, .5f); ui_.label("It takes a few seconds in your browser. You get:", m, r.y + 82, 16, BROWN, .5f);
  static const char* const GET[][2] = {{"Share your levels", "Put what you build online for everyone to play"}, {"Leaderboards", "Your best time on every level, next to everyone else's"}, {"Replay ghosts", "Others can race the ghosts of your best runs"}, {"Likes and difficulty", "Like levels and vote on how hard they are"}, {"A profile", "Your levels, plays, likes and first places on one page"}, {"Times on every PC", "Your best times follow you wherever you link"}};
  for (auto& g : GET) { gfx_.fill({x * ui_.s, y * ui_.s, w * ui_.s, 48 * ui_.s}, 0x20406fb4); gfx_.fill({x * ui_.s, y * ui_.s, 5 * ui_.s, 48 * ui_.s}, 0xffe2742a); ui_.label(g[0], x + 20, y + 24, 18, 0xff1c4a90); ui_.labelFit(g[1], x + 212, y + 25, w - 226, 15, INK); y += 55; }
  ui_.label("Your Discord name and picture will be on your profile, where everyone can see them.", m, y + 12, 14, BROWN, .5f); ui_.label("Without it you can still build levels and play everyone else's.", m, y + 32, 14, BROWN, .5f);
  float b = r.y + r.h - 64; if (ui_.button("hlink", {m - 210, b, 200, 38}, "Link Discord", true)) { page_ = Page::Browse; startLink(); } else if (ui_.button("hlater", {m + 10, b, 200, 38}, "Not now")) page_ = Page::Browse;
}
void Editor::linkPage(Rect r) {
  float m = r.x + r.w / 2; ui_.label("Link your Discord account", m, r.y + 40, 24, INK, .5f);
  if (link_.empty()) ui_.note("Asking the level server...", m, r.y + 250, 17, INK);
  else {
    ui_.label("Your browser is opening. Check that it shows this code:", m, r.y + 150, 17, INK, .5f); { float k = 1 + .03f * std::sin(ui_.time() * 3); ui_.grow({m - 100, r.y + 190, 200, 50}, k); ui_.label(linkCode_, m, r.y + 215, 60, 0xff1c4a90, .5f); gfx_.pop(); }
    ui_.label("Then continue with Discord there and come back.", m, r.y + 280, 17, INK, .5f);
    if (ui_.button("again", {m - 130, r.y + 320, 260, 34}, "Open the page again")) openLink();
  }
  ui_.label("Your Discord name, username and picture appear on your profile, where everyone can see them.", m, r.y + 408, 14, BROWN, .5f); ui_.label("You can share, like and report levels, and your best times follow you to other PCs.", m, r.y + 428, 14, BROWN, .5f); ui_.label("Your best runs on each level are kept too, so that everyone can race their ghosts.", m, r.y + 468, 14, BROWN, .5f); ui_.label("The game's own save is not touched.", m, r.y + 448, 14, BROWN, .5f);
  if (ui_.button("back", {m - 70, r.y + r.h - 54, 140, 34}, "Cancel")) page_ = linkFrom_;
}
void Editor::accountPage(Rect r) {
  float m = r.x + r.w / 2, y = r.y + 150; ui_.label("Your account", m, r.y + 40, 24, INK, .5f); if (who_.empty()) { backToList(); return; }
  ui_.labelFit(who_, m, r.y + 90, r.w - 80, 22, 0xff1c4a90, .5f); size_t done = settings_["done"].size(); ui_.label(std::to_string(done) + (done == 1 ? " online level" : " online levels") + " finished", m, y, 16, INK, .5f);
  if (!maker_.empty()) ui_.label("Maker code: " + maker_, m, y + 28, 14, BROWN, .5f);
  if (ui_.button("bye", {m - 130, y + 80, 260, 34}, "Sign out on every PC")) online_.ask("DELETE", "/me", "", [this](int status, const Value& v, const std::string&) { if (status != 200 && status != 401) return say(v["error"].str(), true); forgetAccount(); say("Signed out"); goBrowse(); });
  if (ui_.button("erase", {m - 130, y + 130, 260, 34}, "Delete my account")) { confirmText_ = "Delete your account here, with all levels you shared? This cannot be undone";
    confirm_ = [this] { page_ = Page::Account; online_.ask("DELETE", "/me?all=1", "", [this](int status, const Value& v, const std::string&) { if (status != 200) return say(v["error"].str(), true); forgetAccount(); say("Your account and levels are gone from the server"); goBrowse(); }); }; page_ = Page::Confirm; }
  ui_.label("Levels saved on this PC stay, whatever you do here.", m, y + 190, 14, BROWN, .5f);
  if (page_ == Page::Account && ui_.button("back", {m - 70, r.y + r.h - 54, 140, 34}, "Back")) goBack();
}

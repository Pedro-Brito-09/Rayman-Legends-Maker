// The level browser, and sharing a level.
#include "editor.h"
#include "sketch.h"
#include <algorithm>

namespace { constexpr uint32_t BROWN = 0xff7a5030; constexpr const char* SORTS[] = {"new", "liked", "played", "mine", "reports"}; constexpr const char* WHY[][2] = {{"rude", "Rude or hurtful"}, {"broken", "Broken"}, {"copied", "Copied"}, {"other", "Something else"}}; }

void Editor::connect() {
  if (settings_["id"].str().size() != 32) { settings_.at("id") = Online::newId(); store_.saveSettings(settings_); }
  // Players use the one server. "server" in settings.json, which no page changes, is for trying another.
  if (server_.empty()) server_ = settings_["server"].str().empty() ? "https://rayman-legends-editor.duckdns.org" : settings_["server"].str();
  while (!server_.empty() && server_.back() == '/') server_.pop_back();
  online_.setup(server_, settings_["id"].str()); readAccount();
}
void Editor::fetchList() {
  connect(); listWait_ = -1; int mine = ++listAsk_; listNote_ = "Looking for levels...";
  online_.ask("GET", "/levels?sort=" + std::string(SORTS[sort_]) + "&page=" + std::to_string(listPage_) + (only_ && !mineShown() ? "&hard=" + std::to_string(only_) : "") + "&q=" + Online::escape(mineShown() ? "" : find_), "", [this, mine](int status, const Value& v, const std::string&) {
    if (mine != listAsk_) return; // an older question
    if (status != 200) { listed_ = Value(); listNote_ = v["error"].str(); return; }
    ui_.replay("online"); listed_ = v; subs_.clear(); for (auto& id : std::set<std::string>(spread_)) if (auto& now = v["levels"].items(); std::any_of(now.begin(), now.end(), [&](const Value& l) { return l["id"].str() == id; })) fetchSubs(id); else spread_.erase(id); accounts_ = v["accounts"].truthy(); skullsOn_ = v["skulls"].truthy(); ghosts_ = v["ghosts"].truthy(); listRuns_ = v["listRuns"].truthy(); categories_ = v["categories"].truthy(); if (accounts_) syncTimes(); profiles_ = v["profiles"].truthy(); me_ = v["who"].str().substr(0, 10); if (v["code"].isString()) maker_ = v["code"].str(); moderator_ = v["moderator"].truthy(); if (sort_ == 4 && !moderator_) { sort_ = 0; return fetchList(); }
    size_t shown = 0; for (auto& l : v["levels"].items()) shown += sort_ == 4 || !hiddenHere(l);
    listNote_ = shown ? "" : v["levels"].size() ? "You hid all of these" : sort_ == 4 ? "Nothing to look at. All good!" : (find_.empty() && !only_) || mineShown() ? mineShown() ? accounts_ && who_.empty() ? "Link Discord to share levels, like them and keep your best times" : "You have not shared a level yet" : "No levels here yet. Share the first one!" : "Nothing found"; ui_.scrollTo("online", 0);
  });
}
void Editor::share() {
  remember(); auto wrong = problems(); if (!wrong.empty()) return say("Fix this first: " + wrong[0], true);
  if (!level_.shareable()) return say("Finish it from the start first, so everyone knows it can be done", true);
  sharing_ = true; // with the next frame
}
void Editor::send(const std::string& photo) {
  connect(); std::string id = level_.online; Level l = level_; l.author = who_; l.lums = -1; if (!l.hub.empty()) l.time = 0, l.cleared.clear(); subs_.clear(); spread_.clear(); // the server puts the name of the linked account there anyway
  std::string text = l.save(); if (text.size() > Level::MOST) return say("The level is too big to share", true); // the server checks its compressed size
  say("Sharing \"" + level_.name + "\"..."); std::wstring file = file_;
  online_.ask("POST", "/levels?" + (id.empty() ? "" : "id=" + id + "&") + "teensies=" + std::to_string(teensiesToFree()) + (l.hard ? "&hard=" + std::to_string(l.hard) : ""), text, [this, id, file, photo, proof = l.cleared, haul = Stage::Haul{level_.lums, level_.all}, l_time = std::llround(double(l.time) * 1000) / 1000.](int status, const Value& v, const std::string&) {
    if (needsAccount(status)) return; if (status != 200) return say("Not shared: " + v["error"].str(), true);
    std::string now = v["id"].str().substr(0, 40); if (file == file_ && level_.online == id) { bool saved = !file_.empty() && !dirty_; level_.online = kept_.online = now; if (saved) save(); }
    if (!photo.empty()) online_.ask("POST", "/levels/" + now + "/picture", photo, [this](int s, const Value& w, const std::string&) { if (s != 200) say("Shared, but without its picture: " + w["error"].str(), true); }, true);
    if (!who_.empty() && l_time > 0) {
      const auto before = bestTimes(now); double was = bestOf(now).time; const bool better = !(was > 0 && was <= l_time); std::string b; Replay run; if (!Store::read(runFile(proof), b) || !Replay::unpack(b, run) || run.ms != std::llround(l_time * 1000)) run = {};
      if (better) { keepBest(now, {l_time, v["rev"].i()}); if (!run.empty()) owe(now, v["rev"].i()); store_.saveSettings(settings_); } const int special = noteSpecials(now, l_time, v["rev"].i(), haul); if (better || special) keepRuns(now, before, run); if (better) sendUnsent(); if (special) sendSpecials(now);
    }
    ui_.burst(ui_.w() / 2, 660, 70, 1.3f); ui_.noise(Sound::Sent); say(now == id ? "Updated for everyone" : "Shared! Everyone can find \"" + v["name"].str() + "\" now");
  });
}
bool Editor::mineOnline(const std::string& id) const {
  if (detail_["id"].str() == id) return detail_["mine"].truthy();
  for (auto& l : listed_["levels"].items()) if (l["id"].str() == id) return l["mine"].truthy();
  for (auto& [hub, list] : subs_) for (auto& l : list.items()) if (l["id"].str() == id) return l["mine"].truthy();
  return false;
}
void Editor::fetchLevel(const std::string& id, bool playNow, std::vector<Run> look, bool through) {
  say("Getting the level..."); connect();
  online_.ask("GET", "/levels/" + id, "", [this, id, playNow, look, through](int status, const Value& v, const std::string& text) {
    if (through && status != 200) return notThrough(status == 404 ? "The level behind this painting is no longer online" : v["error"].str());
    if (status == 404 && fromWall_ == id) { fromWall_.clear(); takeDown(id); return say("This level is no longer online. Its painting is gone from your gallery", true); }
    if (status != 200) { fromWall_.clear(); return say(v["error"].str(), true); } if (open_) fromWall_.clear();
    Level l; std::string why; if (!l.load(text, why)) return through ? notThrough("Cannot open it: " + why) : say("Cannot open it: " + why, true);
    if (!through && stage_->state() != Stage::Editing && stage_->state() != Stage::Off) return;
    const bool ours = mineOnline(id) || l.remix; if (!ours && !playNow) return say("Its maker does not let others remix this level", true);
    if (!playNow && !mineOnline(id)) ownHub(l);
    auto go = [this, id, playNow, look, l, through, ours, rev = v["rev"].i()]() mutable {
    if (!through && stage_->state() != Stage::Editing && stage_->state() != Stage::Off) return;
    if (!through) hubs_.clear(); visitRev_ = rev; l.online = id; l.cleared.clear(); l.time = 0; l.lums = -1; l.all = false; cancel(); level_ = kept_ = l; forget(); guest_ = !ours; chosen_.clear(); file_.clear(); dirty_ = false; page_ = Page::None; findStart();
    if (!playNow) { dirty_ = true; startEditing(); return say("Yours to change. Save it to keep it"); }
    visiting_ = true; if (!look.empty()) return startWatching(look); chooseRival(id); play(false); if (!open_) sayRival(); if (!open_) online_.ask("POST", "/levels/" + id + "/play", "", [](int, const Value&, const std::string&) {});
    };
    // The pictures of paintings in it have to be there before the game loads it. Whatever takes too long stays blank.
    std::function<void()> all = go; if (through) all = [this, go] { goThrough(go); }; if (!playNow || portraitsReady(l)) return all(); fetchPortraits(l); laterLevel_ = l; laterWait_ = 6; later_ = all;
  });
}
bool Editor::hiddenHere(const Value& l) const { return !l["mine"].truthy() && (settings_["hiddenLevels"].find(l["id"].str()) || settings_["hiddenMakers"].find(l["maker"].str())); }
void Editor::hide(const char* list, const std::string& key, const std::string& name) { if (key.empty()) return; settings_.at(list).at(key) = name.substr(0, 60); store_.saveSettings(settings_); }
void Editor::leaveFor(std::function<void()> go) { if (stage_->state() == Stage::Editing && dirty_) { confirmText_ = "Leave the open level without saving it?"; confirm_ = go; page_ = Page::Confirm; } else go(); }
void Editor::judge(const std::string& act) {
  std::string id = detail_["id"].str(); bool gone = act == "remove";
  online_.ask(gone ? "DELETE" : "POST", "/levels/" + id + (gone ? "" : "/" + act), "", [this, id, gone, act](int status, const Value& v, const std::string&) {
    if (status != 200) return say(v["error"].str(), true);
    say(gone ? "Removed for everyone" : act == "keep" ? "Kept. Its reports are cleared" : act == "hide" ? "Hidden from everyone but its maker" : act == "ban" ? "Blocked. All their levels are hidden" : "Welcome back, " + v["author"].str());
    if (detail_["id"].str() == id) { if (gone) { if (page_ == Page::Details) return backToList(); } else detail_ = v; } fetchList();
  });
}
void Editor::picture(const Value& l, Rect r, Rect inside) {
  float s = ui_.s, y0 = std::max(r.y, inside.y), y1 = std::min(r.y + r.h, inside.y + inside.h), x0 = std::max(r.x, inside.x), x1 = std::min(r.x + r.w, inside.x + inside.w); if (y1 <= y0 || x1 <= x0) return;
  Rect cut{x0 * s, y0 * s, (x1 - x0) * s, (y1 - y0) * s}, all{inside.x * s, inside.y * s, inside.w * s, inside.h * s};
  Rect whole{r.x * s, r.y * s, r.w * s, r.h * s}; const Texture* photo = nullptr;
  if (std::string id = l["id"].str().substr(0, 40), key = id + " " + l["pic"].str(); !l["pic"].str().empty())
    photo = photos_.get(gfx_, key, [&] { online_.ask("GET", "/levels/" + id + "/picture", "", [this, key](int status, const Value&, const std::string& file) { photos_.came(key, status == 200 ? file : ""); }, true); });
  gfx_.clip(&cut); if (photo) gfx_.image(*photo, whole, {0, 0, photo->w, photo->h}); else drawSketch(gfx_, pictures_, l["look"], uint32_t(l["sky"].num()), whole); gfx_.clip(inside.h < 700 ? &all : nullptr);
}
void Editor::detailsPage(Rect r) {
  const Value l = detail_; std::string id = l["id"].str(), name = l["name"].str(), author = l["author"].str(); float x = r.x + 40, w = r.w - 80, y = r.y + 40; bool mine = l["mine"].truthy();
  ui_.labelFit(name, r.x + r.w / 2, y, w, 24, INK, .5f); y += 32; nameLink("maker", l["who"].str(), "by " + author, r.x + r.w / 2, y, w, 16, BROWN, .5f); if (page_ != Page::Details) return; y += 24;
  if (const Rect c{r.x + r.w - 116, r.y + 66, 76, 26}; ui_.button("copyid", c, "Copy id")) { copyText(id); say("Copied the id of \"" + name.substr(0, 30) + "\". Paste it into a Painting to lead there"); } else if (ui_.hover(c)) ui_.tip("The id of this level, for a Painting in one of yours that leads here");
  picture(l, {x, y, 240, 135}, {0, 0, ui_.w(), 720}); wallAt_ = {x, y, 240, 135}; const Rect shot{x + 112, y + 105, 124, 26}; float under = y + 135 + 12, tx = x + 256, tw = w - 256; y += 10;
  std::string line, rest = l["about"].str() + " "; int lines = 0; // the words of the maker, broken into lines
  for (size_t k = 0; k < rest.size() && lines < 4;) { size_t e = rest.find(' ', k); std::string more = line.empty() ? rest.substr(k, e - k) : line + " " + rest.substr(k, e - k); if (!line.empty() && gfx_.textWidth(more, 16 * .78f) > tw) { ui_.labelFit(line, tx, y, tw, 16, INK); y += 22; lines++; line.clear(); } else { line = more; k = e + 1; } }
  if (!line.empty() && lines < 4) { ui_.labelFit(line, tx, y, tw, 16, INK); y += 22; }
  { const int plays = l["plays"].i(), likes = l["likes"].i(), n = l["things"].i(), rev = l["rev"].i() + 1; const Value* t = l.find("teensies"); float at = tx; // levels shared by an older version do not say how many Teensies they have
    at = fact(Mark::Plays, std::to_string(plays), at, y + 4, 15, BROWN, "Played " + amount(plays, "time", "times")); at = fact(Mark::Likes, std::to_string(likes), at, y + 4, 15, BROWN, amount(likes, "like", "likes"));
    if (t) at = fact(Mark::Teensies, std::to_string(t->i()), at, y + 4, 15, BROWN, t->i() ? amount(t->i(), "Teensy", "Teensies") + " to free" : "No Teensies to free"); at = fact(Mark::Objects, std::to_string(n), at, y + 4, 15, BROWN, "Built from " + amount(n, "object", "objects"));
    ui_.label("v" + std::to_string(rev), at, y + 4, 15, BROWN); if (ui_.hover({at, y - 7, 40, 22})) ui_.tip("Version " + std::to_string(rev) + ". It goes up when its maker changes how it plays"); } y += 26;
  if (l["inHub"].isString()) { const std::string in = "In the hub \"" + l["inHub"].str() + "\""; ui_.labelFit(in, tx, y + 4, tw, 14, BROWN); y += 24; }
  const bool hub = l["hub"].truthy(); if (!hub) { float at = fact(Mark::Time, clock(l["time"].num()), tx, y + 4, 15, BROWN, "Its maker finished it in this time");
    if (Best best = bestOf(id); best.time > 0) fact(Mark::Best, clock(best.time), at, y + 4, 15, 0xff287a30, "Your best time, on version " + std::to_string(best.rev + 1)); y += 26; }
  if (const auto& cups = l["cups"].items(); cups.size() == 3 && !hub) { static const char* const CUPS[] = {"bronze", "silver", "gold"}; float at = tx; for (int k = 0; k < 3; k++) at = fact(Mark(int(Mark::Bronze) + k), std::to_string(cups[size_t(k)].i()), at, y + 4, 15, BROWN, "The " + std::string(CUPS[k]) + " cup takes " + amount(cups[size_t(k)].i(), "lum", "lums")); y += 26; }
  if (skullsOn_ && !hub) y += difficulty(l, tx, y - 4, tw);
  if (l["hidden"].truthy()) { ui_.label(mine ? "Hidden from others until a moderator looks at it" : l["banned"].truthy() ? "Hidden: its maker is blocked" : "Hidden from everyone but its maker", tx, y + 4, 14, 0xffb03020); y += 24; } y = std::max(y, under);
  if (mine && !l["pic"].isNull()) { if (ui_.button("retake", shot, "Retake picture", false, !online_.busy())) { leaveFor([this, id] { page_ = Page::Details; retake(id); }); return; } if (ui_.hover(shot)) ui_.tip("Choose another view of the level for its picture. Nothing else about it changes"); }
  if (ui_.button("dplay", {x, y, 110, 34}, "Play", true)) { leaveFor([this, id] { fetchLevel(id, true); }); return; }
  if (ui_.button("dget", {x + 120, y, 110, 34}, mine ? "Edit" : "Edit a copy", false, canEdit(l))) { leaveFor([this, id] { fetchLevel(id, false); }); return; } if (!canEdit(l) && ui_.hover({x + 120, y, 110, 34})) ui_.tip("Its maker does not let others remix it");
  if (!mine && ui_.button("tools", {x + 240, y, 150, 34}, tools_ ? hub ? "Its levels" : "Best times" : "Report or hide", tools_)) tools_ = !tools_; if (ghosts_ && !hub && page_ == Page::Details) raceButton({x + (mine ? 240 : 400), y, 180, 34}); y += accounts_ && !tools_ ? 46 : 56;
  if (hub && (!tools_ || mine)) subList(l, {x, y, w, r.y + r.h - 64 - y}); else if (accounts_ && !tools_) leaderboard({x, y, w, r.y + r.h - 64 - y});
  if (!mine && (tools_ || (!accounts_ && !hub))) {
    ui_.label("Something wrong with it? Report it to the moderators:", x, y, 15, INK); y += 16; float at = x;
    for (auto& q : WHY) { std::string why = q[0]; if (ui_.button("why" + why, {at, y, 160, 32}, q[1])) online_.ask("POST", "/levels/" + id + "/report?why=" + why, "", [this, id, name](int status, const Value& v, const std::string&) {
        if (needsAccount(status)) return; if (status != 200) return say(v["error"].str(), true);
        if (!moderator_) hide("hiddenLevels", id, name);
        say(moderator_ ? "Reported" : "Thank you. A moderator will look, and you will not see it again"); if (page_ == Page::Details) return backToList();
        fetchList(); });
      at += 170;
    }
    y += 56; ui_.label("Or just stop seeing it. Only you are affected, and nobody is told:", x, y, 15, INK); y += 16;
    if (ui_.button("hidel", {x, y, 160, 32}, "Hide this level")) { hide("hiddenLevels", id, name); say("Hidden. Bring it back under My levels, Shared online"); backToList(); return; }
    if (ui_.button("hidem", {x + 170, y, 250, 32}, "Hide everything by this maker")) { hide("hiddenMakers", l["maker"].str(), author); say("Hidden. Bring them back under My levels, Shared online"); backToList(); return; } y += 56;
  }
  if (moderator_ && !mine && (tools_ || !accounts_)) {
    std::string said; for (auto& q : WHY) if (int n = l["reports"][q[0]].i()) said += (said.empty() ? "" : ", ") + std::string(q[1]) + " " + std::to_string(n);
    ui_.labelFit("Moderator. Reports: " + (said.empty() ? "none" : said), x, y, w, 15, INK); y += 16;
    auto sure = [&](const std::string& text, const std::string& act) { confirmText_ = text; confirm_ = [this, act] { page_ = Page::Details; judge(act); }; page_ = Page::Confirm; };
    if (ui_.button("mkeep", {x, y, 160, 32}, "It is fine")) judge("keep");
    if (ui_.button("mhide", {x + 170, y, 160, 32}, "Hide for everyone")) judge("hide");
    if (l["banned"].truthy()) { if (ui_.button("munban", {x + 340, y, 160, 32}, "Unblock maker")) judge("unban"); } else if (ui_.button("mban", {x + 340, y, 160, 32}, "Block maker")) sure("Block \"" + author.substr(0, 24) + "\"? All their levels disappear, and they cannot share", "ban");
    if (ui_.button("mgone", {x + 510, y, 160, 32}, "Remove for ever")) sure("Remove \"" + name.substr(0, 30) + "\" for everyone? This cannot be undone", "remove");
  }
  if (page_ == Page::Details) wallButton(l, {x + w - 160, r.y + r.h - 54, 160, 34});
  if (page_ == Page::Details && ui_.button("back", {r.x + r.w / 2 - 70, r.y + r.h - 54, 140, 34}, "Back")) goBack();
}
void Editor::hiddenPage(Rect r) {
  float x = r.x + 40, w = r.w - 80, y = r.y + 80, bottom = r.y + r.h - 66; ui_.label("What you hid", r.x + r.w / 2, r.y + 40, 24, INK, .5f); std::string list, key;
  ui_.scroll("hidden", {x, y, w, bottom - y}, [&](float t) {
    float t0 = t; for (const char* kind : {"hiddenMakers", "hiddenLevels"}) for (auto& [k, v] : settings_[kind].members()) {
      if (t > y - 40 && t < bottom) { auto row = ui_.row("hidden", t); if (kind[6] == 'M') { ui_.label("Everything by", x + 10, t + 17, 16, INK); nameLink("hid" + k, k, v.str(), x + 124, t + 17, 386, 16, INK); } else ui_.labelFit(v.str(), x + 10, t + 17, 500, 16, INK); if (ui_.button("show" + k, {x + w - 134, t + 2, 120, 30}, "Show again")) { list = kind; key = k; } } t += 38; }
    return t - t0;
  });
  if (!key.empty()) { settings_.at(list).erase(key); store_.saveSettings(settings_); }
  bool any = settings_["hiddenMakers"].size() + settings_["hiddenLevels"].size() > 0; if (!any) ui_.label("Nothing is hidden", r.x + r.w / 2, y + 90, 17, INK, .5f);
  if (ui_.button("back", {r.x + r.w / 2 - 70, r.y + r.h - 54, 140, 34}, "Back")) backToList();
}
void Editor::goBrowse() { if (mineShown()) { sort_ = sortWas_; listPage_ = 0; } page_ = Page::Browse; fetchList(); if (!offered_ && who_.empty()) page_ = Page::Hello; offered_ = true; }
void Editor::goLevels(bool shared) {
  levels_ = store_.list(); if (page_ == Page::Levels) ui_.replay("levels"); page_ = Page::Levels; if (shared == mineShown()) return; listPage_ = 0; listAsk_++; // an answer on its way is for the other list
  if (shared) { sortWas_ = sort_; sort_ = 3; fetchList(); } else sort_ = sortWas_;
}
void Editor::backToList() { page_ = mineShown() ? Page::Levels : Page::Browse; fetchList(); }
void Editor::browsePage(Rect r) {
  float x = r.x + 40; const bool editing = this->editing(); ui_.label("Levels by everyone", r.x + r.w / 2, r.y + 40, 24, INK, .5f);
  float wide = (moderator_ ? 142.f : 230.f) - (skullsOn_ ? moderator_ ? 40.f : 62.f : 0);
  if (ui_.textField("find", {x, r.y + 68, wide, 30}, find_, moderator_ || skullsOn_ ? "Search" : "Search by name or maker")) listWait_ = .4f;
  std::string names[] = {"New", "Most liked", "Most played", "", "Reports " + std::to_string(listed_["waiting"].i())}; float widths[] = {60, 96, 104, 0, 96}, at = x + wide + 12;
  if (skullsOn_) { Rect b{at - 6, r.y + 68, 56, 30}; if (ui_.button("only", b, "", only_ > 0)) { only_ = (only_ + 1) % 6; listPage_ = 0; fetchList(); } if (ui_.hover(b)) ui_.tip(only_ ? "Shows only levels with " + std::to_string(only_) + (only_ == 1 ? " skull" : " skulls") + ". Click for the next" : "Shows levels of every difficulty. Click to pick one"); skull({b.x + 5, b.y + 4, 22, 22}); ui_.label(only_ ? std::to_string(only_) : "All", b.x + 39, b.y + 15, 14, WHITE, .5f); at += 56; }
  for (int k : {0, 1, 2, 4}) { if (k == 4 && !moderator_) break; if (ui_.button("sort" + std::to_string(k), {at, r.y + 68, widths[k], 30}, names[k], sort_ == k)) { sort_ = k; listPage_ = 0; fetchList(); } at += widths[k] + 6; }
  float mw = moderator_ && skullsOn_ ? 100 : 124; if (ui_.button("mylevels", {r.x + r.w - 40 - mw, r.y + 68, mw, 30}, "My levels", true)) return goLevels(false);
  if (ui_.button("back", {r.x + r.w / 2 - 65, r.y + r.h - 54, 130, 28}, editing ? "Back to editing" : "Close")) { if (editing) page_ = Page::None; else if (stage_->state() == Stage::Editing) backToGame(); else open_ = false; return; }
  onlineList(r, r.y + 110);
}
void Editor::onlineList(Rect r, float y) {
  trail_.clear(); float x = r.x + 40, w = r.w - 80, bottom = r.y + r.h - 66; Page here = page_;
  if (listWait_ > 0 && (listWait_ -= ui_.dt) <= 0) { listPage_ = 0; fetchList(); }
  if (!listNote_.empty()) ui_.note(listNote_, r.x + r.w / 2, y + 90, 17, INK);
  else ui_.scroll("online", {x, y, w, bottom - y}, [&](float t) {
    float t0 = t; bool changed = false; std::vector<std::pair<Value, float>> all; for (auto& l : listed_["levels"].items()) { all.push_back({l, 0.f}); if (const std::string id = l["id"].str().substr(0, 40); spread_.count(id)) if (auto s = subs_.find(id); s != subs_.end()) for (auto& u : s->second.items()) all.push_back({u, 26.f}); }
    auto renewed = [this](const std::string& id, const Value& v) { for (auto& e : listed_.at("levels").items()) if (e["id"].str() == id) e = v; for (auto& [h, list] : subs_) if (list.isArray()) for (auto& e : list.items()) if (e["id"].str() == id) e = v; };
    for (size_t k = 0; k < all.size() && !changed; k++, t += 62) {
      const Value& l = all[k].first; const float in = all[k].second; const bool hub = l["hub"].truthy(); if (sort_ != 4 && hiddenHere(l)) { t -= 62; continue; } if (t < y - 62 || t > bottom) continue; std::string n = std::to_string(k), id = l["id"].str().substr(0, 40);
      auto row = ui_.row("online", t); float lit = ui_.glow("row" + id, ui_.hover({x, t, w - 14, 56})), more = 3 * lit; gfx_.fill({(x + in) * ui_.s, t * ui_.s, (w - 14 - in) * ui_.s, 56 * ui_.s}, fade(0xff406fb4, .1f + .18f * lit)); picture(l, {x + in + 3 - more, t + 3 - more * .56f, 88.9f + 2 * more, 50 + 1.12f * more}, {x, y, w, bottom - y});
      ui_.labelFit(l["name"].str(), x + in + 102, t + 17, 202 - in, 17, INK); { std::string by = "by " + l["author"].str(), about = l["about"].str(); float n0 = std::min(202.f - in, gfx_.textWidth(by, 13 * .78f)); nameLink("by" + n, l["who"].str(), by, x + in + 102, t + 40, 202 - in, 13, BROWN); if (!about.empty() && n0 < 170 - in) ui_.labelFit(": " + about, x + in + 102 + n0, t + 40, 202 - in - n0, 13, BROWN); if (page_ != here) { changed = true; continue; } }
      float y1 = skullsOn_ ? 11 : 17, y2 = skullsOn_ ? 46 : 40; int reports = 0; for (auto& [why, count] : l["reports"].members()) reports += count.i();
      if (hub && sort_ != 4) { const Rect b{x + 312, t + 13, 88, 30}; const bool on = spread_.count(id); const int subs = l["subs"].i(); if (ui_.button("subs" + n, b, amount(subs, "level", "levels"), on, subs > 0)) { if (on) spread_.erase(id); else { spread_.insert(id); fetchSubs(id); } changed = true; } if (ui_.hover(b)) ui_.tip(on ? "A hub. Click to put its levels away" : subs ? "A hub. Click to see the levels in it" : "A hub without levels yet"); if (l["hidden"].truthy()) ui_.label("hidden", x + 312, t + 49, 11, 0xffb03020); }
      else {
      if (sort_ == 4) ui_.label(std::to_string(reports) + (reports == 1 ? " report" : " reports"), x + 312, t + 17, 13, 0xffb03020); else { const int plays = l["plays"].i(); float at = fact(Mark::Plays, std::to_string(plays), x + 312, t + y1, 13, BROWN, "Played " + amount(plays, "time", "times")); if (const Value* c = l.find("teensies"); c && plays < 10000) fact(Mark::Teensies, std::to_string(c->i()), at, t + y1, 13, BROWN, c->i() ? amount(c->i(), "Teensy", "Teensies") + " to free" : "No Teensies to free"); } if (skullsOn_ && sort_ != 4) { if (int n = l["hard"].i()) skulls("", x + 312, t + 28, 15, std::min(n, 5)); else ui_.label("not rated", x + 312, t + 28, 12, 0xffa08060); } if (l["hidden"].truthy()) ui_.label("hidden", x + 312, t + y2, 13, 0xffb03020); else if (Best best = bestOf(id); best.time > 0) fact(Mark::Best, clock(best.time), x + 312, t + y2, 13, 0xff287a30, "Your best time"); else ui_.labelFit("v" + std::to_string(l["rev"].i() + 1), x + 312, t + y2, 94, 13, BROWN); }
      if (ui_.button("play" + n, {x + 408, t + 13, 58, 30}, "Play", true)) { leaveFor([this, id, l] { detail_ = l; tools_ = false; fetchLevel(id, true); }); changed = true; }
      if (ui_.button("get" + n, {x + 472, t + 13, 48, 30}, "Edit", false, canEdit(l))) { leaveFor([this, id] { fetchLevel(id, false); }); changed = true; }
      if (!canEdit(l) && ui_.hover({x + 472, t + 13, 48, 30})) ui_.tip("Its maker does not let others remix it");
      if (ui_.button("more" + n, {x + 606, t + 13, 54, 30}, "More", reports > 0)) { openDetails(l); changed = true; }
      if (l["mine"].truthy()) { if (ui_.button("gone" + n, {x + 526, t + 13, 74, 30}, "Remove")) { confirmText_ = "Remove \"" + l["name"].str() + "\" for everyone? This cannot be undone"; confirm_ = [this, id] { page_ = mineShown() ? Page::Levels : Page::Browse; online_.ask("DELETE", "/levels/" + id, "", [this](int s, const Value& v, const std::string&) { if (s != 200) say(v["error"].str(), true); fetchList(); }); }; page_ = Page::Confirm; changed = true; } }
      else if (ui_.button("like" + n, {x + 526, t + 13, 74, 30}, "", l["liked"].truthy())) { if (!l["liked"].truthy() && !who_.empty()) { ui_.burst(ui_.in.x, ui_.in.y, 18, .55f); ui_.noise(Sound::Like); } online_.ask("POST", "/levels/" + id + "/like", "", [this, id, renewed](int s, const Value& v, const std::string&) { if (needsAccount(s)) return; if (s != 200) return say(v["error"].str(), true); renewed(id, v); }); }
      if (!changed && !l["mine"].truthy()) { const std::string likes = std::to_string(l["likes"].i()); const float w0 = 24 + gfx_.textWidth(likes, 14 * .78f), at = x + 563 - w0 / 2; mark(Mark::Likes, {at, t + 18, 20, 20}); ui_.label(likes, at + 24, t + 28, 14, WHITE); if (ui_.hover({x + 526, t + 13, 74, 30})) ui_.tip(l["liked"].truthy() ? "You like it. Click to take that back" : "Like it"); }
    }
    return t - t0;
  });
  discordButton(r); float b = r.y + r.h - 54; int pages = std::max(1, listed_["pages"].i());
  if (mineShown()) {
    float x = r.x + 40 + (accounts_ ? 182 : 0); size_t hid = settings_["hiddenMakers"].size() + settings_["hiddenLevels"].size(); if (hid && ui_.button("hid", {x, b, 130, 28}, "Hidden (" + std::to_string(hid) + ")")) { ui_.replay("hidden"); page_ = Page::Hidden; return; }
    if (!accounts_ && listed_["code"].isString()) ui_.label("Your maker code: " + listed_["code"].str(), x + (hid ? 144 : 0), b + 15, 13, BROWN);
  }
  if (accounts_) { if (ui_.button("account", {x, b, 170, 28}, who_.empty() ? "Link Discord" : who_.size() > 18 ? who_.substr(0, 16) + ".." : who_, who_.empty())) { if (who_.empty()) startLink(); else if (profiles_ && !me_.empty()) openProfile(me_); else { follow(); page_ = Page::Account; } return; } }
  if (!mineShown()) { const Rect n{r.x + 40 + (accounts_ ? 178.f : 0.f), b, 90, 28}; // up to the button in the middle
    if (ui_.button("whatsnew", n, "What's new")) return openNews(); if (ui_.hover(n)) ui_.tip("What changed in each version of the mod"); }
  if (pages > 1) { if (ui_.iconButton("prev", {r.x + r.w - 304, b, 28, 28}, Icon::Left, false, listPage_ > 0)) { listPage_--; fetchList(); } ui_.label(std::to_string(listPage_ + 1) + " of " + std::to_string(pages), r.x + r.w - 226, b + 15, 15, INK, .5f); if (ui_.iconButton("next", {r.x + r.w - 176, b, 28, 28}, Icon::Right, false, listPage_ + 1 < pages)) { listPage_++; fetchList(); } }
}

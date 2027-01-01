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
    ui_.replay("online"); listed_ = v; subs_.clear(); accounts_ = v["accounts"].truthy(); skullsOn_ = v["skulls"].truthy(); ghosts_ = v["ghosts"].truthy(); listRuns_ = v["listRuns"].truthy(); categories_ = v["categories"].truthy(); if (accounts_) syncTimes(); profiles_ = v["profiles"].truthy(); commentsOn_ = v["comments"].truthy(); me_ = v["who"].str().substr(0, 10); if (v["code"].isString()) maker_ = v["code"].str(); moderator_ = v["moderator"].truthy(); if (sort_ == 4 && !moderator_) { sort_ = 0; return fetchList(); }
    size_t shown = 0; for (auto& l : v["levels"].items()) shown += sort_ == 4 || !hiddenHere(l);
    listNote_ = shown ? "" : v["levels"].size() ? "You hid all of these" : sort_ == 4 ? "Nothing to look at. All good!" : (find_.empty() && !only_) || mineShown() ? mineShown() ? accounts_ && who_.empty() ? "Link Discord to share levels, like them and keep your best times" : "You have not shared a level yet" : "No levels here yet. Share the first one!" : "Nothing found"; ui_.scrollTo("online", 0);
  });
}
void Editor::share() {
  remember(); auto wrong = problems(); if (!wrong.empty()) return say("Fix this first: " + wrong[0], true);
  if (const std::string own = ownAssets(); !own.empty()) return say(own, true);
  if (!level_.shareable()) return say("Finish it from the start first, so everyone knows it can be done", true);
  sharing_ = true; // with the next frame
}
void Editor::send(const std::string& photo) {
  connect(); std::string id = level_.online; Level l = level_; l.author = who_; l.lums = -1; if (!l.hub.empty()) l.time = 0, l.cleared.clear(); subs_.clear(); // the server puts the name of the linked account there anyway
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
    auto begin = [this, go, through, playNow, l] { std::function<void()> all = go; if (through) all = [this, go] { goThrough(go); }; if (!playNow || portraitsReady(l)) return all(); fetchPortraits(l); laterLevel_ = l; laterWait_ = 6; later_ = all; };
    if (auto m = missing(l); !m.empty()) { if (through) return notThrough("The level behind this painting uses modded assets. Play it from the level browser once to get them"); return askPacks(m, begin, false); } // never without them: the level could be easier then
    begin();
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
  const Value l = detail_; const std::string id = l["id"].str(), name = l["name"].str(), author = l["author"].str(); const float x = r.x + 40, w = r.w - 80, top = r.y + 36; const bool mine = l["mine"].truthy(), hub = l["hub"].truthy();
  // The picture, and right of it what there is to know.
  const Rect shot{x, top, 320, 180}; gfx_.fill({(x - 3) * ui_.s, (top - 3) * ui_.s, 326 * ui_.s, 186 * ui_.s}, 0xfff8dca4); picture(l, shot, {0, 0, ui_.w(), 720}); wallAt_ = shot;
  const float tx = x + 340, tw = w - 340; float y = top + 12; ui_.labelFit(name, tx, y, tw, 26, INK); y += 29;
  const std::string by = "by " + author; nameLink("maker", l["who"].str(), by, tx, y, tw * .6f, 16, BROWN); if (page_ != Page::Details) return; if (l["inHub"].isString()) { const float at = std::min(tw * .6f, gfx_.textWidth(by, 16 * .78f)) + 6; ui_.labelFit("in the hub \"" + l["inHub"].str() + "\"", tx + at, y, tw - at, 16, BROWN); } y += 28;
  const auto about = wrapped(l["about"].str(), tw, 16); for (size_t k = 0; k < about.size() && k < 3; k++) { ui_.labelFit(about[k], tx, y, tw, 16, INK); y += 21; } if (!about.empty()) y += 7;
  { const int plays = l["plays"].i(), likes = l["likes"].i(), n = l["things"].i(), rev = l["rev"].i() + 1; const Value* t = l.find("teensies"); // levels shared by an older version do not say how many Teensies they have
    float at = fact(Mark::Plays, std::to_string(plays), tx, y, 15, BROWN, "Played " + amount(plays, "time", "times")); if (mine) at = fact(Mark::Likes, std::to_string(likes), at, y, 15, BROWN, amount(likes, "like", "likes"));
    if (t && !hub) at = fact(Mark::Teensies, std::to_string(t->i()), at, y, 15, BROWN, t->i() ? amount(t->i(), "Teensy", "Teensies") + " to free" : "No Teensies to free"); at = fact(Mark::Objects, std::to_string(n), at, y, 15, BROWN, "Built from " + amount(n, "object", "objects"));
    ui_.label("v" + std::to_string(rev), at, y, 15, BROWN); if (ui_.hover({at, y - 11, 40, 22})) ui_.tip("Version " + std::to_string(rev) + ". It goes up when its maker changes how it plays"); } y += 27;
  if (!hub) { float at = fact(Mark::Time, clock(l["time"].num()), tx, y, 15, BROWN, "Its maker finished it in this time"); if (Best best = bestOf(id); best.time > 0) at = fact(Mark::Best, clock(best.time), at, y, 15, 0xff287a30, "Your best time, on version " + std::to_string(best.rev + 1));
    if (const auto& cups = l["cups"].items(); cups.size() == 3) { static const char* const CUPS[] = {"bronze", "silver", "gold"}; for (int k = 0; k < 3; k++) at = fact(Mark(int(Mark::Bronze) + k), std::to_string(cups[size_t(k)].i()), at, y, 15, BROWN, "The " + std::string(CUPS[k]) + " cup takes " + amount(cups[size_t(k)].i(), "lum", "lums")); } y += 17; }
  if (skullsOn_ && !hub) y += difficulty(l, tx, y, tw);
  if (l["hidden"].truthy()) { ui_.label(mine ? "Hidden from others until a moderator looks at it" : l["banned"].truthy() ? "Hidden: its maker is blocked" : "Hidden from everyone but its maker", tx, y + 10, 14, 0xffb03020); y += 24; } y = std::max(y, top + shot.h) + 14;
  // What most come here for.
  float bx = x; auto place = [&](float wide) { const Rect b{bx, y, wide, 38}; bx += wide + 10; return b; };
  if (ui_.button("dplay", place(150), "Play", true)) { leaveFor([this, id] { fetchLevel(id, true); }); return; }
  if (!mine) { const Rect b = place(92); const bool liked = l["liked"].truthy(); if (ui_.button("dlike", b, "", liked)) { if (!liked && !who_.empty()) { ui_.burst(ui_.in.x, ui_.in.y, 18, .55f); ui_.noise(Sound::Like); } online_.ask("POST", "/levels/" + id + "/like", "", [this](int s, const Value& v, const std::string&) { if (needsAccount(s)) return; if (s != 200) return say(v["error"].str(), true); renewed(v); }); return; }
    const std::string likes = std::to_string(l["likes"].i()); const float at = b.x + b.w / 2 - (28 + gfx_.textWidth(likes, 16 * .78f)) / 2; mark(Mark::Likes, {at, b.y + 8, 23, 23}); ui_.label(likes, at + 28, b.y + 19, 16, WHITE); if (ui_.hover(b)) ui_.tip(liked ? "You like it. Click to take that back" : "Like it"); }
  const Rect get = place(mine ? 92.f : 122.f); if (ui_.button("dget", get, mine ? "Edit" : "Edit a copy", false, canEdit(l))) { leaveFor([this, id] { fetchLevel(id, false); }); return; } if (!canEdit(l) && ui_.hover(get)) ui_.tip("Its maker does not let others remix it");
  if (ghosts_ && !hub) raceButton(place(170)); y += 50;
  // The rest, one at a time.
  const bool talks = commentsOn_ && accounts_, board = hub || accounts_; if (!talks) talk_ = false; if (!board && !talk_) tools_ = true; const int said = l["comments"].i(); bx = x; auto tab = [&](const char* key, const std::string& text, float wide, bool on) { const Rect b{bx, y, wide, 28}; bx += wide + 8; return ui_.button(key, b, text, on) && !on; };
  if (board && tab("dtimes", hub ? "Its levels" : "Best times", 116, !tools_ && !talk_)) { tools_ = talk_ = false; ui_.replay(hub ? "subs" : "times"); } if (talks && tab("dtalk", said ? "Comments (" + std::to_string(said) + ")" : "Comments", 136, talk_)) openTalk(); if (tab("tools", "More", 76, tools_)) { tools_ = true; talk_ = false; }
  gfx_.fill({x * ui_.s, (y + 33) * ui_.s, w * ui_.s, 2 * ui_.s}, 0x507a5030); y += 49; const Rect rest{x, y, w, r.y + r.h - 64 - y};
  if (talk_) comments(rest); else if (tools_) moreTools(rest); else if (hub) subList(l, rest); else leaderboard(rest);
  if (page_ == Page::Details && ui_.button("back", {r.x + r.w / 2 - 65, r.y + r.h - 54, 130, 28}, "Back")) goBack();
}
/** On the page of a level, under "More": what is seldom needed, and what moderators do. */
void Editor::moreTools(Rect r) {
  const Value l = detail_; const std::string id = l["id"].str(), name = l["name"].str(), author = l["author"].str(); const bool mine = l["mine"].truthy(); const float x = r.x, wide = 152, first = x + r.w - 4 * (wide + 8) + 8; float y = r.y - 4;
  auto words = [&](const std::string& t) { ui_.labelFit(t, x, y + 15, first - x - 10, 15, INK); }; float at = first; auto place = [&](float room) { const Rect b{at, y, room, 30}; at += room + 8; return b; }; auto line = [&] { y += 39; at = first; };
  words("This level"); wallButton(l, place(wide));
  if (const Rect c = place(wide); ui_.button("copyid", c, "Copy id")) { copyText(id); say("Copied the id of \"" + name.substr(0, 30) + "\". Paste it into a Painting to lead there"); } else if (ui_.hover(c)) ui_.tip("The id of this level, for a Painting in one of yours that leads here");
  if (mine) {
    if (!l["pic"].isNull()) { const Rect b = place(wide); if (ui_.button("retake", b, "Retake picture", false, !online_.busy())) { leaveFor([this, id] { page_ = Page::Details; retake(id); }); return; } if (ui_.hover(b)) ui_.tip("Choose another view of the level for its picture. Nothing else about it changes"); }
    if (ui_.button("dgone", place(wide), "Remove")) { confirmText_ = "Remove \"" + name.substr(0, 30) + "\" for everyone? This cannot be undone"; confirm_ = [this, id] { page_ = Page::Details; online_.ask("DELETE", "/levels/" + id, "", [this, id](int s, const Value& v, const std::string&) { if (s != 200) return say(v["error"].str(), true); say("Removed for everyone"); if (page_ == Page::Details && detail_["id"].str() == id) return backToList(); fetchList(); }); }; page_ = Page::Confirm; }
    return;
  }
  line(); words("Report it to the moderators");
  for (auto& q : WHY) { const std::string why = q[0]; if (ui_.button("why" + why, place(wide), q[1])) online_.ask("POST", "/levels/" + id + "/report?why=" + why, "", [this, id, name](int status, const Value& v, const std::string&) {
    if (needsAccount(status)) return; if (status != 200) return say(v["error"].str(), true);
    if (!moderator_) hide("hiddenLevels", id, name);
    say(moderator_ ? "Reported" : "Thank you. A moderator will look, and you will not see it again"); if (page_ == Page::Details) return backToList();
    fetchList(); }); }
  line(); words("Hide it, only for you");
  if (ui_.button("hidel", place(wide), "Hide this level")) { hide("hiddenLevels", id, name); say("Hidden. Bring it back under My levels, Shared online"); backToList(); return; }
  if (ui_.button("hidem", place(2 * wide + 8), "Hide everything by this maker")) { hide("hiddenMakers", l["maker"].str(), author); say("Hidden. Bring them back under My levels, Shared online"); backToList(); return; }
  if (!moderator_) return;
  line(); std::string said; for (auto& q : WHY) if (int n = l["reports"][q[0]].i()) said += (said.empty() ? "" : ", ") + std::string(q[1]) + " " + std::to_string(n); ui_.labelFit("Moderators only. Reports: " + (said.empty() ? "none" : said), x, y + 10, r.w, 15, BROWN); y += 22;
  auto sure = [&](const std::string& text, const std::string& act) { confirmText_ = text; confirm_ = [this, act] { page_ = Page::Details; judge(act); }; page_ = Page::Confirm; }; at = x;
  if (ui_.button("mkeep", place(wide), "It is fine")) judge("keep");
  if (ui_.button("mhide", place(wide), "Hide for everyone")) judge("hide");
  if (l["banned"].truthy()) { if (ui_.button("munban", place(wide), "Unblock maker")) judge("unban"); } else if (ui_.button("mban", place(wide), "Block maker")) sure("Block \"" + author.substr(0, 24) + "\"? All their levels disappear, and they cannot share", "ban");
  if (ui_.button("mgone", place(wide), "Remove for ever")) sure("Remove \"" + name.substr(0, 30) + "\" for everyone? This cannot be undone", "remove");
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
  if (menuTabs(r, MenuTab::Online)) return; const float y = r.y + 74; float right = r.x + r.w - 40; auto place = [&](float wide) { right -= wide; const Rect b{right, y, wide, 30}; right -= 8; return b; };
  static const char* const BY[] = {"New", "Most liked", "Most played"}; auto show = [&](int sort) { sort_ = sort; listPage_ = 0; fetchList(); };
  if (moderator_ && ui_.button("reports", place(104), "Reports " + std::to_string(listed_["waiting"].i()), sort_ == 4)) show(sort_ == 4 ? 0 : 4);
  const Rect by = place(160); if (ui_.button("sort", by, std::string("Sort: ") + BY[sort_ < 3 ? sort_ : 0], false, sort_ < 3)) show((sort_ + 1) % 3); if (ui_.hover(by)) ui_.tip("Which levels come first. Click for the next");
  if (skullsOn_) { const Rect b = place(64); if (ui_.button("only", b, "", only_ > 0)) { only_ = (only_ + 1) % 6; listPage_ = 0; fetchList(); } if (ui_.hover(b)) ui_.tip(only_ ? "Shows only levels with " + std::to_string(only_) + (only_ == 1 ? " skull" : " skulls") + ". Click for the next" : "Shows levels of every difficulty. Click to pick one"); skull({b.x + 8, b.y + 4, 22, 22}); ui_.label(only_ ? std::to_string(only_) : "All", b.x + 44, b.y + 15, 14, WHITE, .5f); }
  if (ui_.textField("find", {r.x + 40, y, right - r.x - 40, 30}, find_, "Search by name or maker")) listWait_ = .4f;
  onlineList(r, r.y + 118);
}
/** The shared levels from `y` down, and the row of buttons under them. */
void Editor::onlineList(Rect r, float y) {
  trail_.clear(); const float x = r.x + 40, bottom = r.y + r.h - 64, b = r.y + r.h - 54; const Page here = page_;
  if (listWait_ > 0 && (listWait_ -= ui_.dt) <= 0) { listPage_ = 0; fetchList(); }
  if (!listNote_.empty()) ui_.note(listNote_, r.x + r.w / 2, y + 90, 17, INK);
  else { std::vector<Value> all; for (auto& l : listed_["levels"].items()) if (sort_ == 4 || !hiddenHere(l)) all.push_back(l); cards("online", {x, y, r.w - 80, bottom - y}, all); if (page_ != here) return; }
  discordButton(r); const int pages = std::max(1, listed_["pages"].i());
  if (mineShown()) {
    const size_t hid = settings_["hiddenMakers"].size() + settings_["hiddenLevels"].size(); if (hid && ui_.button("hid", {x, b, 130, 28}, "Hidden (" + std::to_string(hid) + ")")) { ui_.replay("hidden"); page_ = Page::Hidden; return; }
    if (!accounts_ && listed_["code"].isString()) ui_.label("Your maker code: " + listed_["code"].str(), x + (hid ? 144 : 0), b + 15, 13, BROWN);
  } else { const Rect n{x, b, 100, 28}; if (ui_.button("whatsnew", n, "What's new")) return openNews(); if (ui_.hover(n)) ui_.tip("What changed in each version of the mod"); }
  if (menuClose(r)) return;
  if (pages > 1) { const float at = r.x + r.w - 354; if (ui_.iconButton("prev", {at, b, 28, 28}, Icon::Left, false, listPage_ > 0)) { listPage_--; fetchList(); } ui_.label(std::to_string(listPage_ + 1) + " of " + std::to_string(pages), at + 78, b + 15, 15, INK, .5f); if (ui_.iconButton("next", {at + 128, b, 28, 28}, Icon::Right, false, listPage_ + 1 < pages)) { listPage_++; fetchList(); } }
}

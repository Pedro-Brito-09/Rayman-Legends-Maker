// Pages about one player, and finding the way back through levels and players.
#include "editor.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr uint32_t BROWN = 0xff7a5030, BLUE = 0xff1c4a90;
bool isWho(const std::string& s) { return (s.size() == 10 || s.size() == 12) && s.find_first_not_of("0123456789abcdef") == std::string::npos; }
std::string day(double ms) {
  if (!(ms > 0 && ms < 4e12)) return "";
  static const char* const MONTHS[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
  uint64_t t = uint64_t(ms) * 10000 + 116444736000000000ull; FILETIME f{DWORD(t), DWORD(t >> 32)}, l; SYSTEMTIME s; if (!FileTimeToLocalFileTime(&f, &l) || !FileTimeToSystemTime(&l, &s)) return "";
  return std::to_string(s.wDay) + " " + MONTHS[s.wMonth - 1] + " " + std::to_string(s.wYear);
}
}

/** Remembers this page, so that goBack comes here again. */
void Editor::follow() { trail_.push_back({page_, page_ == Page::Details ? detail_ : page_ == Page::Profile ? profile_ : Value()}); if (trail_.size() > 30) trail_.erase(trail_.begin()); }
void Editor::goBack() {
  backwards_ = true; auto here = profile_["who"].str(); // starting a level leaves a mark, also when it could not be had
  while (page_ == Page::Profile && !trail_.empty() && trail_.back().page == Page::Profile && trail_.back().about["who"].str() == here) trail_.pop_back();
  if (trail_.empty()) return backToList();
  Step to = trail_.back(); trail_.pop_back(); page_ = to.page;
  if (page_ == Page::Details) { detail_ = to.about; tools_ = false; if (talk_ && commentsOn_) fetchTalk(); fetchTimes(detail_["id"].str().substr(0, 40)); } else if (page_ == Page::Profile) { profileAsk_++; profileNote_.clear(); showProfile(to.about); }
}
/** A name that opens its owner's profile; only a name if the server has none. `who`: their number or their maker code. */
void Editor::nameLink(const std::string& id, const std::string& who, const std::string& text, float x, float y, float w, float size, uint32_t colour, float align) {
  if (!profiles_ || !isWho(who)) return ui_.labelFit(text, x, y, w, size, colour, align);
  if (ui_.link(id, text, x, y, w, size, colour, align)) openProfile(who);
}
void Editor::openProfile(const std::string& who) { if (!isWho(who)) return; if (page_ != Page::Profile) follow(); page_ = Page::Profile; profile_ = Value(); fetchProfile(who); }
void Editor::fetchProfile(const std::string& who) {
  int mine = ++profileAsk_; if (profile_.isNull()) profileNote_ = "Looking for this player...";
  online_.ask("GET", "/players/" + who, "", [this, mine](int status, const Value& v, const std::string&) {
    if (mine != profileAsk_) return;
    if (status != 200) { if (profile_.isNull()) profileNote_ = v["error"].str(); return; } profileNote_.clear(); showProfile(v);
  });
}
void Editor::showProfile(const Value& v) { profile_ = v; profileAt_ = ui_.time(); ui_.replay("theirs"); ui_.scrollTo("theirs", 0); }
/** Somebody's Discord picture in a circle; their first letter if there is none. */
void Editor::face(const Value& p, float x, float y, float radius) {
  float s = ui_.s; Vec2 c{x * s, y * s}; std::string who = p["who"].str().substr(0, 10), pic = p["pic"].str().substr(0, 20), name = p["name"].str(); const Texture* photo = nullptr;
  if (!pic.empty() && isWho(who)) { std::string key = "player " + who + " " + pic; photo = photos_.get(gfx_, key, [&] { online_.ask("GET", "/players/" + who + "/picture", "", [this, key](int status, const Value&, const std::string& file) { photos_.came(key, status == 200 ? file : ""); }, true); }); }
  gfx_.circle({c.x, c.y + 3 * s}, (radius + 5) * s, 0x40000000); gfx_.circle(c, (radius + 5) * s, 0xff8a5a2b); gfx_.circle(c, (radius + 2.5f) * s, 0xfffff0d8);
  float in = ui_.glow("face" + who + pic, photo != nullptr, 7);
  if (in < 1) { static const uint32_t COLOURS[] = {0xff5865f2, 0xff2f9e6e, 0xffd9822b, 0xffc2415c, 0xff7a52c7, 0xff2b8fb8}; int sum = 0; for (char q : who) sum += q; gfx_.circle(c, radius * s, COLOURS[sum % 6]); ui_.label(name.empty() ? "?" : std::string(1, char(toupper(uint8_t(name[0])))), x, y, radius * 1.1f, WHITE, .5f); }
  if (photo) gfx_.disc(*photo, c, radius * s, fade(WHITE, in));
}
/** With the tabs on top when it was not opened from another page: then it is the player's own. */
void Editor::profilePage(Rect r) {
  const Rect page = r; const bool tabs = trail_.empty(); if (tabs) { if (menuTabs(r, MenuTab::Me)) return; r.y += 38; r.h -= 38; } auto out = [&](Rect b) { if (tabs) return menuClose(page); if (!ui_.button("back", b, "Back")) return false; goBack(); return true; };
  const Value p = profile_; float x = r.x + 40, w = r.w - 80, m = r.x + r.w / 2, foot = r.y + r.h - 54; bool you = p["you"].truthy();
  if (p.isNull()) { if (!tabs) ui_.label("Player", m, r.y + 40, 24, INK, .5f); ui_.note(profileNote_, m, r.y + 260, 17, INK); out({m - 70, foot, 140, 34}); return; }
  float age = ui_.time() - profileAt_, pop = std::min(1.f, age / .45f), e = 1 - (1 - pop) * (1 - pop) * (1 - pop), tx = x + 124;
  ui_.grow({x, r.y + 34, 100, 100}, .6f + .4f * e + .12f * std::sin(pop * 3.1416f)); face(p, x + 52, r.y + 84, 46); gfx_.pop();
  ui_.labelFit(p["name"].str().substr(0, 40), tx, r.y + 56, w - 124, 28, BLUE); float ty = r.y + 86;
  if (std::string h = p["handle"].str().substr(0, 40); !h.empty()) { ui_.labelFit("@" + h + " on Discord", tx, ty, w - 124, 15, BROWN); ty += 23; }
  if (std::string d = day(p["joined"].num()); !d.empty()) ui_.label("Here since " + d, tx, ty, 14, BROWN);
  if (p["banned"].truthy()) ui_.label("Blocked", r.x + r.w - 40, r.y + 109, 15, 0xffb03020, 1);
  struct { const char *key, *one, *many, *tip; } const STATS[] = {{"shared", "level shared", "levels shared", "Levels made and shared here"}, {"plays", "play", "plays", "How often others played those levels"}, {"likes", "like", "likes", "Likes on those levels"}, {"finished", "level finished", "levels finished", "Levels by other makers, finished from the start"}, {"firsts", "first place", "first places", "Fastest of all on a level by another maker"}};
  float y = r.y + 148, each = (w - 4 * 8) / 5;
  for (int k = 0; k < 5; k++) {
    auto& q = STATS[k]; Rect b{x + k * (each + 8), y, each, 62}; int n = p[q.key].i(); float t = std::clamp((age - .08f - .07f * k) / .6f, 0.f, 1.f), up = 1 - (1 - t) * (1 - t) * (1 - t); bool over = ui_.hover(b); float lit = ui_.glow("stat" + std::string(q.key), over); if (over) ui_.tip(q.tip);
    ui_.grow(b, (.8f + .2f * up) * (1 + .04f * lit), std::min(1.f, t * 4)); gfx_.fill({b.x * ui_.s, b.y * ui_.s, b.w * ui_.s, b.h * ui_.s}, fade(0xff406fb4, .16f + .14f * lit));
    ui_.label(std::to_string(int(std::lround(double(n) * double(up)))), b.x + b.w / 2, b.y + 24, 25, k == 4 && n ? 0xffb05a00 : INK, .5f); ui_.labelFit(n == 1 ? q.one : q.many, b.x + b.w / 2, b.y + 48, b.w - 8, 13, BROWN, .5f); gfx_.pop();
  }
  y += 84; const auto& all = p["levels"].items(); int shared = p["shared"].i(); ui_.label(you ? "Your levels" : "Levels by " + p["name"].str().substr(0, 24), x, y, 18, INK); if (shared > int(all.size())) ui_.label("the newest " + std::to_string(all.size()), x + w, y, 14, BROWN, 1);
  y += 16; float bottom = r.y + r.h - 66;
  if (all.empty()) ui_.label(you ? "You have not shared a level yet" : "None yet", m, y + (bottom - y) / 2, 16, INK, .5f);
  else cards("theirs", {x, y, w, bottom - y}, all);
  if (page_ != Page::Profile) return;
  if (you && !who_.empty()) {
    if (ui_.button("renew", {x, foot, 190, 28}, "Update from Discord")) startLink();
    if (ui_.button("account", {r.x + r.w - 40 - 130, foot, 130, 28}, "Account")) { follow(); page_ = Page::Account; }
  }
  out({m - 70, foot, 140, 34});
}

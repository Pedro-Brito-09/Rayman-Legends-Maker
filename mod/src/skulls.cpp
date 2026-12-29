// How hard levels are: one to five skulls, the ones the game itself uses for that.
#include "editor.h"
#include <algorithm>

namespace {
constexpr uint32_t BROWN = 0xff7a5030; constexpr const char* SKULL = "world/home/actor/difficultyindicator/animation/difficultyindicator_a1.tga";
constexpr const char* WORDS[] = {"", "Very easy", "Easy", "Medium", "Hard", "Very hard"};
}
/** Five skulls from x on, `n` of them lit. With an `id` they can be picked: returns the one clicked, or 0. */
int Editor::skulls(const std::string& id, float x, float y, float size, int n) {
  int over = 0, got = 0; float gap = size * 1.12f; bool pick = !id.empty(); const Texture& t = gfx_.texture(SKULL);
  if (pick) for (int k = 1; k <= 5; k++) if (ui_.hover({x + float(k - 1) * gap, y - size / 2, gap, size})) over = k;
  if (over) { if (id != "rate") ui_.tip(WORDS[over]); if (skullOver_ != id + char('0' + over)) { skullOver_ = id + char('0' + over); ui_.noise(Sound::Hover, .85f + .08f * float(over)); } if (ui_.in.pressed) got = over; } else if (skullOver_.starts_with(id) && skullOver_.size() == id.size() + 1 && pick) skullOver_.clear();
  for (int k = 1; k <= 5; k++) {
    Rect r{x + float(k - 1) * gap, y - size / 2, size, size}; bool lit = k <= (over ? over : n); float a = lit, up = 0; if (pick) { a = ui_.glow(id + char('0' + k), lit, 18); up = ui_.glow(id + "o" + char('0' + k), over == k, 16); }
    ui_.grow(r, 1 + .22f * up, 1, up * .12f * std::sin(ui_.time() * 9)); if (t.t) { float s = ui_.s; Rect p{r.x * s, r.y * s, r.w * s, r.h * s}; gfx_.image(t, p, {0, 0, t.w, t.h}, 0x40302010); if (a > 0) gfx_.image(t, p, {0, 0, t.w, t.h}, fade(WHITE, a)); } else ui_.label(lit ? "X" : "-", r.x + size / 2, y, size, INK, .5f); gfx_.pop();
  }
  if (got) { ui_.burst(x + (float(got) - .5f) * gap, y, 14, .5f); ui_.noise(Sound::Place); }
  return got;
}
void Editor::skull(Rect r) { const Texture& t = gfx_.texture(SKULL); float s = ui_.s; if (t.t) gfx_.image(t, {r.x * s, r.y * s, r.w * s, r.h * s}, {0, 0, t.w, t.h}); }
void Editor::mark(Mark m, Rect r) {
  static const char* const MENU = "world/common/ui/drcmenubuttons/animation/boutonsdrcmenu_a1.tga";
  static const struct { const char* file; Rect at; uint32_t color = WHITE; } MARKS[] = {{"world/common/ui/menustart/pc/inputconfiguration/arrow/animation/arrow_pack_p130620085114_001_0.tga", {51, 0, 30, 38}, 0xffe8681c}, {"world/common/friendly/bubbleprize/animation/bubbleprize_a4.tga", {44, 71, 160, 126}}, {"world/common/ui/medal/animation/medal_f1.tga", {0, 0, 128, 128}},
    {"world/mountain/maze/playground/platform/wagoon/platform_cube.tga", {31, 68, 959, 884}}, {"world/common/ui/icons/textures/icons.tga", {0, 0, 56, 62}}, {MENU, {868, 8, 268, 326}},
    {MENU, {1182, 225, 68, 74}}, {MENU, {1176, 138, 78, 78}}, {MENU, {1156, 12, 118, 118}}, {"world/common/friendly/bubbleprize/animation/bubbleprize_a11.tga", {14, 34, 222, 180}}};
  const auto& k = MARKS[int(m)]; const Texture& t = gfx_.texture(k.file); if (!t.t) return; const float s = ui_.s, fit = std::min(r.w / k.at.w, r.h / k.at.h), w = k.at.w * fit, h = k.at.h * fit;
  gfx_.image(t, {(r.x + (r.w - w) / 2) * s, (r.y + (r.h - h) / 2) * s, w * s, h * s}, k.at, k.color);
}
float Editor::fact(Mark m, const std::string& number, float x, float y, float size, uint32_t color, const std::string& tip) {
  const float box = size * 1.45f, wide = gfx_.textWidth(number, size * .78f); mark(m, {x, y - box / 2, box, box}); ui_.label(number, x + box + 4, y, size, color);
  if (ui_.hover({x, y - box / 2, box + 4 + wide, box})) ui_.tip(tip); return x + box + 4 + wide + size;
}
/** On the page of a level: how hard it is and who says so, and what this player may say about it. Returns how high it is. */
float Editor::difficulty(const Value& l, float x, float y, float w) {
  std::string id = l["id"].str().substr(0, 40); int n = std::clamp(l["hard"].i(), 0, 5), votes = l["votes"].i(), lock = l["lock"].i(); bool mine = l["mine"].truthy(); float y0 = y; char t[80];
  ui_.label("Difficulty", x, y + 10, 14, BROWN); int set = skulls(moderator_ ? "hset" + id : "", x + 72, y + 10, 20, n); float tx = x + 192; snprintf(t, 80, "%.1f from %d %s", l["average"].num(), votes, votes == 1 ? "vote" : "votes");
  std::string why = lock ? "Set by a moderator" : !n ? "Nobody rated it yet" : votes >= 3 || (votes && !l["guess"].i() && mine) ? t : votes ? std::to_string(votes) + (votes == 1 ? " vote so far" : " votes so far") : "Its maker's guess";
  ui_.labelFit(why, tx, y + 10, w - 192 - (moderator_ && n ? 74 : 0), 14, BROWN); if (set) rate("lock", set);
  if (moderator_ && n) { Rect b{x + w - 66, y - 1, 66, 22}; if (ui_.button("hlock", b, lock ? "Unlock" : "Lock", lock > 0)) rate("lock", lock ? 0 : n); if (ui_.hover(b)) ui_.tip(lock ? "Let the votes of players decide again" : "Votes no longer change it. Click a skull to set it yourself"); }
  y += 24; Best best = bestOf(id); if (!mine && (best.time <= 0 || who_.empty())) return y - y0;
  int own = mine ? l["guess"].i() : best.vote; ui_.label(mine ? "Your guess" : "Your vote", x, y + 10, 14, 0xff287a30); if (int k = skulls("hown" + id, x + 72, y + 10, 20, own)) rate("hard", k); if (!own) ui_.labelFit("Click how hard it is", tx, y + 10, w - 192, 14, BROWN);
  return y + 24 - y0;
}
/** Sends a vote or the maker's guess ("hard"), or what a moderator decides ("lock"), for the level on the page. */
void Editor::rate(const std::string& act, int n, bool again) {
  std::string id = detail_["id"].str().substr(0, 40); bool vote = act == "hard" && !detail_["mine"].truthy();
  online_.ask("POST", "/levels/" + id + "/" + act + "?n=" + std::to_string(n), "", [this, id, act, n, vote, again](int status, const Value& v, const std::string&) {
    if (needsAccount(status)) return;
    if (status == 400 && vote && !again) if (Best b = bestOf(id); b.time > 0) // the time that proves they finished it has not arrived yet
      return online_.ask("POST", "/me", Value::object({{"done", Value::object({{id, Value::array({b.time, b.rev})}})}}).dump(), [this, id, act, n](int, const Value&, const std::string&) { if (detail_["id"].str() == id) rate(act, n, true); });
    if (status != 200) return say(v["error"].str(), true);
    if (vote) { Best b = bestOf(id); b.vote = n; keepBest(id, b); store_.saveSettings(settings_); }
    if (detail_["id"].str() == id) detail_ = v; auto& now = listed_.at("levels").items(); for (auto& l : now) if (l["id"].str() == id) l = v;
    say(act == "lock" ? n ? "Locked at " + std::string(WORDS[n]) : "Unlocked. The votes decide again" : vote ? "Thank you for your vote" : "Changed for everyone");
  });
}
/** After the first finish of somebody's level. */
void Editor::ratePage(Rect r) {
  float m = r.x + r.w / 2; ui_.label("How hard was it?", m, r.y + 44, 24, INK, .5f); int n = skulls("rate", m - 137, r.y + 104, 50, 0); for (int k = 1; k <= 5; k++) if (ui_.in.key('0' + k)) n = k;
  int over = skullOver_.starts_with("rate") && skullOver_.size() == 5 ? skullOver_[4] - '0' : 0; ui_.label(over ? WORDS[over] : "Your vote helps others choose", m, r.y + 150, 16, over ? INK : BROWN, .5f);
  if (n) { page_ = Page::Details; rate("hard", n); return; }
  if (ui_.button("later", {m - 60, r.y + r.h - 50, 120, 30}, "Not now")) page_ = Page::Details;
}

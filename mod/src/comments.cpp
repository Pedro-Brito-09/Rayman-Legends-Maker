// What players write under a level, on its page. Read from the server when somebody opens it.
#include "editor.h"
#include <algorithm>
#include <cmath>
#include <ctime>

namespace {
constexpr uint32_t BROWN = 0xff7a5030, BLUE = 0xff1c4a90, ALARM = 0xffb03020; constexpr float TALL = 15, LINE = 20; constexpr size_t LONGEST = 200;
std::string ago(double ms) {
  const double s = std::max(0., double(time(nullptr)) - ms / 1000); static const struct { double of; const char* name; } STEPS[] = {{31536000, "year"}, {2592000, "month"}, {604800, "week"}, {86400, "day"}, {3600, "hour"}, {60, "minute"}};
  for (auto& q : STEPS) if (s >= q.of) { const int n = int(s / q.of); return std::to_string(n) + " " + q.name + (n == 1 ? "" : "s") + " ago"; } return "just now";
}
}

/** Words broken into lines of at most `w`; a longer word is cut. */
std::vector<std::string> Editor::wrapped(const std::string& s, float w, float size) {
  std::vector<std::string> out; std::string line, word; auto fits = [&](const std::string& t) { return gfx_.textWidth(t, size * .78f) <= w; };
  auto put = [&] { while (!word.empty()) { const std::string more = line.empty() ? word : line + " " + word; if (fits(more)) { line = more; word.clear(); } else if (!line.empty()) { out.push_back(line); line.clear(); } else { size_t n = word.size(); while (n > 1 && !fits(word.substr(0, n))) n--; out.push_back(word.substr(0, n)); word.erase(0, n); } } };
  for (char c : s) if (c == ' ') put(); else word += c; put(); if (!line.empty()) out.push_back(line); return out;
}
void Editor::openTalk() { talk_ = true; tools_ = false; ui_.replay("said"); ui_.scrollTo("said", 0); fetchTalk(); }
void Editor::fetchTalk() {
  const std::string id = detail_["id"].str().substr(0, 40); if (saidOf_ != id) { saidOf_ = id; said_ = Value(); saidText_.clear(); } saidNote_ = "Reading the comments..."; const int mine = ++saidAsk_;
  online_.ask("GET", "/levels/" + id + "/comments", "", [this, mine, id](int status, const Value& v, const std::string&) { if (mine != saidAsk_) return; if (status != 200) { saidNote_ = v["error"].str(); return; } heard(id, v); });
}
/** Takes over what the server says now, also as the number on the button and in the list. */
void Editor::heard(const std::string& id, const Value& v) {
  saidAsk_++; if (saidOf_ != id) return; said_ = v; saidNote_.clear(); saidLines_.clear();
  auto count = [&](Value& l) { if (l["id"].str().substr(0, 40) == id) l.at("comments") = v["count"].i(); }; if (detail_.isObject()) count(detail_); if (listed_["levels"].isArray()) for (auto& l : listed_.at("levels").items()) count(l);
}
void Editor::askTalk(const std::string& method, const std::string& rest, const std::string& body, const std::string& done, bool mine) {
  const std::string id = saidOf_; if (mine) sending_ = true;
  online_.ask(method, "/levels/" + id + "/comments" + rest, body, [this, id, done, mine](int status, const Value& v, const std::string&) {
    if (mine) sending_ = false; if (needsAccount(status)) return; if (status != 200) return say(v["error"].str().empty() ? "That did not work" : v["error"].str(), true); // what was written stays in its box
    if (mine && saidOf_ == id) { saidText_.clear(); ui_.scrollTo("said", 0); ui_.replay("said"); } heard(id, v); if (!done.empty()) say(done); });
}
void Editor::comments(Rect r) {
  if (saidOf_ != detail_["id"].str().substr(0, 40)) fetchTalk(); const bool owner = detail_["mine"].truthy(); const float w = r.w, in = w - 14;
  // Writing one.
  const bool typing = ui_.focused("said"); const std::string left = std::to_string(LONGEST - saidText_.size()); const bool enter = typing && ui_.in.key(VK_RETURN);
  ui_.textField("said", {r.x, r.y - 6, w - 96, 32}, saidText_, who_.empty() ? "Link your Discord account to write a comment" : owner ? "Write to the players of your level" : "Write a comment", LONGEST);
  const bool some = saidText_.find_first_not_of(' ') != std::string::npos; if (LONGEST - saidText_.size() <= 50 && some) ui_.label(left + " left", r.x + w - 96, r.y + 35, 12, BROWN, 1);
  if ((ui_.button("saysend", {r.x + w - 88, r.y - 6, 88, 32}, "Send", some, some && !sending_) || (enter && some && !sending_))) { if (who_.empty()) return startLink(); return askTalk("POST", "", Value::object({{"text", saidText_}}).dump(), "", true); }
  const float top = r.y + 44, high = r.h - 44; const auto& all = said_["comments"].items();
  if (said_.isNull() || all.empty()) return ui_.note(!saidNote_.empty() ? saidNote_ : "No comments yet. Write the first one!", r.x + w / 2, top + high / 2, 16, INK);
  if (saidLines_.size() != all.size()) { saidLines_.clear(); for (auto& c : all) saidLines_.push_back(wrapped(c["text"].str().substr(0, LONGEST), in - 24, TALL)); }
  std::function<void()> then; ui_.scroll("said", {r.x, top, w, high}, [&](float y) {
    const float y0 = y; for (size_t k = 0; k < all.size(); k++) {
      const Value& c = all[k]; const auto& lines = saidLines_[k]; const float tall = 34 + LINE * float(std::max<size_t>(1, lines.size())); if (y > top + high || y + tall < top) { y += tall + 6; continue; }
      const std::string n = std::to_string(c["id"].i()); const bool you = c["you"].truthy(), hidden = c["hidden"].truthy(); const int reports = c["reports"].i(); auto row = ui_.row("said", y); const float s = ui_.s, lit = ui_.glow("saidrow" + n, ui_.hover({r.x, y, in, tall}));
      gfx_.fill({r.x * s, y * s, in * s, tall * s}, fade(hidden || reports ? ALARM : you ? 0xffffc93c : 0xff406fb4, (you ? .28f : .1f) + .08f * lit));
      const std::string name = c["name"].str().substr(0, 40); const float wide = std::min(230.f, gfx_.textWidth(name, TALL * .78f)); nameLink("saidby" + n, c["who"].str(), name, r.x + 12, y + 15, 230, TALL, BLUE); float at = r.x + 12 + wide + 10;
      std::string about = ago(c["at"].num()); if (c["maker"].truthy()) about = "maker, " + about; if (hidden) about += ", hidden until a moderator looks"; else if (c["banned"].truthy()) about += ", blocked"; if (reports) about += ", " + amount(reports, "report", "reports"); ui_.labelFit(about, at, y + 15, r.x + in - (moderator_ ? 250 : 90) - at, 13, hidden || reports ? ALARM : BROWN);
      for (size_t j = 0; j < lines.size(); j++) ui_.label(lines[j], r.x + 12, y + 36 + LINE * float(j), TALL, INK);
      // Buttons, from the right. Everybody sees the one that is for them.
      float b = r.x + in - 6; auto button = [&](const char* id, const char* label, float room) { b -= room; const bool hit = ui_.button(std::string(id) + n, {b, y + 4, room - 6, 22}, label); return hit; };
      if (you || owner || moderator_) { if (button("saidgone", "Delete", 70)) then = [this, n, text = c["text"].str().substr(0, 40)] { confirmText_ = "Delete the comment \"" + text + "\"?"; confirm_ = [this, n] { page_ = Page::Details; askTalk("DELETE", "/" + n, "", "Deleted"); }; page_ = Page::Confirm; }; }
      if (!you && !moderator_) { if (button("saidbad", "Report", 70)) then = [this, n] { askTalk("POST", "/" + n + "/report", "", "Thank you. A moderator will look at it"); }; }
      if (moderator_ && !you) { const bool blocked = c["banned"].truthy(); if (button("saidban", blocked ? "Unblock" : "Block", 74)) then = [this, blocked, who = c["who"].str().substr(0, 10), name] { auto go = [this, who, blocked] { page_ = Page::Details; online_.ask("POST", "/players/" + who + (blocked ? "/unban" : "/ban"), "", [this, blocked](int status, const Value& v, const std::string&) { if (status != 200) return say(v["error"].str(), true); say(blocked ? "Unblocked" : "Blocked. Their levels and comments are hidden"); if (page_ == Page::Details && talk_) fetchTalk(); }); }; if (blocked) return go(); confirmText_ = "Block \"" + name.substr(0, 24) + "\"? All their levels and comments disappear"; confirm_ = go; page_ = Page::Confirm; }; }
      if (moderator_ && (hidden || reports) && button("saidfine", "It is fine", 84)) then = [this, n] { askTalk("POST", "/" + n + "/keep", "", "Kept. Its reports are cleared"); };
      y += tall + 6;
    }
    return y - y0;
  });
  if (then) then();
}

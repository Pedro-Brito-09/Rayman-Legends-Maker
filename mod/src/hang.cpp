// Shared levels as paintings in the player's own gallery: the button on a level's page, and playing from the gallery.
#include "editor.h"
#include <algorithm>
#include <cmath>

std::wstring Editor::wallFile(const std::string& key) const { if (gallery_.game().empty()) return {}; const std::wstring at = gallery_.game() + L"\\LevelEditor\\gallery\\"; CreateDirectoryW((gallery_.game() + L"\\LevelEditor").c_str(), nullptr); CreateDirectoryW(at.c_str(), nullptr); return at + std::wstring(key.begin(), key.end()) + L".jpg"; }
void Editor::readWall() {
  gallery_.install(folder_); std::vector<Gallery::Work> all;
  for (auto& w : settings_["gallery"].items()) if (all.size() < Gallery::MOST && !w["id"].str().empty() && w["key"].str().rfind("wall", 0) == 0) all.push_back({w["id"].str(), w["name"].str(), w["by"].str(), w["key"].str(), std::clamp(w["hard"].i(), 0, 5)});
  // Painted in another way since version 2.1.0: another name, so that they are made anew from the pictures that were kept.
  for (auto& w : all) if (w.key.rfind("wall1_", 0) == 0) { const std::wstring from = wallFile(w.key); w.key[4] = '2'; MoveFileExW(from.c_str(), wallFile(w.key).c_str(), MOVEFILE_REPLACE_EXISTING); }
  gallery_.want(std::move(all)); gallery_.sweep(); wallCheck_ = true;
}
/** Paintings whose files are not there: the game was installed anew, or they were made by an older version. The pictures are kept. */
void Editor::remakeWall() {
  if (!wallCheck_) return; wallCheck_ = false;
  for (auto& w : gallery_.works()) if (!gallery_.made(w.key)) { std::string file; Canvas c; if (store_.read(wallFile(w.key), file) && gfx_.pixels({file.begin(), file.end()}, c)) gallery_.make(w.key, std::move(c), w.hard); }
}
bool Editor::onWall(const std::string& id) const { auto& all = gallery_.works(); return std::any_of(all.begin(), all.end(), [&](const Gallery::Work& w) { return w.id == id; }); }
void Editor::keepWall(std::vector<Gallery::Work> all) {
  Value list = Value::array(); for (auto& w : all) list.items().push_back(Value::object({{"id", w.id}, {"name", w.name}, {"by", w.by}, {"key", w.key}, {"hard", w.hard}}));
  settings_.at("gallery") = list; store_.saveSettings(settings_); gallery_.want(std::move(all));
}
void Editor::takeDown(const std::string& id) { auto all = gallery_.works(); for (auto& w : all) if (w.id == id) DeleteFileW(wallFile(w.key).c_str()); std::erase_if(all, [&](const Gallery::Work& w) { return w.id == id; }); keepWall(std::move(all)); }
/** With a picture of the level, a JPEG file. */
void Editor::hangUp(const Value& l, const std::string& file) {
  const std::string id = l["id"].str(), key = Gallery::keyOf(id, l["pic"].str(), std::clamp(l["hard"].i(), 0, 5)); Canvas c; if (file.empty() || !gfx_.pixels({file.begin(), file.end()}, c)) return say("Its picture could not be had, so it cannot be painted", true);
  auto all = gallery_.works(); auto at = std::find_if(all.begin(), all.end(), [&](const Gallery::Work& w) { return w.id == id; }); const bool fresh = at == all.end(); if (fresh && all.size() >= Gallery::MOST) return;
  const Gallery::Work w{id, l["name"].str(), l["author"].str(), key, std::clamp(l["hard"].i(), 0, 5)}; if (fresh) all.push_back(w); else { if (at->key != key) DeleteFileW(wallFile(at->key).c_str()); *at = w; }
  store_.write(wallFile(key), file); gallery_.make(key, std::move(c), w.hard); keepWall(std::move(all)); if (fresh) { say("\"" + w.name.substr(0, 30) + "\" now hangs at the right end of your gallery"); ui_.noise(Sound::Place); }
}
void Editor::fetchWall(const Value& l) {
  const std::string id = l["id"].str(); if (l["pic"].str().empty()) { wallShot_ = l; return; } // one without a picture is painted as its page shows it
  online_.ask("GET", "/levels/" + id + "/picture", "", [this, l](int status, const Value&, const std::string& file) { hangUp(l, status == 200 ? file : ""); }, true);
}
void Editor::wallButton(const Value& l, Rect r) {
  const std::string id = l["id"].str(); const bool up = onWall(id), full = !up && gallery_.works().size() >= Gallery::MOST;
  if (up) for (auto& w : gallery_.works()) if (w.id == id && wallSeen_ != id) { wallSeen_ = id; if (w.key != Gallery::keyOf(id, l["pic"].str(), std::clamp(l["hard"].i(), 0, 5)) || w.name != l["name"].str()) fetchWall(l); } // its maker or the votes for its difficulty changed it since
  if (ui_.button("wall", r, up ? "In your gallery" : "Add to gallery", up, up || (!full && !online_.busy()))) { if (up) { takeDown(id); say("Its painting is gone from your gallery"); ui_.noise(Sound::Back); } else { wallSeen_ = id; fetchWall(l); } }
  else if (ui_.hover(r)) ui_.tip(up ? "Its painting hangs at the right end of your gallery. Click to take it down" : full ? "Your gallery is full: " + std::to_string(Gallery::MOST) + " levels hang there. Take one down first" : "Hangs a painting of this level at the right end of your gallery. Jump into it to play");
}

/** While the game itself runs. */
void Editor::wallFrame(float dt) {
  remakeWall(); gallery_.frame(dt); const std::string id = gallery_.entered(); if (id.empty()) return;
  fromWall_ = id; if (!listed_.isObject()) fetchList(); /* what the server can do comes with the list */ fetchLevel(id, true);
}
/** The level under whose painting somebody stands: its page. False if there is none. */
bool Editor::wallPage() {
  const std::string id = gallery_.standing(); if (id.empty() || bridge::level() != Gallery::LEVEL) return false; std::string name; for (auto& w : gallery_.works()) if (w.id == id) name = w.name;
  connect(); online_.ask("GET", "/levels?q=" + Online::escape(name), "", [this, id](int status, const Value& v, const std::string&) { if (status != 200 || !open_ || page_ != Page::Browse) return; for (auto& l : v["levels"].items()) if (l["id"].str() == id) return openDetails(l); });
  return true;
}
/** After playing from the gallery: back to it, in front of that painting. */
void Editor::backToWall() { const std::string id = fromWall_; fromWall_.clear(); visiting_ = guest_ = false; home_ = Gallery::LEVEL; gallery_.comeBackTo(id); backToGame(); }
bool Editor::wallTags() const { return !open() && !gallery_.tags().empty() && bridge::level() == Gallery::LEVEL && (!stage_ || stage_->state() == Stage::Off) && bridge::activeViews() == 1 && !bridge::paused(); }
void Editor::drawWallTags() {
  const auto was = cam_; cam_ = bridge::camera(); cam_.turn = cam_.tilt = cam_.depth = 0;
  for (auto& t : gallery_.tags()) {
    const Vec2 p = screen(t.at, 0), q = screen({t.at.x + 5, t.at.y}, 0); const float room = std::fabs(q.x - p.x), size = std::clamp(room / 13, 10.f, 26.f) * (1 + .1f * outBack(t.near_)); if (p.x < -room || p.x > ui_.w() + room || p.y < -60 || p.y > 780) continue;
    // White with a dark rim, as the game writes over its own paintings.
    auto words = [&](std::string text, float y, float high, uint32_t colour, float alpha) {
      if (gfx_.textWidth(text, high * .78f) > room) { while (text.size() > 4 && gfx_.textWidth(text + "...", high * .78f) > room) text.pop_back(); text += "..."; }
      const float rim = std::max(1.5f, high * .09f); for (int k = 0; k < 8; k++) ui_.label(text, p.x + rim * std::cos(float(k) * .7854f), y + rim * std::sin(float(k) * .7854f) + rim * .5f, high, fade(0xff2a1c10, alpha), .5f); ui_.label(text, p.x, y, high, fade(colour, alpha), .5f);
    };
    words(t.name, p.y - size * (.5f + 1.6f * t.near_), size, WHITE, 1); if (t.near_ > .05f) { words("by " + t.by, p.y - size * 1.2f, size * .68f, 0xffffe9b0, t.near_); words(byPad_ ? "[Y] Level page" : "[P] Level page", p.y - size * .35f, size * .72f, WHITE, t.near_); }
  }
  cam_ = was;
}

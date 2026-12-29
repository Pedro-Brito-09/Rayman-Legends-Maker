// A new picture for a level that is online already: shows the level without the editor's panels, lets its maker choose the view, and sends only the picture.
#include "editor.h"
#include <algorithm>
#include <cmath>

/** From the page of a level: gets it first, as it is online. */
void Editor::retake(const std::string& id) {
  say("Getting the level..."); connect();
  online_.ask("GET", "/levels/" + id, "", [this, id](int status, const Value& v, const std::string& text) {
    if (status != 200) return say(v["error"].str(), true); Level l; std::string why; if (!l.load(text, why)) return say("Cannot open it: " + why, true);
    if (page_ != Page::Details || detail_["id"].str() != id || (stage_->state() != Stage::Editing && stage_->state() != Stage::Off)) return; // gone elsewhere meanwhile
    l.online = id; cancel(); level_ = kept_ = l; forget(); chosen_.clear(); file_.clear(); dirty_ = visiting_ = false; guest_ = true; // only looked at: the editor stays shut
    findStart(); aside(false); framing_ = Page::Details; page_ = Page::None; startEditing();
  });
}
/** From the editor, with the level as it is there. */
void Editor::retakeHere() { cancel(); chosen_.clear(); framing_ = Page::Level; page_ = Page::None; }
void Editor::endFraming() { if (framing_ == Page::None) return; page_ = framing_; framing_ = Page::None; ui_.noise(Sound::Back); }

void Editor::sendPicture(const std::string& photo) {
  const std::string id = level_.online; endFraming(); if (photo.empty()) return say("The picture could not be taken", true);
  flash_ = 1; ui_.noise(Sound::Place); say("Sending the picture..."); connect();
  online_.ask("POST", "/levels/" + id + "/picture", photo, [this, id, photo](int status, const Value& v, const std::string&) {
    if (needsAccount(status)) return; if (status != 200) return say("The old picture stays: " + v["error"].str(), true);
    if (const std::string pic = v["pic"].str(); !pic.empty()) photos_.put(id.substr(0, 40) + " " + pic, photo); // no need to fetch what we just sent
    if (detail_["id"].str() == id) detail_ = v;
    if (Value* all = listed_.find("levels") ? &listed_.at("levels") : nullptr) for (auto& l : all->items()) if (l["id"].str() == id) l.at("pic") = v["pic"];
    say("This is its picture now"); ui_.noise(Sound::Sent);
  }, true);
}

void Editor::framePicture() {
  const Input& in = ui_.in; const Rect bar{ui_.w() / 2 - 300, 606, 600, 92}; const bool over = bar.has(in.x, in.y);
  camera();
  if (!over && in.wheel) { zoomTo_ = std::clamp((zoomTo_ > 0 ? zoomTo_ : cam_.z) * std::pow(.87f, in.wheel), 4.f, 500.f); zoomAt_ = {in.x, in.y}; }
  if (!over && (in.pressed || in.rpressed || in.mpressed)) framePan_ = true; if (!in.down && !in.rdown && !in.mdown) framePan_ = false;
  if (framePan_) { const Vec2 a = world(frameAt_.x, frameAt_.y), b = world(in.x, in.y); cam_.x += a.x - b.x; cam_.y += a.y - b.y; glide_.reset(); } frameAt_ = {in.x, in.y};
  // What will be on it: the middle of the screen, 16 by 9.
  const float W = gfx_.width(), H = gfx_.height(), w = std::min(W, H * 16 / 9), h = std::min(H, W * 9 / 16), x = (W - w) / 2, y = (H - h) / 2, line = 3 * ui_.s, leg = 46 * ui_.s; const uint32_t dark = 0xb0081020;
  if (x > 1) { gfx_.fill({0, 0, x, H}, dark); gfx_.fill({W - x, 0, x, H}, dark); } if (y > 1) { gfx_.fill({0, 0, W, y}, dark); gfx_.fill({0, H - y, W, y}, dark); }
  for (int k = 0; k < 4; k++) { const float m = 10 * ui_.s, cx = k & 1 ? x + w - m : x + m, cy = k & 2 ? y + h - m : y + m; gfx_.fill({k & 1 ? cx - leg : cx, k & 2 ? cy - line : cy, leg, line}, WHITE); gfx_.fill({k & 1 ? cx - line : cx, k & 2 ? cy - leg : cy, line, leg}, WHITE); }
  bool take = in.key(VK_RETURN), stop = in.key(VK_ESCAPE);
  ui_.layer("frame", {0, 120}, 1, [&] {
    ui_.panel(bar); ui_.label("Drag or WASD: move the view   Wheel: zoom   Enter: take it   Esc: cancel", bar.x + bar.w / 2, bar.y + 22, 14, 0xff7a5030, .5f);
    if (ui_.button("take", {bar.x + bar.w / 2 - 170, bar.y + 40, 190, 36}, "Take picture", true, !online_.busy())) take = true;
    if (ui_.button("notake", {bar.x + bar.w / 2 + 40, bar.y + 40, 130, 36}, "Cancel")) stop = true; return true;
  });
  if (stop) return endFraming(); if (take && !online_.busy()) frameShot_ = true; // with the next frame, before anything of ours is drawn
}

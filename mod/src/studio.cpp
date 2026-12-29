// Takes the palette's pictures: puts one of everything into a level nobody keeps and visits each with the camera.
// Then the looks for a new level: a short stretch of each stands further down in the same level.
#include "editor.h"
#include "themes.h"
#include "recaps.h"
#include <algorithm>

namespace { constexpr uint32_t PAPER = Pictures::PAPER; constexpr float APART = 70; constexpr DWORD LOOK = 130; Vec2 stand(int k) { return {float(k % 6) * APART * 3, float(-18 - k / 6 * 2) * APART}; } }

void Editor::startPictures(IDirect3DDevice9* dev) {
  cancel(); remember(); if (dirty_) store_.autosave(level_);
  wantLooks_ = wantPictures_; shootObjects_ = wantLooks_ && (!pictures_.ready(gfx_) || pictures_.old(catalog_.tested())); if (stage_->state() == Stage::Off) { home_ = bridge::level(); level_ = kept_ = themed(LOOKS); dirty_ = false; }
  if (shootObjects_ && !pictures_.begin(dev)) return say("This needs more graphics memory", true);
  Level l; l.name = "Pictures"; l.mood.sky = PAPER; int n = 0; shots_.clear(); chosen_.clear();
  auto block = [](Item& i, Vec2 at, float w, float h) { i.closed = true; i.points = {{at + Vec2{-w, h}}, {at + Vec2{w, h}}, {at + Vec2{w, -h}}, {at + Vec2{-w, -h}}}; };
  Vec2 home{-APART * 2, APART * 2}; // everything stays within 2000 m of the middle, where the plain sky ends
  if (auto* e = catalog_.named("Enchanted forest")) { Item i = make(*e, {}); block(i, home + Vec2{0, -4}, 8, 2); l.add(i); } if (auto* e = catalog_.named("Start")) l.add(make(*e, home));
  if (shootObjects_) for (auto& e : catalog_.entries()) if (e.tested() && n < Pictures::ACROSS * Pictures::DOWN) {
    Vec2 at{float(n % 32 - 16) * APART, float(n / 32) * -APART}; n++; Item i = make(e, at); if (i.ground) block(i, at, 4, 2.6f); shots_.push_back({l.add(i).id, e.ref});
  }
  const Entry *start = catalog_.named("Start"), *door = catalog_.named("Exit door");
  if (wantLooks_) for (int k = 0; k < LOOKS; k++) for (Item i : themed(k).items) if ((!start || i.ref != start->ref) && (!door || i.ref != door->ref)) { Vec2 to = stand(k); i.pos = i.pos + to; for (auto& p : i.points) p.at = p.at + to; l.add(i); }
  CreateDirectoryW((folder_ + L"\\LevelEditor\\looks").c_str(), nullptr); look_n_ = wantLooks_ ? 0 : LOOKS; recap_n_ = wantLooks_ ? int(std::size(RECAPS)) : 0; backdrop_ = false; lookSince_ = 0; rooted_.clear(); shotsOnce_ = shots_.size(); solid_ = false; turnTo_ = tiltTo_ = 0; camWas_ = cam_; studio_ = std::move(l); shot_n_ = 0; shotStep_ = 0; shooting_ = stage_->edit(studio_); if (!shooting_) { pictures_.drop(); say("Cannot take pictures: " + stage_->error(), true); }
}
void Editor::stopPictures(bool keep) {
  shooting_ = false; cam_ = camWas_; bool ok = keep && (!shootObjects_ || pictures_.finish(catalog_.tested())); looksThere_ = recapsThere_ = -1; pictures_.drop(); studio_ = Level(); shots_.clear(); startEditing();
  if (keep) say(ok ? "The pictures are ready" : "The pictures could not be kept", !ok);
}
/** First looks from a distance, then from further away if nothing shows, and takes the picture once what shows fills the view. */
void Editor::shootNext(IDirect3DDevice9* dev) {
  if (stage_->state() != Stage::Editing) return;
  DWORD now = GetTickCount(); if (shot_n_ >= shots_.size()) return look_n_ < LOOKS ? shootLook(dev) : recap_n_ < int(std::size(RECAPS)) ? shootRecap(dev) : stopPictures(true);
  constexpr DWORD APPEAR = 2500; // some rise from the ground or light up first, and only once they are in view
  auto& [id, ref] = shots_[shot_n_];
  if (id < 0) { // a second try: whatever walks or falls is long gone, so a new one comes just in time
    Item fresh = *studio_.find(-id); std::erase_if(studio_.items, [&](auto& k) { return k.id == -id; }); id = studio_.add(fresh).id; cameAt_ = shotAt_ = now; cam_ = {fresh.pos.x, fresh.pos.y, 12}; return;
  }
  const bool again = shot_n_ >= shotsOnce_; if (again && shotStep_ == 0 && now - cameAt_ < 250) return;
  const Item* i = studio_.find(id);
  auto aim = [&](Vec2 c, float half) { cam_ = {c.x, c.y, half / bridge::viewSlope()}; shotAt_ = now; shotFrames_ = 0; };
  auto next = [&] { shot_n_++; shotStep_ = 0; };
  if (shotStep_ == 0) {
    Vec2 mid, size, c = i->centre(); float half = 5; if (stage_->box(*i, mid, size) && size.x > 0 && size.x * 2 < APART && size.y * 2 < APART) { c = i->pos + stage_->drift(*i) + mid; half = std::clamp(std::max(size.x, size.y) * 1.4f, 2.f, 24.f); }
    shotStep_ = 1; return aim(c, half);
  }
  if (++shotFrames_ <= 5 || now - shotAt_ < LOOK) return;
  if (shotStep_ == 3) {
#ifdef EDITOR_TEST
    Vec2 c = i->centre(); logf("LOOK\t%s\t%.3f\t%.3f\t%.3f\t%.3f", ref.c_str(), cam_.z * bridge::viewSlope(), cam_.x - c.x, cam_.y - c.y, i->ground ? 0 : i->scale.x);
#endif
    pictures_.take(ref); return next();
  }
  Rect p; float half = cam_.z * bridge::viewSlope();
  if (!pictures_.look(PAPER, p)) { if (again && now - cameAt_ < APPEAR) return; if (shotStep_ == 2) {
      const Entry* e = catalog_.find(ref); const bool never = e->group == "Logic" || e->group == "Basics" || e->group == "Light and fog" || e->name.rfind("Invisible", 0) == 0 || e->name.rfind("Light on", 0) == 0;
      if (shot_n_ < shotsOnce_ && !never) shots_.push_back({-id, std::string(ref)}); else logf("nothing to see: %s", e->name.c_str()); // its art may still be on the way, so once more at the end
      return next();
    } shotStep_ = 2; return aim(i->centre() + Vec2{0, -4}, 26); }
  shotStep_ = 3; aim({cam_.x + (p.x + p.w / 2 - .5f) * 2 * half, cam_.y - (p.y + p.h / 2 - .5f) * 2 * half}, std::max(.4f, half * std::max(p.w, p.h) * 1.08f));
}
void Editor::shootLook(IDirect3DDevice9* dev) {
  constexpr float HALF = 10.6f; const Theme& t = THEMES[look_n_]; DWORD now = GetTickCount(); Vec2 at = stand(look_n_);
  if (!lookSince_) { lookSince_ = shotAt_ = now; shotFrames_ = 0; studio_.mood.sky = t.sky; studio_.mood.light = t.light; cam_ = {at.x, at.y + 1.75f, HALF / bridge::viewSlope()}; return; }
  auto next = [&] { look_n_++; lookSince_ = 0; };
  if (!stage_->settled(studio_.mood)) { shotAt_ = now; shotFrames_ = 0; if (now - lookSince_ > 8000) { logf("! no picture of the look %s", t.name); next(); } return; }
  for (auto& i : studio_.items) if (!rooted_.count(i.id) && std::fabs(i.pos.x - at.x) < 60 && std::fabs(i.pos.y - at.y) < 20 && stands(i)) if (Foot did = foot(i, at.y); did != Foot::Unknown) { if (did == Foot::Down) rooted_.insert(i.id); shotAt_ = now; shotFrames_ = 0; }
  if (++shotFrames_ <= 10 || now - shotAt_ < 700) return; // things need a moment to appear and take their pose
  std::string file = takePhoto(dev); if (!file.empty() && store_.write(lookFile(look_n_), file)) photos_.put("look/" + std::string(t.name), file); next();
}
/** Puts one backdrop after the other into the empty level and looks at it as the score screen does. */
void Editor::shootRecap(IDirect3DDevice9* dev) {
  constexpr Vec2 BASE{0, -600}; const Recap& k = RECAPS[recap_n_]; const DWORD now = GetTickCount();
  const Vec2 here = BASE + Vec2{float(recap_n_ % 2) * 300, 0}; auto next = [&] { backdrop_ = false; if (++recap_n_ == int(std::size(RECAPS))) stage_->backdrop("", {}); }; // by turns in two places, as the last one takes a moment to go
  if (!backdrop_) { if (!stage_->backdrop("world/scorerecap/level/" + std::string(k.scene) + ".isc", here + Vec2{k.x, k.y})) { logf("! no picture of %s: %s", k.scene, stage_->error().c_str()); return next(); } backdrop_ = true; studio_.mood.sky = 0xff000000; cam_ = {here.x + RECAP_EYE[0], here.y + RECAP_EYE[1], RECAP_EYE[2]}; shotAt_ = now; shotFrames_ = 0; return; }
  if (++shotFrames_ <= 20 || now - shotAt_ < 1600) return; // its pictures still have to be read
  std::string file = takePhoto(dev); if (!file.empty() && store_.write(recapFile(recap_n_), file)) photos_.put("recap/" + std::string(k.id), file);
  next();
}
std::wstring Editor::recapFile(int n) const { std::string s = RECAPS[n].id; return folder_ + L"\\LevelEditor\\looks\\recap_" + std::wstring(s.begin(), s.end()) + L".jpg"; }
const Texture* Editor::recapPicture(int n) {
  std::string key = "recap/" + std::string(RECAPS[n].id);
  return photos_.get(gfx_, key, [&] { std::string file; store_.read(recapFile(n), file); photos_.came(key, file); });
}
bool Editor::recapsMissing() {
  if (recapsThere_ < 0) { recapsThere_ = 1; for (int k = 0; k < int(std::size(RECAPS)); k++) if (GetFileAttributesW(recapFile(k).c_str()) == INVALID_FILE_ATTRIBUTES) recapsThere_ = 0; }
  return !recapsThere_;
}
std::wstring Editor::lookFile(int n) const { std::string s = THEMES[n].name; return folder_ + L"\\LevelEditor\\looks\\" + std::wstring(s.begin(), s.end()) + L".jpg"; }
const Texture* Editor::lookPicture(int n) {
  if (n >= LOOKS) return nullptr; std::string key = "look/" + std::string(THEMES[n].name);
  return photos_.get(gfx_, key, [&] { std::string file; store_.read(lookFile(n), file); photos_.came(key, file); });
}
bool Editor::picturesMissing() {
  if (looksThere_ < 0) { looksThere_ = 1; for (int k = 0; k < LOOKS; k++) if (GetFileAttributesW(lookFile(k).c_str()) == INVALID_FILE_ATTRIBUTES) looksThere_ = 0; }
  return !looksThere_ || !pictures_.ready(gfx_) || pictures_.old(catalog_.tested());
}

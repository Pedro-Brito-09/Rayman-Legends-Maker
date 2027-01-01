// Asset packs in the editor: the marketplace, and asking for what a level needs.
#include "editor.h"
#include <shellapi.h>
#include <algorithm>
#include "bridge.h"
#include "sign.h"
#include "picture.h"
#include "tune.h"

namespace {
constexpr uint32_t BROWN = 0xff7a5030; constexpr const char* UPLOAD = "https://github.com/Pedro-Brito-09/Rayman-Legends-Maker/issues/new?template=assets.yml";
std::string mb(double n) { char b[32]; snprintf(b, 32, n < 1e6 ? "%.0f KB" : "%.1f MB", n < 1e6 ? std::max(1., n / 1e3) : n / 1e6); return b; }
std::string lower(std::string s) { for (char& c : s) c = char(tolower(uint8_t(c))); return s; }
const char* kindOf(char k) { return k == 'G' ? "Ground" : k == 'L' ? "Line" : k == 'S' ? "Scenery" : k == 'M' ? "Music" : k == 'N' ? "Sound" : "Object"; }
std::string sceneOf(const std::string& ref) { return ref.substr(0, ref.find('#')); }
}

/** The scenes of packs that this level takes things from and this PC does not have. */
std::vector<std::string> Editor::missing(const Level& l) {
  std::vector<std::string> out; std::set<std::string> seen; for (auto& i : l.items) if (seen.insert(i.ref).second && !catalog_.find(i.ref)) { const std::string s = sceneOf(i.ref); if (s.size() == i.ref.size() || !pack::goodFile(s) || (catalog_.has(s) && !catalog_.pack(s)) || catalog_.knows(i.ref)) continue; if (std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s); } for (auto& t : Cook::tones(l)) if (!catalog_.tone(t)) out.push_back(pack::soundFile(t)); return out;
}
void Editor::askPacks(const std::vector<std::string>& scenes, std::function<void()> go, bool optional) {
  needs_ = scenes; needGo_ = go; needOptional_ = optional; needShut_ = !open_; getting_.clear(); if (page_ != Page::Needs) needFrom_ = page_ == Page::None ? Page::Browse : page_; open_ = true; page_ = Page::Needs; messageTime_ = 0; market_.look(5'000);
}
/** What of a level may not be shared, or nothing. */
std::string Editor::ownAssets() {
  for (auto& t : Cook::tones(level_)) if (const Pack* p = catalog_.tone(t); p && p->own) return "\"" + p->name + "\" is only on this PC. Put it into the marketplace first, or take it out of the level";
  for (auto& i : level_.items) if (!catalog_.find(i.ref) || !catalog_.find(i.ref)->pack.empty()) if (const Pack* p = catalog_.pack(sceneOf(i.ref)); p && p->own) return "\"" + p->name + "\" is only on this PC. Put it into the marketplace first, or take it out of the level"; return missing(level_).empty() ? "" : "Some of its assets are not on this PC. Get them first, or delete those objects";
}
/** Once a frame: lets the game know the archive, and puts a new one in place. */
void Editor::mindPacks() {
  if (!stage_) return; if (!packsOpen_) { std::vector<std::string> outlines; for (auto& p : catalog_.packs()) outlines.push_back(pack::outlines(p.id)); packsOpen_ = bridge::openPacks(outlines); }
  auto& s = market_.state(); std::vector<std::pair<std::string, std::string>> pictures; bool made = false, idle = false; std::string failed; std::vector<std::string> doing; PackReport r; { std::lock_guard<std::mutex> hold(s.lock); pictures.swap(s.pictures); made = s.made; idle = !s.working && !s.made; failed.swap(s.failed); doing = s.doing; r = s.report; }
  for (auto& [url, file] : pictures) photos_.came(url, file); if (!failed.empty()) { getting_.clear(); say(failed, true); messageTime_ = 7; return; }
  if (made && packsOpen_ && (stage_->state() == Stage::Off || stage_->state() == Stage::Editing)) {
    const auto lacked = missing(level_); catalog_.closePacks(); const std::string bad = pack::swap(folder_); catalog_.openPacks(folder_); brush_ = nullptr; packsOpen_ = false; { std::lock_guard<std::mutex> hold(s.lock); s.made = false; } if (!bad.empty()) { getting_.clear(); return say(bad, true); }
    const Pack* p = nullptr; for (auto& q : catalog_.packs()) if (!doing.empty() && q.id == doing[0]) p = &q; if (!p) say("Taken out"); else { say((doing.size() == 1 ? "\"" + p->name + "\" is ready. It is" : std::to_string(doing.size()) + " assets are ready. They are") + (p->loud() && doing.size() == 1 ? p->things[0].kind == 'M' ? " in the list of music, and where sounds are chosen" : " where sounds are chosen: in triggers, sound zones and movements" : " in the palette, under Modded") + (r.replaced ? ". " + std::to_string(r.replaced) + " files of the game were left out" : "")); messageTime_ = 6; }
    if (stage_->state() == Stage::Editing && page_ != Page::Needs && (lacked != missing(level_) || !p)) again_ = true; return; // show what is there now
  }
  if (!packsOpen_ || !idle) return; if (again_) { again_ = false; if (stage_->state() == Stage::Editing) { const Page was = page_; startEditing(); page_ = was; } }
  if (!getting_.empty()) { const auto all = std::move(getting_); getting_.clear(); needBusy_ = page_ == Page::Needs; market_.get(all); } // what was asked for meanwhile comes in one go
  else if (needBusy_) { needBusy_ = false; if (page_ != Page::Needs || !needGo_) return; std::vector<std::string> still; for (auto& n : needs_) if (!catalog_.pack(n)) still.push_back(n); if (!still.empty()) return; auto go = std::move(needGo_); needGo_ = nullptr; page_ = needFrom_; if (needShut_) open_ = false; go(); }
}
bool Editor::hasOffer(const Offer& o) const { return std::any_of(catalog_.packs().begin(), catalog_.packs().end(), [&](auto& p) { return p.id == o.id && p.sha256 == o.sha256; }); }
/** The bar and the words while something is on its way. False if nothing is. */
bool Editor::packProgress(float x, float y, float w) {
  float part; { auto& s = market_.state(); std::lock_guard<std::mutex> hold(s.lock); if (!s.working && !s.made && getting_.empty()) return false; part = s.part; } const float k = ui_.s;
  gfx_.fill({x * k, y * k, w * k, 14 * k}, 0x407a5030); gfx_.fill({x * k, y * k, w * part * k, 14 * k}, 0xffffc93c); ui_.label(part > 0 && part < 1 ? "Downloading, " + std::to_string(int(part * 100)) + "%" : "Putting it in place", x + w / 2, y + 28, 14, INK, .5f); return true;
}
void Editor::packPicture(const std::string& url, Rect r, Rect inside, char kind) {
  const float s = ui_.s, y0 = std::max(r.y, inside.y), y1 = std::min(r.y + r.h, inside.y + inside.h); if (y1 <= y0) return; Rect cut{r.x * s, y0 * s, r.w * s, (y1 - y0) * s}, all{inside.x * s, inside.y * s, inside.w * s, inside.h * s}, whole{r.x * s, r.y * s, r.w * s, r.h * s};
  gfx_.clip(&cut); gfx_.fill(whole, 0xff5d8fa8); if (!url.empty()) { if (const Texture* t = photos_.get(gfx_, url, [&] { market_.picture(url); })) gfx_.image(*t, whole, {0, 0, t->w, t->h}); } else if (kind != 'M' && kind != 'N') mark(Mark::Objects, {r.x + r.w / 2 - 15, r.y + r.h / 2 - 15, 30, 30}); else sign(gfx_, kind == 'M' ? "Music" : "Sound", {(r.x + r.w / 2) * s, (r.y + r.h / 2) * s}, 18 * s); gfx_.clip(inside.h < 700 ? &all : nullptr);
}
void Editor::openAssets() { page_ = Page::Assets; ui_.replay("assets"); market_.look(60'000); mine_ = market_.mine(); }
void Editor::assetsPage(Rect r) {
  if (menuTabs(r, MenuTab::Assets)) return; const float x = r.x + 40, w = r.w - 80, m = r.x + r.w / 2, bottom = r.y + r.h - 66, top = r.y + (assetTab_ == 2 ? 116 : 150); auto& packs = catalog_.packs();
  static const char* TABS[] = {"Marketplace", "Installed", "On this PC"}; float at = x; for (int k = 0; k < 3; k++) { std::string t = TABS[k]; if (k == 1 && !packs.empty()) t += " (" + std::to_string(packs.size()) + ")"; if (ui_.button("atab" + std::to_string(k), {at, r.y + 74, 118, 30}, t, assetTab_ == k)) { assetTab_ = k; ui_.replay("assets"); ui_.scrollTo("assets", 0); if (k == 2) mine_ = market_.mine(); } at += 124; }
  static constexpr std::pair<const char*, const char*> KINDS[] = {{"All", ""}, {"Objects", "O"}, {"Ground", "G"}, {"Scenery", "SL"}, {"Music", "M"}, {"Sounds", "N"}}; const std::string only = KINDS[assetKind_].second; auto fits = [&](char k) { return only.empty() || only.find(k) != std::string::npos; };
  if (assetTab_ != 2) { float kx = x; for (int k = 0; k < int(std::size(KINDS)); k++) { if (ui_.button("akind" + std::to_string(k), {kx, r.y + 112, 92, 26}, KINDS[k].first, assetKind_ == k) && assetKind_ != k) { assetKind_ = k; ui_.replay("assets"); ui_.scrollTo("assets", 0); } kx += 98; } }
  bool busy; std::string bad; std::vector<std::string> doing; std::vector<Offer> offers; bool looking, known; { auto& s = market_.state(); std::lock_guard<std::mutex> hold(s.lock); busy = s.working || s.made || !getting_.empty(); bad = s.bad; offers = s.offers; looking = s.looking; known = s.known; doing = s.doing; } if (stage_->state() != Stage::Off && stage_->state() != Stage::Editing) busy = true;
  if (assetTab_ == 0) ui_.textField("afind", {at, r.y + 75, r.x + r.w - 40 - at, 28}, assetFind_, "Search"); else if (assetTab_ == 2) { if (ui_.button("afolder", {at, r.y + 74, 120, 30}, "Open folder", true)) { const std::wstring f = market_.folder(); CreateDirectoryW((folder_ + L"\\LevelEditor").c_str(), nullptr); CreateDirectoryW(f.c_str(), nullptr); ShellExecuteW(nullptr, L"open", f.c_str(), nullptr, nullptr, SW_SHOWNORMAL); } if (ui_.button("aagain", {at + 126, r.y + 74, 110, 30}, "Look again")) mine_ = market_.mine(); }
  auto row = [&](float t, const std::string& key, const std::string& name, const std::string& under, const std::string& last, const std::string& picture, char kind, auto buttons) { if (t < top - 70 || t > bottom) return; auto moved = ui_.row("assets", t); const float lit = ui_.glow("as" + key, ui_.hover({x, t, w - 14, 62})); gfx_.fill({x * ui_.s, t * ui_.s, (w - 14) * ui_.s, 62 * ui_.s}, fade(0xff406fb4, .1f + .18f * lit)); packPicture(picture, {x + 3, t + 4, 96, 54}, {x, top, w, bottom - top}, kind); ui_.labelFit(name, x + 110, t + 15, w - 340, 17, INK); ui_.labelFit(under, x + 110, t + 34, w - 340, 13, BROWN); ui_.labelFit(last, x + 110, t + 51, w - 340, 12, BROWN); buttons(t); };
  auto coming = [&](const std::string& id) { return busy && std::find(doing.begin(), doing.end(), id) != doing.end(); }; auto asked = [&](const std::string& id) { return std::any_of(getting_.begin(), getting_.end(), [&](auto& o) { return o.id == id; }); }; auto wait = [&](float y) { ui_.label("Waiting...", x + w - 74, y + 31, 14, BROWN, .5f); }; std::string note;
  if (assetTab_ == 0) {
    std::vector<const Offer*> show; const std::string want = lower(assetFind_); for (auto& o : offers) { std::string all = o.name + " " + o.author + " " + o.about; if (fits(o.kind) && (want.empty() || lower(all).find(want) != std::string::npos)) show.push_back(&o); }
    if (show.empty()) note = looking || (!known && bad.empty()) ? "Looking for assets..." : !bad.empty() ? bad : offers.empty() ? "No assets here yet. Share the first ones!" : assetFind_.empty() ? "No assets of this type yet" : "Nothing found";
    else ui_.scroll("assets", {x, top, w, bottom - top}, [&](float t) { const float t0 = t; for (auto* o : show) { row(t, o->id, o->name, std::string(kindOf(o->kind)) + " by " + o->author + ", " + mb(o->size), o->about, o->picture, o->kind, [&](float y) { if (o->about.size() > 70 && ui_.hover({x + 104, y, w - 340, 62})) ui_.tip(o->about);
      const bool here = std::any_of(packs.begin(), packs.end(), [&](auto& p) { return p.id == o->id; }), same = hasOffer(*o); if (coming(o->id)) { packProgress(x + w - 200, y + 14, 170); return; } if (asked(o->id)) return wait(y); if (same) ui_.label("Installed", x + w - 74, y + 31, 15, 0xff287a30, .5f); else if (ui_.button("aget" + o->id, {x + w - 124, y + 15, 100, 32}, here ? "Update" : "Get", true)) getting_.push_back(*o); }); t += 68; } return t - t0; });
  } else if (assetTab_ == 1) {
    if (packs.empty()) note = "No assets installed yet"; else if (std::none_of(packs.begin(), packs.end(), [&](auto& p) { return fits(p.things.empty() ? 'O' : p.things[0].kind); })) note = "No assets of this type installed"; else ui_.scroll("assets", {x, top, w, bottom - top}, [&](float t) { const float t0 = t; for (auto& p : packs) { if (!fits(p.things.empty() ? 'O' : p.things[0].kind)) continue; std::string picture; const Offer* newer = nullptr; for (auto& o : offers) if (o.id == p.id) { picture = o.picture; if (o.sha256 != p.sha256) newer = &o; } row(t, p.id, p.name, kindOf(p.things.empty() ? 'O' : p.things[0].kind) + (p.own ? std::string(" from this PC") : " by " + p.author) + ", " + mb(p.bytes), p.about, picture, p.things.empty() ? 'O' : p.things[0].kind, [&](float y) {
      if (asked(p.id)) return wait(y); if (coming(p.id)) { packProgress(x + w - 200, y + 14, 170); return; } if (newer && ui_.button("aup" + p.id, {x + w - 230, y + 15, 100, 32}, "Update", true)) getting_.push_back(*newer); if (ui_.button("adrop" + p.id, {x + w - 124, y + 15, 100, 32}, "Remove", false, !busy)) dropAsk_ = p.id; if (ui_.hover({x + w - 124, y + 15, 100, 32})) ui_.tip("Levels that use it will ask for it again"); }); t += 68; } return t - t0; });
    if (!dropAsk_.empty()) { market_.drop(dropAsk_); dropAsk_.clear(); }
  } else {
    if (mine_.empty()) note = "Put a .png, .mp3 or .wav, or the .ipk of an asset you made, into the folder. Then press Look again"; else ui_.scroll("assets", {x, top, w, bottom - top}, [&](float t) { const float t0 = t; for (auto& f : mine_) { const std::string id = Market::ownId(f); std::string name; for (wchar_t c : f.substr(0, f.rfind(L'.'))) name += c < 127 && c > 31 ? char(c) : '?'; name = name.substr(0, 40); const bool here = std::any_of(packs.begin(), packs.end(), [&](auto& p) { return p.id == id; });
      row(t, id, name, here ? "Installed" : "Not installed", "Only you see it. To use it in shared levels, put it into the marketplace", "", tune::audio(f) ? 'M' : picture::image(f) ? 'S' : 'O', [&](float y) { if (coming(id)) { packProgress(x + w - 200, y + 14, 170); return; } if (ui_.button("aown" + id, {x + w - 124, y + 15, 100, 32}, here ? "Add again" : "Add", true, !busy)) market_.add(market_.folder() + L"\\" + f, id, name); }); t += 68; } return t - t0; });
  }
  if (!note.empty()) ui_.note(note, m, r.y + 300, 17, INK); const float b = r.y + r.h - 54;
  if (menuClose(r)) return; const Rect up{r.x + r.w - 220, b, 180, 28}; if (ui_.button("aupload", up, "Share an asset")) openWeb(UPLOAD); if (ui_.hover(up)) ui_.tip("Opens GitHub in your browser. You put your files into a form there, and they are looked at before others can get them");
}
void Editor::needsPage(Rect r) {
  const float x = r.x + 90, w = r.w - 180, m = r.x + r.w / 2; ui_.label("This level uses modded assets", m, r.y + 46, 24, INK, .5f); std::vector<Offer> want; std::string bad; bool looking, known, busy; int lost = 0;
  { auto& s = market_.state(); std::lock_guard<std::mutex> hold(s.lock); looking = s.looking; known = s.known; bad = s.bad; busy = s.working || s.made || needBusy_ || !getting_.empty(); for (auto& n : needs_) { const Offer* o = nullptr; for (auto& q : s.offers) if (q.scene == n) { o = &q; break; } if (!o) lost++; else if (std::none_of(want.begin(), want.end(), [&](auto& q) { return q.id == o->id; })) want.push_back(*o); } }
  auto leave = [&] { needGo_ = nullptr; getting_.clear(); needBusy_ = false; page_ = needFrom_; if (needShut_) open_ = false; }; const float b = r.y + r.h - 70; auto other = [&](float bx) { if (needOptional_ && ui_.button("nanyway", {bx, b, 190, 38}, "Open without them", false, !busy)) { auto go = std::move(needGo_); needGo_ = nullptr; go(); return true; } return false; };
  if (looking || (!known && bad.empty())) ui_.label("Looking them up...", m, r.y + 280, 18, INK, .5f);
  else if (!bad.empty() || lost) { ui_.note(!bad.empty() ? bad : lost == int(needs_.size()) && want.empty() ? "They are not in the marketplace, so it cannot be played here" : "Some of them are no longer in the marketplace, so it cannot be played here", m, r.y + 270, 17, INK); if (needOptional_ ? other(m - 200) : false) return; if (ui_.button("nback", {needOptional_ ? m + 10 : m - 80, b, 160, 38}, "Back")) leave(); return; }
  else {
    double size = 0; for (auto& o : want) size += o.size; ui_.label(want.size() == 1 ? "To play it, you need this asset:" : "To play it, you need these " + std::to_string(want.size()) + " assets:", m, r.y + 86, 16, INK, .5f); float y = r.y + 112; const Rect box{x, y, w, 330};
    ui_.scroll("needs", box, [&](float t) { const float t0 = t; for (auto& o : want) { gfx_.fill({x * ui_.s, t * ui_.s, (w - 14) * ui_.s, 74 * ui_.s}, 0x20406fb4); packPicture(o.picture, {x + 4, t + 5, 114, 64}, box, o.kind); ui_.labelFit(o.name, x + 130, t + 17, w - 160, 18, INK); ui_.labelFit(std::string(kindOf(o.kind)) + " by " + o.author + ", " + mb(o.size), x + 130, t + 38, w - 160, 14, BROWN); ui_.labelFit(o.about, x + 130, t + 58, w - 160, 13, BROWN); t += 80; } return t - t0; });
    ui_.label("Other players made them, and they were looked at before they came in.", m, b - 72, 14, BROWN, .5f); if (packProgress(m - 150, b - 48, 300)) { if (ui_.button("nstop", {m - 80, b, 160, 38}, "Cancel")) leave(); return; }
    const float left = needOptional_ ? m - 310 : m - 215; if (ui_.button("nget", {left, b, 230, 38}, "Download (" + mb(size) + ")", true, !busy)) { getting_ = want; needBusy_ = true; } if (needOptional_ && other(left + 240)) return; if (ui_.button("nno", {left + (needOptional_ ? 440 : 240), b, needOptional_ ? 180.f : 190.f, 38}, "Not now")) return leave(); return;
  }
  if (ui_.button("nno", {m - 80, b, 160, 38}, "Not now")) leave();
}

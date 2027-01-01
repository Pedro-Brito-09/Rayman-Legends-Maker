// The rows of the properties panel that turn an object into another of its kind: triggers, relays, camera zones, music and sounds.
#include <cmath>
#include "cook.h"
#include "editor.h"
#include "kinds.h"
#include "songs.h"

namespace {
constexpr uint32_t SOFT = 0xff7a5030, WARN = 0xffa02818;
constexpr const char *MODE = "5e302a40/mode", *CAMERA = "6c8dd66e/CM/";
bool ends(const std::string& s, const char* e) { return s.ends_with(e); }
}

/** Turns `i` into the kind whose template ends with `file`. Its place, size, links and every setting the new kind has too stay. */
void Editor::turnInto(Item& i, const char* file) {
  const Entry* to = catalog_.kind(file); const Value* is = to && to->ref != i.ref ? catalog_.example(to->ref) : nullptr; if (!is) return;
  if (to->zone()) for (const char* k : {"lookAtOffset/0", "lookAtOffset/1", "lookAtOffset/2", "blendingZoneStart", "modifierPriority"}) if (std::string p = CAMERA + std::string(k); !placeOf(i, p).empty()) { float v = valueOf(i, p); i.set(p, v); if (std::string(k).rfind("lookAt", 0) == 0) i.set(CAMERA + std::string("lookAtOffsetMax/") + p.back(), v); } // the examples come from levels of their own
  if (const Entry* was = catalog_.find(i.ref); was && was->defeat() != to->defeat()) { i.scale = to->defeat() ? Vec2{std::max(10.f, std::fabs(i.scale.x) * 2), std::max(8.f, std::fabs(i.scale.y) * 2)} : i.scale * .5f; i.angle = 0; } // one counts in metres, the other from its middle
  i.ref = to->ref; std::erase_if(i.settings, [&](auto& s) { return s.first != Cook::SONG && !(s.first == Cook::DELAY && Cook::delays(*to)) && !Cook::peek(*is, s.first); });
}

/** One of a long list, under a button that opens it. Returns the row that was clicked, or -1; rows without a number are headings. */
int Editor::pickRow(const char* id, float x, float& y, float w, const std::vector<std::pair<int, const char*>>& rows, int now, const char* tip, const std::function<void(int)>& play, int first) { const auto heard = [&](int n) { return play && n >= first && n < 9998; };
  int hit = -1; const char* name = ""; for (auto& [n, t] : rows) if (n == now && n >= 0) name = t;
  bool open = opened_ == id; const float wide = heard(now) ? w - 32 : w; if (wide < w) { const Rect b{x + w - 28, y, 28, 28}; if (ui_.iconButton(std::string(id) + ">", b, Icon::Play)) play(now); if (ui_.hover(b)) ui_.tip("Plays it"); } if (ui_.button(id, {x, y, wide, 28}, name, open)) opened_ = open ? "" : id; if (ui_.hover({x, y, wide, 28})) ui_.tip(tip); y += 34;
  y += ui_.fold(id, open, y, [&](float y) { float y0 = y;
    for (auto& [n, t] : rows) {
      if (n < 0) { ui_.label(t, x + 8, y + 14, 13, SOFT); y += 26; continue; }
      Rect q{x + 8, y, w - 16, 24}; y += 25; if (q.y > 700 || q.y < 60) continue; bool over = ui_.hover(q);
      if (n == now || over) gfx_.fill({q.x * ui_.s, q.y * ui_.s, q.w * ui_.s, q.h * ui_.s}, n == now ? 0x90ffc93c : 0x50406fb4); ui_.labelFit(t, q.x + 8, q.y + 12, heard(n) ? q.w - 36 : q.w - 12, 14, INK); if (heard(n)) { const Rect b{q.x + q.w - 24, q.y, 24, 24}; if (ui_.iconButton(std::string(id) + ">" + std::to_string(n), b, Icon::Play)) play(n); if (ui_.hover(b)) { ui_.tip("Plays it without choosing it"); continue; } } if (over && ui_.in.pressed) { hit = n; if (heard(n)) play(n); }
    }
    return y + 8 - y0; });
  return hit;
}

/** The sounds of assets that are installed: of songs only those that are long enough. */
std::vector<const Pack*> Editor::tones(bool songs) const { std::vector<const Pack*> all; for (auto& p : catalog_.packs()) if (p.loud() && (!songs || p.things[0].kind == 'M')) all.push_back(&p); std::sort(all.begin(), all.end(), [](auto* a, auto* b) { return a->name < b->name; }); return all; }
/** One of them, or none. `now` is as levels name it. True if another was clicked. */
bool Editor::pickTone(const char* id, float x, float& y, float w, std::string& now, const char* none, const char* tip) {
  const auto all = tones(false); std::vector<std::pair<int, const char*>> rows{{0, none}}; int is = 0; for (size_t k = 0; k < all.size(); k++) { rows.push_back({int(k) + 1, all[k]->name.c_str()}); if (now == "@" + all[k]->id) is = int(k) + 1; } if (!now.empty() && !is) { is = 9998; rows.push_back({is, "Not installed"}); } rows.push_back({9999, "Get more sounds..."});
  const int k = pickRow(id, x, y, w, rows, is, tip, [&](int n) { if (size_t(n) <= all.size()) previewTone("@" + all[size_t(n) - 1]->id, all[size_t(n) - 1]->name); }); if (k == 9999) { openAssets(); return false; } if (k < 0 || k == is || k == 9998) return false; now = k ? "@" + all[size_t(k) - 1]->id : ""; return true;
}
/** The songs of the game, under a button that opens them and then by world. `song` is the id of one, or empty. True if another was clicked. */
bool Editor::pickSong(const char* id, float x, float& y, float w, std::string& song, const char* none, const char* tip) {
  const auto own = tones(true); const int stock = int(std::size(SONGS)); int now = 0; for (int k = 0; k < stock; k++) if (song == SONGS[k].id) now = k + 1; for (size_t k = 0; k < own.size(); k++) if (song == "@" + own[k]->id) now = stock + 1 + int(k); if (!now && !song.empty()) none = *song.c_str() == '@' ? "Not installed" : none;
  auto play = [&](int n) { if (n > 0 && n <= stock) previewTone(std::string("song:") + SONGS[n - 1].id, SONGS[n - 1].name); else if (n > stock) previewTone("@" + own[size_t(n - stock - 1)]->id, own[size_t(n - stock - 1)]->name); }; const float wide = now ? w - 32 : w; if (now) { const Rect b{x + w - 28, y, 28, 28}; if (ui_.iconButton(std::string(id) + ">", b, Icon::Play)) play(now); if (ui_.hover(b)) ui_.tip("Plays a part of it"); }
  int hit = -1; const bool open = opened_ == id; const Song* is = now > 0 && now <= int(std::size(SONGS)) ? &SONGS[now - 1] : nullptr;
  if (ui_.button(id, {x, y, wide, 28}, is ? is->name : now ? own[size_t(now - stock - 1)]->name.c_str() : none, open)) { opened_ = open ? "" : id; if (!open) songGroup_ = is ? is->group : now ? "Modded" : ""; } if (ui_.hover({x, y, wide, 28})) ui_.tip(tip); y += 34;
  y += ui_.fold(id, open, y, [&](float y) { float y0 = y;
    auto row = [&](const char* name, int n, float in) {
      Rect q{x + 8 + in, y, w - 16 - in, 24}; y += 25; if (q.y > 700 || q.y < 40) return; const bool over = ui_.hover(q);
      if (n == now || over) gfx_.fill({q.x * ui_.s, q.y * ui_.s, q.w * ui_.s, q.h * ui_.s}, n == now ? 0x90ffc93c : 0x50406fb4); ui_.labelFit(name, q.x + 8, q.y + 12, n ? q.w - 36 : q.w - 12, 14, INK); if (n) { const Rect b{q.x + q.w - 24, q.y, 24, 24}; if (ui_.iconButton(std::string(id) + ">" + std::to_string(n), b, Icon::Play)) play(n); if (ui_.hover(b)) { ui_.tip("Plays a part of it without choosing it"); return; } } if (over && ui_.in.pressed) { hit = n; play(n); } };
    row(*none == 'N' && none[1] == 'o' && none[2] == 't' && none[3] == ' ' ? "None" : none, 0, 0); const int all = stock;
    { const bool wide = songGroup_ == "Modded"; if (ui_.button(std::string(id) + "Modded", {x + 6, y + 2, w - 12, 26}, "Modded  (" + std::to_string(own.size()) + ")", wide)) songGroup_ = wide ? "" : "Modded"; y += 32; y += ui_.fold(std::string(id) + "Modded", wide, y, [&](float at) { const float back = y; y = at; for (size_t k = 0; k < own.size(); k++) row(own[k]->name.c_str(), stock + 1 + int(k), 8); if (ui_.button(std::string(id) + "more", {x + 14, y + 2, w - 28, 24}, "Get more music")) openAssets(); y += 30; const float used = y - at + 4; y = back; return used; }); }
    for (int a = 0, b; a < all; a = b) {
      const std::string group = SONGS[a].group; for (b = a; b < all && group == SONGS[b].group; b++) {} const bool wide = songGroup_ == group;
      if (ui_.button(std::string(id) + group, {x + 6, y + 2, w - 12, 26}, group + "  (" + std::to_string(b - a) + ")", wide)) songGroup_ = wide ? "" : group; y += 32;
      y += ui_.fold(id + group, wide, y, [&](float at) { const float back = y; y = at; for (int k = a; k < b; k++) row(SONGS[k].name, k + 1, 8); const float used = y - at + 4; y = back; return used; });
    }
    return y + 8 - y0; });
  if (hit < 0) return false; song = !hit ? "" : hit <= stock ? SONGS[hit - 1].id : "@" + own[size_t(hit - stock - 1)]->id; return true;
}

/** Where a bumper throws players: straight away from it, or to a landing spot, which can be at another depth. */
bool Editor::inspectBumper(Item& i, float x, float& y, float w) {
  if (!cook_ || !cook_->bumps(i)) return false; const Entry* spot = catalog_.kind("logicactor/bouncetarget.tpl"); if (!spot) spot = catalog_.named("Landing spot"); if (!spot) return false;
  Item* to = nullptr; for (int id : i.links) if (Item* k = level_.find(id); k && !k->ground && k != &i) { to = k; break; }
  ui_.label("Throws players", x, y + 10, 15); y += 24; const int k = choose("bump", x, y, w, {"Away from it", "To a spot"}, to ? 1 : 0, "To a spot: players always land there, also in front of or behind where they are now");
  if (k == 1 && !to) {
    if (level_.items.size() >= 5000) { say("The level is full"); return true; }
    Item n = make(*spot, i.pos + Vec2{i.flip ? -8.f : 8.f, 2}); n.z = i.z; const int from = i.id, id = level_.add(std::move(n)).id; level_.find(from)->links.push_back(id); select(id, false); ui_.noise(Sound::Place); say("Drag it to where players should land, and set its depth"); return true;
  }
  if (k == 0 && to) { // its spot goes with it, unless another one throws there too
    const int id = to->id, from = i.id; const bool mine = to->ref == spot->ref && std::none_of(level_.items.begin(), level_.items.end(), [&](const Item& o) { return o.id != from && std::find(o.links.begin(), o.links.end(), id) != o.links.end(); });
    std::erase(i.links, id); ui_.noise(Sound::Erase); if (mine) std::erase_if(level_.items, [&](const Item& o) { return o.id == id; }); return true;
  }
  if (to) { float z = to->z; if (amount("bumpz", "Lands at depth", "Players move there and stay at that depth. Below zero is further back. Put ground at the same depth under the spot", x, y, w, z, .02f, -1000, 1000, "%.2f") == 1) to->z = z; ui_.label("They need ground at that depth", x, y + 6, 12, SOFT); y += 18; }
  y += 6; return false;
}
void Editor::inspectKind(Item& i, float x, float& y, float w) {
  const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); if (!e || !e->family) return;
  const std::string family = e->family, f = e->file; const char* to = nullptr;
  auto head = [&](const char* t) { ui_.label(t, x, y + 10, 15); y += 24; }; auto note = [&](const char* t, uint32_t c = SOFT) { ui_.label(t, x, y + 6, 12, c); y += 18; };
  if (family == "Trigger" || family == "Relay") {
    const Value* s = i.setting(Cook::DELAY); float v = s ? s->f() : 0; const int c = amount("delay", "Delay", family == "Relay" ? "How long it waits before it does its part" : "How long it waits before it sets off what it is linked to, after a player set it off", x, y, w, v, .02f, 0, 600, "%.2f s", s); if (c == 1 && v >= .005f) i.set(Cook::DELAY, v); if (c == 2 || (c == 1 && v < .005f)) unset(i, Cook::DELAY); y += 2;
  }
  if (family == "Trigger") {
    head("Set off by"); int by = ends(f, "_hit_once.tpl") ? 1 : ends(f, "/lastplayertrigger_box.tpl") ? 2 : ends(f, "/cameradetector.tpl") ? 3 : e->defeat() ? 4 : 0;
    int a = choose("by", x, y, w, {"A player", "A hit"}, by, "A player: goes off when a player gets in. A hit: goes off when a player hits it"), b = choose("by2", x, y, w, {"All players", "The camera"}, by - 2, "All players: waits until everyone is in it. The camera: goes off when it comes into view");
    if (choose("by3", x, y, w, {"All enemies in it beaten"}, by - 4, "Goes off once every enemy that starts inside it is beaten. Make it as large as the fight") == 0) to = "/multipleevent_trigger.tpl";
    if (by == 4) { size_t n = cook_ ? cook_->foes(i, level_).size() : 0; char t[60]; snprintf(t, 60, n == 1 ? "Waits for 1 enemy" : "Waits for %d enemies", int(n)); note(n ? t : "No enemy is in it. Make it larger", n ? SOFT : WARN); }
    if (a == 0 && by) to = "/trigger_box_once.tpl"; if (a == 1) to = "/trigger_box_hit_once.tpl"; if (b == 0) to = "/lastplayertrigger_box.tpl"; if (b == 1) to = "/cameradetector.tpl";
    if (!by) {
      head("What it does"); int is = ends(f, "_openclose.tpl") ? 1 : ends(f, "_openonce.tpl") ? 2 : ends(f, "_closeonce.tpl") ? 3 : 0;
      static const char* TELL[] = {"Starts, opens or shows what it is linked to", "On while a player is in it, else off", "Only turns things on. They stay on", "Only turns things off, such as fire. They stay off"};
      int k = choose("does", x, y, w, {"Sets off", "On and off"}, is, nullptr), m = choose("does2", x, y, w, {"Turns on", "Turns off"}, is - 2, nullptr); note(TELL[is]); y += 4;
      static const char* FILE[] = {"/trigger_box_once.tpl", "/trigger_box_openclose.tpl", "/trigger_box_openonce.tpl", "/trigger_box_closeonce.tpl"}; if (m >= 0) k = m + 2; if (k >= 0 && k != is) to = FILE[k];
    }
  } else if (family == "Relay") {
    head("When it is set off, it"); int is = ends(f, "/relay_pause.tpl") ? 1 : ends(f, "/relay_unpause.tpl") ? 2 : ends(f, "/relay_open.tpl") ? 3 : ends(f, "/relay_close.tpl") ? 4 : 0;
    static const char* TELL[] = {"Sets off everything it is linked to", "Freezes what it is linked to", "Lets go on what was frozen", "Turns on what it is linked to", "Turns off what it is linked to"}; static const char* FILE[] = {"/trigger_relay.tpl", "/relay_pause.tpl", "/relay_unpause.tpl", "/relay_open.tpl", "/relay_close.tpl"};
    int k = choose("rel", x, y, w, {"Sets off", "Pauses", "Resumes"}, is, nullptr), m = choose("rel2", x, y, w, {"Turns on", "Turns off"}, is - 3, nullptr); if (m >= 0) k = m + 3; note(TELL[is]); if (k >= 0) to = FILE[k];
  } else if (family == "Camera zone") {
    head("How the camera moves"); static const char* FILE[] = {"/cameramodifier.tpl", "/cameramodifier_slowzoom.tpl", "/cameramodifier_nodelay.tpl"}; int is = 0; for (int k = 0; k < 3; k++) if (ends(f, FILE[k])) is = k;
    static const char* TELL[] = {"Follows the players as usual", "Follows, and zooms in and out slowly", "Is there at once, without gliding"};
    int k = choose("cam", x, y, w, {"Usual", "Slow", "Instant"}, is, nullptr); note(TELL[is]); if (k >= 0) to = FILE[k];
  } else if (family == "Camera shake") {
    head("How it shakes"); static const char* FILE[] = {"/shakecamera_quake1.tpl", "/shakecamera_quake2.tpl", "/shakecamera_rumble.tpl"}; int is = 0; for (int k = 0; k < 3; k++) if (ends(f, FILE[k])) is = k;
    if (int k = choose("shake", x, y, w, {"Small jolt", "Big jolt", "Rumble"}, is, "The screen shakes when a trigger linked to it goes off. A rumble lasts longer"); k >= 0) to = FILE[k]; if (!triggered(i.id)) note("No trigger is linked to it yet", WARN);
  } else if (family == "Music trigger") {
    head("Plays");
    const Value* s = i.setting(Cook::SONG); std::string song = s ? s->str() : "";
    if (pickSong("mus", x, y, w, song, "Nothing: stops the music", "The music that starts when a player gets in")) { if (song.empty()) unset(i, Cook::SONG); else i.set(Cook::SONG, Value(song)); }
  } else if (family == "Sound zone") {
    head("Sound in this zone"); const auto own = tones(false); std::vector<std::pair<int, const char*>> rows; { int n = 0; if (!own.empty()) rows.push_back({-1, "Modded"}); for (auto* p : own) rows.push_back({1000 + n++, p->name.c_str()}); if (!own.empty()) rows.push_back({-1, "From the game"}); n = 0; for (auto& q : NOISES) rows.push_back({n++, q.name}); rows.push_back({9999, "Get more sounds..."}); } int now = 0, n = 0; for (auto& q : NOISES) { if (ends(f, q.file)) now = n; n++; } if (const Value* t = i.setting(Cook::TONE)) { now = 9998; for (size_t k = 0; k < own.size(); k++) if (t->str() == "@" + own[k]->id) now = 1000 + int(k); if (now == 9998) rows.push_back({9998, "Not installed"}); }
    if (int k = pickRow("noise", x, y, w, rows, now, "A sound that goes on while the players are in the zone, and fades out around it", [&](int n) { if (n >= 1000) return previewTone("@" + own[size_t(n - 1000)]->id, own[size_t(n - 1000)]->name); if (const Entry* q = catalog_.kind(NOISES[n].file)) previewTone(q->file, NOISES[n].name); }, 0); k == 9999) openAssets(); else if (k >= 1000 && k < 9998) i.set(Cook::TONE, Value("@" + own[size_t(k - 1000)]->id)); else if (k >= 0 && k < 1000) { unset(i, Cook::TONE); to = NOISES[k].file; }
  } else if (family == "Murphy trigger") {
    head("When a player gets in"); const int is = ends(f, "_leavezone.tpl"); if (int k = choose("murf", x, y, w, {"He comes", "He leaves"}, is, "Murphy helps from here on, or no longer"); k >= 0) to = k ? "/raymantomurphy_trigger_box_leavezone.tpl" : "/trigger_box_automurphyactivation.tpl"; note(is ? "He is gone until a trigger brings him back" : "He stays until a trigger sends him away");
    if (level_.goals.murphy) { y += 4; note("This older level has Murphy from the start."); if (ui_.button("murfall", {x, y, w, 26}, "Only where triggers bring him")) { level_.goals.murphy = false; doubts_ = doubts(); } y += 32; }
    y += 4; ui_.checkbox("critters", {x, y, w, 24}, "Plays with small creatures too", level_.goals.critters); if (ui_.hover({x, y, w, 24})) ui_.tip("In the whole level: rats, spiders, bats, owls and the like. His button makes them react. It is only for show"); y += 30;
  } else if (family == "Dark Rayman") {
    const bool off = i.setting(Cook::LEAVES); head("When a player gets in"); if (int k = choose("dark", x, y, w, {"He comes", "He leaves"}, off, "He does everything that player did, a moment later"); k >= 0) { if (k) i.set(Cook::LEAVES, 1); else unset(i, Cook::LEAVES); }
    note(off ? "Or when a trigger linked to it goes off" : "Until they die or another one sends him away"); if (off && std::none_of(level_.items.begin(), level_.items.end(), [&](const Item& o) { return o.ref == i.ref && !o.setting(Cook::LEAVES); })) note("Nothing makes him come yet", WARN);
  } else if (family == "Duck trigger") {
    head("When a player gets in, all of them"); const Value* s = i.setting(Cook::FORM); const bool duck = !s || s->i() == 2; if (int k = choose("form", x, y, w, {"Become ducks", "Turn back"}, !duck, "As in the duck levels: small, and weaker than the heroes"); k >= 0) i.set(Cook::FORM, k ? 0 : 2); note(duck ? "They stay ducks until a trigger turns them back" : "They are themselves again from here on");
  } else if (family == "Mosquito") {
    const bool off = ends(f, "_exit_box.tpl"); head("Players"); if (int k = choose("fly", x, y, w, {"Get on here", "Get off here"}, off, "On: jump onto a mosquito to fly on it. Off: whoever flies there gets off and walks on"); k >= 0) to = k ? "/shootercheckpoint_exit_box.tpl" : "/shootercheckpoint_in.tpl";
    if (off) note("The windsock where players let go"); else {
      auto pace = [&](const char* key, const char* name, const char* tip, float normal, float per, float lo, float hi, const char* format) { const Value* s = i.setting(key); float v = s ? s->f() : normal; const int c = amount(key, name, tip, x, y, w, v, per, lo, hi, format, s); if (c == 1) i.set(key, v); if (c == 2) unset(i, key); };
      pace(Cook::FLY_X, "Speed to the right", "How fast the screen moves on while they fly. Less than 0: to the left", Cook::FLIGHT, .05f, -30, 30, "%.1f m/s"); pace(Cook::FLY_Y, "Speed upwards", "Less than 0: down", 0, .05f, -30, 30, "%.1f m/s"); pace(Cook::FLY_BACK, "Camera distance", "Farther away shows more of the level", Cook::FLY_FAR, .1f, 5, 60, "%.1f m");
      note("Change it later: Mosquito speed zone");
    }
  } else if (family == "Mosquito speed") {
    head("From here on, while they fly"); const char *N = "How fast the screen moves on. Less than 0: to the left. 0: it stops", *C = "476de974/camModifier/"; const std::string c = C; field(i, (c + "moveSpeed/0").c_str(), "Speed to the right", N, x, y, w, .05f, -30, 30, "%.1f m/s"); field(i, (c + "moveSpeed/1").c_str(), "Speed upwards", "Less than 0: down", x, y, w, .05f, -30, 30, "%.1f m/s"); field(i, (c + "zOffset").c_str(), "Camera distance", "Farther away shows more of the level", x, y, w, .1f, 5, 60, "%.1f m");
  } else if (family == "Chest intro") {
    head("The world it is from"); static const std::vector<std::pair<int, const char*>> ROWS{{0, "Jungle"}, {1, "Music"}, {2, "Food"}, {3, "Ocean"}, {4, "Mountain"}}; static const char* FILE[] = {"/chest/chest_chase.tpl", "/mu_chest_chase.tpl", "/fo_chest_chase.tpl", "/oc_chest_chase.tpl", "/mo_chest_chase.tpl"}; int is = 0; for (int k = 0; k < 5; k++) if (ends(f, FILE[k])) is = k;
    if (const int k = pickRow("intro", x, y, w, ROWS, is, "The cutscene where the chest sleeps, wakes up and runs off"); k >= 0 && k != is) to = FILE[k]; const Item* box = cook_ ? cook_->wakesUp(i, level_) : nullptr;
    if (!box) { note("It needs a Treasure chest", WARN); const Item* best = nullptr; for (auto& k : level_.items) if (isChest(k) && (!best || (k.pos - i.pos).length() < (best->pos - i.pos).length())) best = &k; if (best) { if (ui_.button("introbox", {x, y, w, 26}, "Link the closest one")) { i.links.push_back(best->id); ui_.noise(Sound::Link); } y += 32; } }
    note("The players stand here while it plays."); note("After that the chest is off on its route"); if (box && std::fabs(box->pos.x - i.pos.x) > 12) note("The chest is far away: about 5 m is best", WARN); if (box && std::fabs(std::fabs(box->scale.y) - Cook::CHEST_SIZE) > .3f) note("It always shows a chest of size 2.5", WARN);
  } else if (family == "Hide when close") {
    head("When a player gets in"); if (int k = choose("hide", x, y, w, {"Hides", "Hides for good"}, ends(f, "/trigger_fade_out.tpl"), "Hides: it comes back when the player leaves"); k >= 0) to = k ? "/trigger_fade_out.tpl" : "/trigger_fade_in_out.tpl";
  }
  if ((family == "Trigger" && !ends(f, "_openclose.tpl") && !ends(f, "_openonce.tpl") && !ends(f, "_closeonce.tpl")) || (family == "Relay" && ends(f, "/trigger_relay.tpl"))) {
    y += 4; head("Sound"); const Value* s = i.setting(Cook::TONE); std::string now = s ? s->str() : ""; if (pickTone("tone", x, y, w, now, "None", "A modded sound that is heard here when it goes off")) { if (now.empty()) unset(i, Cook::TONE); else i.set(Cook::TONE, Value(now)); }
  }
  y += 6; if (to) turnInto(i, to);
}

/** A trigger that goes off once and one that goes off every time are two things to the game; the choice in the panel picks the right one. */
void Editor::settleTrigger(Item& i) {
  const Entry* e = catalog_.find(i.ref); if (!e) return; const bool every = valueOf(i, MODE) == 4;
  if (every && ends(e->file, "/trigger_box_once.tpl")) turnInto(i, "/trigger/components/trigger_box.tpl"); else if (!every && ends(e->file, "/trigger/components/trigger_box.tpl")) turnInto(i, "/trigger_box_once.tpl");
}

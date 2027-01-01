// The panels around the level: top bar, palette, properties and the full-screen pages.
#include <algorithm>
#include <cmath>
#include <cstring>
#include "editor.h"
#include "sign.h"
#include "songs.h"
#include "recaps.h"
#include "themes.h"
#include "version.h"

namespace {
constexpr float PI = 3.14159265f;
const char* GROUPS[] = {"Ground", "Special ground", "Pipes and planks", "Walls behind", "Basics", "Platforms", "Collectibles", "Enemies", "Hazards", "Breakables", "Logic", "Scenery", "Light and fog", "Effects"};
bool contains(const std::string& a, const std::string& b) { return std::search(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) { return tolower(uint8_t(x)) == tolower(uint8_t(y)); }) != a.end(); }
}

int groupAt(const std::string& name) { for (size_t k = 0; k < std::size(GROUPS); k++) if (name == GROUPS[k]) return int(k); return int(std::size(GROUPS)); }
bool Editor::finds(const std::string& a, const std::string& b) { return contains(a, b); }

void Editor::topBar() {
  float W = ui_.w(); ui_.panel({0, -14, W, 62}); float x = 14;
  auto b = [&](const char* id, const char* text, float w, const char* tip, bool on = false, bool can = true) { Rect r{x, 8, w, 30}; x += w + 6; bool hit = ui_.button(id, r, text, on, can); if (ui_.hover(r)) ui_.tip(tip); return hit; };
  if (b("menu", "Menu", 56, "Save, share, settings and the way out (Esc)", page_ == Page::Pause)) { if (page_ == Page::Pause) page_ = Page::None; else pauseMenu(); }
  if (b("levels", "Levels", 66, "Open, create and manage your levels")) { remember(); if (page_ == Page::Levels) page_ = Page::None; else goLevels(false); }
  if (b("save", dirty_ ? "Save *" : "Save", 62, "Save the level (Ctrl+S)")) save();
  if (b("undo", "Undo", 56, "Take back the last change (Ctrl+Z)", false, !undo_.empty())) undo(false);
  if (b("redo", "Redo", 56, "Do it again (Ctrl+Y)", false, !redo_.empty())) undo(true);
  if (b("mood", "Mood", 60, "Sky, light and picture effects", page_ == Page::Mood)) page_ = page_ == Page::Mood ? Page::None : Page::Mood;
  if (b("info", "About level", 92, "Name, author, description and a check-up", page_ == Page::Level)) page_ == Page::Level ? void(page_ = Page::None) : goLevelPage();
  std::string title = level_.name; ui_.labelFit(title, x + 14, 23, W - x - 516, 17, INK);
  const bool narrow = W < 950; x = W - (narrow ? 428 : 488); // 5:4 screens: no room for Help, which F1 and the menu open too
  if (b("solid", "3D", 40, "Turns the view, so you see what lies behind and in front (C). Drag with the right button to look around", solid_)) aside(!solid_);
  if (b("snap", snap_ ? "Snap on" : "Snap off", 76, "Objects land on the grid. Hold Ctrl to place freely", snap_)) { snap_ = !snap_; settings_.at("snap") = snap_; store_.saveSettings(settings_); }
  char t[24]; if (grid_) snprintf(t, 24, "Grid %g", double(step_)); else snprintf(t, 24, "Grid off"); if (b("step", t, 70, gridList_ ? "" : "Show or hide the grid (G) and choose its size", gridList_)) gridList_ = !gridList_ && page_ == Page::None;
  if (!narrow && b("help", "Help", 54, "Everything the mouse and keys do (F1)", page_ == Page::Help)) page_ = page_ == Page::Help ? Page::None : Page::Help;
  if (b("here", "Play here", 82, "Play from the middle of the view. P plays from the cursor")) { ui_.in.x = W / 2; ui_.in.y = 360; return play(true); }
  drawHidden(); gripBar();
  if (b("play", "Play", 116, "Play from the start (F5). F2 brings you back here", true)) play(false);
}

void Editor::showGrid(bool on) { grid_ = on; settings_.at("grid") = on; store_.saveSettings(settings_); }
/** Under the Grid button: whether the grid shows, and its size, which is also how far things snap. */
void Editor::gridList() {
  const float W = ui_.w(), end = W - (W < 950 ? 272.f : 290.f); const Rect r{end - 216, 56, 216, 118}; ui_.panel(r);
  if (bool on = grid_; ui_.checkbox("gshow", {r.x + 16, r.y + 16, 184, 24}, "Show the grid", on)) showGrid(on);
  ui_.label("Size, also for snapping", r.x + 16, r.y + 58, 14, INK); float x = r.x + 14;
  for (float g : {.25f, .5f, 1.f, 2.f, 4.f}) { char t[12]; snprintf(t, 12, "%g", double(g)); if (ui_.button("g" + std::string(t), {x, r.y + 72, 36, 28}, t, step_ == g)) { step_ = g; settings_.at("step") = g; store_.saveSettings(settings_); } x += 38; }
  if (ui_.in.pressed && !r.has(ui_.in.x, ui_.in.y) && ui_.in.y > 48) gridList_ = false; // a click in the level closes it
}

/** What the search finds among the things that are in the level already: a button that visits them one by one, from left to right. */
float Editor::placedRow(float x, float y) {
  std::vector<std::pair<float, int>> here;
  for (auto& i : level_.items) { const Entry* e = catalog_.find(i.ref); if (!tucked(i) && (contains(i.name, search_) || (e && called(*e, search_)))) here.push_back({bounds(i).lo.x, i.id}); }
  if (here.empty()) return 0; std::sort(here.begin(), here.end()); const int n = int(here.size()); int at = -1;
  if (chosen_.size() == 1) for (int k = 0; k < n; k++) if (here[size_t(k)].second == chosen_[0]) at = k;
  Rect r{x, y, 194, 26}; std::string text = at >= 0 && n > 1 ? "Next in this level (" + std::to_string(at + 1) + " of " + std::to_string(n) + ")" : std::to_string(n) + " in this level";
  if (ui_.hover(r)) ui_.tip("Selects it and moves the view to it, from left to right. With Shift: selects all of them");
  if (ui_.button("placed", r, text)) {
    if (ui_.in.shift) { chosen_.clear(); for (auto& [_, id] : here) if (const Item* i = level_.find(id); i && !i->locked) chosen_.push_back(id); }
    else if (const Item* i = level_.find(here[size_t((at + 1) % n)].second)) { cancel(); select(i->id, false); look(bounds(*i)); }
  }
  return 32;
}
void Editor::palette() {
  ui_.panel({6, 54, 236, 624}); float x = 22;
  const bool here = inLevel_ && !restyle_; const Rect t1{x, 70, 52, 26}, t2{x + 55, 70, 84, 26}, t3{x + 142, 70, 62, 26}; if (ui_.button("tab1", t1, "Main", !advanced_ && !here)) advanced_ = inLevel_ = false; if (ui_.button("tab2", t2, "Everything", advanced_ && !here)) { advanced_ = true; inLevel_ = false; } if (ui_.button("tab3", t3, "In level", here)) { inLevel_ = true; restyle_ = false; listSeen_.clear(); } if (ui_.hover(t3)) ui_.tip("A list of everything in this level, to find, hide and lock (O)");
  if (ui_.hover(t2)) ui_.tip("Search every object in the game. Some need other objects to work");
  ui_.textField("search", {x, 102, 204, 26}, search_, "Search...");
  if (here) return levelList(x);
  if (restyle_) ui_.label("Pick the new style", x + 102, 142, 14, 0xffa02818, .5f);
  float top = restyle_ ? 156.f : 136.f; bool pics = pictures_.ready(gfx_);
  if (picturesMissing() && !restyle_) { if (ui_.button("pics", {x, 134, 204, 26}, "Show pictures")) wantPictures_ = true; if (ui_.hover({x, 134, 204, 26})) ui_.tip(pics && !pictures_.old(catalog_.tested()) ? "Of the looks for new levels. Takes less than a minute, once" : pics ? "Some objects are new and have no picture yet. Takes about three minutes, once" : "Takes about three minutes, once"); top = 168; }
  auto row = [&](const Entry& e, float y) {
    Rect r{x, y, 194, 25}; if (y > 680 || y < 60) return;
    bool over = ui_.hover(r), on = brush_ == &e; float lit = ui_.glow("e/" + e.name + e.file, over || on, 18); if (lit > 0) gfx_.fill({r.x * ui_.s, r.y * ui_.s, r.w * ui_.s, r.h * ui_.s}, fade(on ? 0xffffc93c : 0xff406fb4, (on ? .56f : .32f) * lit));
    ui_.labelFit(advanced_ ? e.name : e.title(), x + 8 + 4 * lit, y + 12.5f, 180, 14, INK);
    if (over) { if (!e.pack.empty()) ui_.tip("Made by another player"); else if (e.tested()) ui_.tip("The game uses it " + std::to_string(e.uses) + " times"); else ui_.tip(e.file); if (ui_.in.pressed) usePalette(e); }
  };
  auto tile = [&](const Entry& e, Rect r) {
    if (r.y > 680 || r.y + r.h < 60) return;
    Rect at; float s = ui_.s; bool over = ui_.hover(r), on = brush_ == &e; float lit = ui_.glow("t/" + e.name + e.file, over || on); gfx_.fill({r.x * s, r.y * s, r.w * s, r.h * s}, on ? 0xffffc93c : over ? 0x90406fb4 : 0x287a5030);
    if (pictures_.find(e.ref, at)) { ui_.grow({r.x + 9, r.y + 3, 76, 76}, 1 + .12f * lit); gfx_.image(pictures_.sheet(), {(r.x + 9) * s, (r.y + 3) * s, 76 * s, 76 * s}, at, WHITE, std::sin(ui_.time() * 5) * .07f * lit); gfx_.pop(); } else if (e.kind == Entry::Object && (faint(e) || !symbol(e.name, e.file).empty()) && sign(gfx_, catalog_.mark(e), {(r.x + 47) * s, (r.y + 41) * s}, (26 + 4 * lit) * s)) {} else ui_.label(!e.pack.empty() ? "modded" : pictures_.old(catalog_.tested()) ? "no picture yet" : "not visible", r.x + r.w / 2, r.y + 40, 12, 0xff9a7850, .5f);
    ui_.labelFit(e.title(), r.x + 4, r.y + 88, r.w - 8, 12, INK); if (over) { ui_.tip(e.pack.empty() ? e.title() + ", used " + std::to_string(e.uses) + " times in the game" : e.title() + ", made by another player"); if (ui_.in.pressed) usePalette(e); }
  };
  // Pictures two in a row where there are any, otherwise names.
  auto show = [&](const std::vector<const Entry*>& list, float& y) { if (!pics || advanced_) { for (auto* e : list) { row(*e, y); y += 26; } return; } for (size_t k = 0; k < list.size(); k++) { tile(*list[k], {x + float(k % 2) * 98, y, 94, 98}); if (k % 2 || k + 1 == list.size()) y += 102; } };
  ui_.scroll(advanced_ ? "all" : "list", {x - 4, top, 212, 664 - top}, [&](float y) {
    float y0 = y;
    if (advanced_ || !search_.empty()) { std::vector<const Entry*> found; for (auto& e : catalog_.entries()) if (!e.gone && (advanced_ || e.offered()) && (search_.empty() || (advanced_ ? contains(e.name, search_) || contains(e.file, search_) || contains(e.also, search_) : called(e, search_)))) found.push_back(&e); if (!search_.empty()) std::stable_partition(found.begin(), found.end(), [&](const Entry* e) { return contains(e->name, search_); }); if (!restyle_ && !search_.empty()) y += placedRow(x, y); if (!advanced_) y += presetRows(x, y, search_); show(found, y); if (y == y0) { ui_.label("Nothing found", x + 8, y + 14, 14); y += 30; } if (!advanced_) { int more = 0; for (auto& e : catalog_.entries()) more += !e.tested() && e.pack.empty() && (contains(e.name, search_) || contains(e.file, search_)); if (more) { y += 6; if (ui_.button("more", {x, y, 194, 26}, std::to_string(more) + " more in Everything")) advanced_ = true; y += 32; } } return y - y0; }
    if (auto old = lately(); !old.empty()) { Rect r{x, y, 194, 28}; bool on = group_ == "Lately"; if (ui_.button("g/Lately", r, "Used lately", on)) group_ = on ? "" : "Lately"; if (ui_.hover(r)) ui_.tip("The last objects you placed, newest first. I picks up the object under the mouse"); y += 31; y += ui_.fold("g/Lately", on, y, [&](float t) { float t0 = t; show(old, t); return t + 5 - t0; }); }
    for (const char* g : GROUPS) {
      Rect r{x, y, 194, 28}; bool on = group_ == g; if (ui_.button(std::string("g/") + g, r, g, on)) group_ = on ? "" : g; y += 31;
      y += ui_.fold(std::string("g/") + g, on, y, [&](float t) { float t0 = t; std::vector<const Entry*> in; for (auto& e : catalog_.entries()) if (e.group == g && e.offered()) in.push_back(&e); show(in, t); return t + 5 - t0; });
    }
    { Rect r{x, y, 194, 28}; const bool on = group_ == "Modded"; if (ui_.button("g/Modded", r, "Modded", on)) group_ = on ? "" : "Modded"; if (ui_.hover(r)) ui_.tip("Objects other players made"); y += 31; y += ui_.fold("g/Modded", on, y, [&](float t) { const float t0 = t; if (!restyle_) { if (ui_.button("gmore", {x, t, 194, 26}, "Get more assets")) openAssets(); t += 34; } std::vector<const Entry*> in; for (auto& e : catalog_.entries()) if (!e.pack.empty() && e.offered()) in.push_back(&e); show(in, t); return t + 5 - t0; }); }
    if (!restyle_) { Rect r{x, y, 194, 28}; bool on = group_ == "Presets"; if (ui_.button("g/Presets", r, "Presets", on)) group_ = on ? "" : "Presets"; if (ui_.hover(r)) ui_.tip("Groups of objects you saved, to use again in any level"); y += 31; y += ui_.fold("g/Presets", on, y, [&](float t) { return presetRows(x, t, "") + 5; }); }
    return y - y0;
  });
}

void Editor::inspector() {
  if (chosen_.empty()) return;
  float W = 258, X = ui_.w() - W - 6, x = X + 18, w = W - 44; ui_.panel({X, 54, W, 624});
  if (chosen_.size() > 1) {
    ui_.label(std::to_string(chosen_.size()) + " objects selected", X + W / 2, 84, 17, INK, .5f); ui_.scroll("many", {X + 12, 102, W - 24, 562}, [&](float y) { const float y0 = y; y += 6; if (crowd()) inspectCrowd(x, y, w);
    auto b = [&](const char* id, const char* text, const char* tip) { Rect r{x, y, w, 28}; y += 33; bool h = ui_.button(id, r, text); if (ui_.hover(r)) ui_.tip(tip); return h; };
    if (b("m-dup", "Duplicate", "Ctrl+D")) duplicate(); if (b("m-grp", "Group", "Moves them as one from now on, and lets you give them one movement for all (Ctrl+G)")) group(true); if (b("m-ung", "Ungroup", "Ctrl+Shift+G")) group(false);
    if (b("m-pre", "Save as preset", "To use it again in any level")) askPreset(); if (b("m-row", "Line up in a row", "Same height as the first one selected")) align(0); if (b("m-col", "Line up in a column", "Same place sideways as the first one selected")) align(1); if (b("m-spr", "Space evenly", "Equal gaps between the outer two")) align(2);
    { Rect l{x, y, w / 2 - 3, 28}, r{x + w / 2 + 3, y, w / 2 - 3, 28}; y += 33; if (ui_.hover(l)) ui_.tip("Swaps left and right, all as one (H)"); if (ui_.hover(r)) ui_.tip("A quarter turn to the left, all as one. Q and E turn a little"); if (ui_.button("m-mir", l, "Mirror")) whole(true, 0, 1); if (ui_.button("m-turn", r, "Turn")) whole(false, PI / 2, 1); }
    if (b("m-drop", "Drop to the ground", "Down onto the floor below (T)")) drop(); if (b("m-lnk", "Link them to...", "Then click the object they should set off (L)")) tool_ = Tool::Link; if (b("m-tie", "Attach them to...", "Then click the object they should go along with (U)")) tool_ = Tool::Attach; bool shut = false; for (int id : chosen_) if (const Item* i = level_.find(id)) shut |= i->locked;
    if (shut) { if (b("m-lock", "Unlock", "They can be moved and clicked as usual again")) for (int id : chosen_) if (Item* i = level_.find(id)) i->locked = false; }
    else if (b("m-lock", "Lock", "Keeps them from being picked by accident. Hold X to click them anyway")) { for (int id : chosen_) if (Item* i = level_.find(id)) i->locked = true; chosen_.clear(); return y - y0; }
    if (b("m-del", "Delete", "Del")) eraseSelected();
    return y - y0; }); return;
  }
  Item* i = level_.find(chosen_[0]); if (!i) { chosen_.clear(); return; }
  int id = i->id; const Entry* e = catalog_.find(i->ref);
  ui_.textField("name", {x, 72, w, 26}, i->name, "Name", 60); if (ui_.hover({x, 72, w, 26}) && e) ui_.tip(e->group.empty() ? e->file : e->group + ": " + e->name);
  float third = (w - 12) / 3;
  if (ui_.hover({x, 104, third, 26})) ui_.tip("Makes another one next to it (Ctrl+D)"); if (ui_.button("dup", {x, 104, third, 26}, "Copy")) duplicate(); if (ui_.button("sty", {x + third + 6, 104, third, 26}, "Replace", restyle_)) restyle_ = !restyle_; if (ui_.hover({x + third + 6, 104, third, 26})) ui_.tip("Turn it into something else from the palette");
  if (ui_.button("del", {x + 2 * third + 12, 104, third, 26}, "Delete")) { point_ = -1; eraseSelected(); }
  i = level_.find(id); if (!i || chosen_.size() != 1 || chosen_[0] != id) return;
  ui_.scroll("inspect", {X + 12, 138, W - 24, 526}, [&](float y) {
    float y0 = y;
    if (i->ground) inspectGround(*i, x, y, w); else inspectObject(*i, x, y, w);
    inspectMotion(*i, x, y, w);
    inspectHold(*i, x, y, w); i = level_.find(id); if (!i || !selected(id)) return y - y0;
    inspectLinks(*i, x, y, w);
    inspectSettings(*i, x, y, w);
    return y - y0;
  });
}
void Editor::pictureRow(Item& i, const Entry& entry, float x, float& y, float w) {
  const Entry* e = &entry;
    int now = picture(i); char t[32]; snprintf(t, 32, "Picture %d of %d", now + 1, e->pictures);
    if (ui_.iconButton("pic<", {x, y, 30, 30}, Icon::Left)) i.set("/AtlasIndex", (now + e->pictures - 1) % e->pictures); if (ui_.iconButton("pic>", {x + w - 30, y, 30, 30}, Icon::Right)) i.set("/AtlasIndex", (now + 1) % e->pictures); ui_.label(t, x + w / 2, y + 15, 14, INK, .5f); if (ui_.hover({x, y, w, 30})) ui_.tip("This scenery comes in several shapes. The arrows show the next one (, and .)"); y += 38;
}
void Editor::inspectGround(Item& i, float x, float& y, float w) {
  ui_.label("Shape", x, y + 10, 15); y += 24;
  bool closed = i.closed; if (ui_.checkbox("closed", {x, y, w, 24}, "Closed shape", closed)) { if (!closed || i.points.size() > 2) i.closed = closed; } if (ui_.hover({x, y, w, 24})) ui_.tip("On: a filled block, the last point joins the first. Off: a line with two ends"); y += 28;
  if (point_ >= 0 && point_ < int(i.points.size())) {
    GroundPoint& p = i.points[size_t(point_)]; ui_.label("Point " + std::to_string(point_ + 1) + " of " + std::to_string(i.points.size()) + (timed() && !reel_.start ? ", at the start" : ""), x, y + 12, 14); y += 26;
    ui_.number("px", {x, y, w / 2 - 3, 24}, p.at.x, .05f, -99999, 99999, "x %.2f m"); ui_.number("py", {x + w / 2 + 3, y, w / 2 - 3, 24}, p.at.y, .05f, -99999, 99999, "y %.2f m"); if (ui_.hover({x, y, w, 24})) ui_.tip("Where the point is: x goes right, y goes up. Drag it in the level too"); y += 30;
    bool hidden = p.edge == 3; if (ui_.checkbox("edge", {x, y, w, 24}, "Plain edge after this point", hidden)) p.edge = hidden ? 3 : 0; if (ui_.hover({x, y, w, 24})) ui_.tip("Leaves out the grass or stones along it, good for undersides"); y += 30;
  } else { ui_.label("Click a point to edit it.", x, y + 9, 12); ui_.label("Double click an edge to add one.", x, y + 25, 12); y += 38; }
  auto tell = [&](bool right, const char* t) { if (ui_.hover({right ? x + w / 2 + 3 : x, y, w / 2 - 3, 26})) ui_.tip(t); };
  tell(false, "Rounds every corner. Press again for rounder ones"); tell(true, "Moves every point to the closest crossing of the grid"); if (ui_.button("smooth", {x, y, w / 2 - 3, 26}, "Smooth") && i.points.size() < 400) { // cut each corner in two
    std::vector<GroundPoint> n; size_t c = i.points.size(); for (size_t k = 0; k < c; k++) { if (!i.closed && (k == 0 || k + 1 == c)) { n.push_back(i.points[k]); continue; } GroundPoint a = i.points[k]; Vec2 l = i.points[(k + c - 1) % c].at, r = i.points[(k + 1) % c].at; n.push_back({a.at + (l - a.at) * .25f, a.edge}); n.push_back({a.at + (r - a.at) * .25f, a.edge}); } i.points = n; point_ = -1; }
  if (ui_.button("snapg", {x + w / 2 + 3, y, w / 2 - 3, 26}, "To grid")) for (auto& p : i.points) p.at = {std::round(p.at.x / step_) * step_, std::round(p.at.y / step_) * step_}; y += 32;
  tell(false, "Swaps left and right"); tell(true, "A quarter turn to the left"); if (ui_.button("flipg", {x, y, w / 2 - 3, 26}, "Mirror")) { float c = i.centre().x; for (auto& p : i.points) p.at.x = 2 * c - p.at.x; if (i.closed) { std::vector<GroundPoint> r; size_t n = i.points.size(); for (size_t k = n; k--;) r.push_back({i.points[k].at, i.points[(k + n - 1) % n].edge}); i.points = r; } }
  if (ui_.button("turng", {x + w / 2 + 3, y, w / 2 - 3, 26}, "Turn 90")) { Vec2 c = i.centre(); for (auto& p : i.points) p.at = c + (p.at - c).turned(PI / 2); } y += 36;
  if (dresses(i)) {
    int id = i.id; bool worn = dressed(id); float half = worn ? w / 2 - 3 : w; Rect a{x, y, half, 26}, b{x + w / 2 + 3, y, w / 2 - 3, 26}; if (ui_.hover(a)) ui_.tip("Puts plants and objects that go with it along its top"); if (worn && ui_.hover(b)) ui_.tip("Takes away what the button put there"); y += 36;
    if (worn && ui_.button("undress", b, "Clear")) { undress(id); return; } if (ui_.button("dress", a, worn ? "Another try" : "Dress it up")) { dress(id); return; }
  }
  if (const Entry* e = catalog_.find(i.ref); e && e->pictures > 1) pictureRow(i, *e, x, y, w);
  if (const Entry* e = catalog_.find(i.ref); !i.closed && e && (e->kind == Entry::Line || e->stretch)) { const float was = valueOf(i, "/Thickness"); float t = was; amount("thick", "Thickness", "How thick it is drawn, 1 is normal. Drag its ends to change its length", x, y, w, t, .01f, .1f, 20, "x %.2f"); if (t != was) i.set("/Thickness", t); }
  amount("z", "Depth", "Below zero is behind the players, above zero in front. PgUp and PgDn", x, y, w, i.z, .02f, -1000, 1000, "%.2f"); depthButtons(i.z, x, y, w); y += 4;
}
void Editor::inspectObject(Item& i, float x, float& y, float w) {
  float h = (w - 28) / 2, r = x + h + 6, deg = i.angle * 180 / PI; const Entry* e = catalog_.find(i.ref); bool zone = e && e->metres(), area = e && e->area; // its size is in metres
  auto about = [&](float at, const char* t) { if (ui_.hover({at, y, h, 24})) ui_.tip(t); };
  ui_.label(timed() ? "Place and size at the start" : "Place and size", x, y + 10, 15); y += 24;
  about(x, "Where it is. More is further right"); about(r, "Where it is. More is higher up"); ui_.number("x", {x, y, h, 24}, i.pos.x, .05f, -99999, 99999, "x %.2f m"); ui_.number("y", {r, y, h, 24}, i.pos.y, .05f, -99999, 99999, "y %.2f m"); y += 28;
  if (Chain c; curved(i) && chain(i, c)) { about(x, "How long it is. Its shape stays the same"); float length = c.length; if (ui_.number("long", {x, y, h, 24}, length, .05f, .5f, 2000, "long %.1f m")) lengthen(i, length); y += 28; } // its size means nothing to the game
  else {
  if (area) { const Vec2 full = e->to - e->from; about(x, "How wide it is"); about(r, "How tall it is"); float size = std::fabs(i.scale.x) * full.x, tall = std::fabs(i.scale.y) * full.y; if (ui_.number("sx", {x, y, h, 24}, size, .05f, .1f, 400, "wide %.1f m")) i.scale.x = size / full.x; if (ui_.number("sy", {r, y, h, 24}, tall, .05f, .1f, 400, "tall %.1f m")) i.scale.y = tall / full.y; if (Vec2 plain = make(*e, i.pos).scale; !(plain == i.scale) && undone("size", x + w - 18, y)) i.scale = plain; y += 28; }
  else {
  about(x, zone ? "How wide the zone is" : Cook::painting(i) ? "How wide it is. Its height follows, unless you hold Shift" : "How wide it is, 1 is the size it was made in. Its height follows, unless you hold Shift"); about(r, zone ? "How tall the zone is" : Cook::painting(i) ? "How tall it is" : "How tall it is, 1 is the size it was made in");
  const bool metres = zone || Cook::painting(i); const float shape = i.scale.x > 0 ? i.scale.y / i.scale.x : 1; float size = i.scale.x, tall = i.scale.y, per = metres ? .05f : .01f; if (ui_.number("sx", {x, y, h, 24}, size, per, .02f, 200, metres ? "wide %.1f m" : "wide x %.2f")) { bool even = i.scale.x == i.scale.y && !ui_.in.shift; if (Cook::painting(i) && !ui_.in.shift) i.scale.y = size * shape; i.scale.x = size; if (even) i.scale.y = size; }
  if (ui_.number("sy", {r, y, h, 24}, tall, per, .02f, 200, metres ? "tall %.1f m" : "tall x %.2f")) i.scale.y = tall; if (e) if (Vec2 plain = make(*e, i.pos).scale; !(plain == i.scale) && undone("size", x + w - 18, y)) i.scale = plain; y += 28; } }
  about(x, "Below zero is behind the players, above zero in front. PgUp and PgDn"); if (!zone) about(r, "In degrees, to the left. 90 is a quarter turn. Q and E turn it too");
  ui_.number("z", {x, y, h, 24}, i.z, .02f, -1000, 1000, "depth %.2f"); if (!zone && ui_.number("a", {r, y, h, 24}, deg, .5f, -360, 360, "turn %.0f deg")) steady(i, [&] { i.angle = deg * PI / 180; }); if (!zone && i.angle != 0 && undone("turn", x + w - 18, y)) steady(i, [&] { i.angle = 0; }); y += 28;
  const bool plain = e && e->family && strncmp(e->family, "Rescue", 6); if (!plain) depthButtons(i.z, x, y, w); // nobody sees those
  if (plain && !i.flip) y += 4; else if (!e || !e->oneWay()) { ui_.checkbox("flip", {x, y, w, 24}, "Facing the other way", i.flip); if (ui_.hover({x, y, w, 24})) ui_.tip("Swaps its left and right (H)"); y += 32; } else y += 4;
  if (e && e->pictures > 1) pictureRow(i, *e, x, y, w);
  if (e && tips(i).size() > 1) { if (ui_.button("unroll", {x, y, w, 28}, "Change its length")) { unroll(i); return; } if (ui_.hover({x, y, w, 28})) ui_.tip("Gives it two ends to drag, to make it longer or shorter"); y += 36; }
  if (Cook::painting(i)) portraitRow(i, x, y, w); if (inspectRoute(i, x, y, w) || inspectRescue(i, x, y, w) || inspectBumper(i, x, y, w)) return; inspectKind(i, x, y, w); e = catalog_.find(i.ref); inspectBehaviour(i, x, y, w); inspectDeed(i, x, y, w);
  if (e && e->file.find("cameramodifier") != std::string::npos && !Cook::paces(e->file)) {
#define CAM "6c8dd66e/CM/"
    float z = valueOf(i, CAM "lookAtOffset/2"); auto put = [&] { i.set(CAM "lookAtOffset/2", z); i.set(CAM "lookAtOffsetMax/2", z); };
    ui_.label("Camera in this zone", x, y + 10, 15); y += 24;
    int c = amount("cz", "Distance", "How far away the camera is: more shows more of the level. The game's usual is 22", x, y, w, z, .1f, 4, 80, "%.1f m", i.setting(CAM "lookAtOffset/2")); if (c == 1) put(); if (c == 2) { unset(i, CAM "lookAtOffset/2"); unset(i, CAM "lookAtOffsetMax/2"); }
    const float TO[] = {13, 22, 30}; int is = -1; for (int k = 0; k < 3; k++) if (std::fabs(z - TO[k]) < .05f) is = k; if (int k = choose("cd", x, y, w, {"Close", "Usual", "Wide"}, is); k >= 0) { z = TO[k]; put(); }
    field(i, CAM "lookAtOffset/0", "Look to the side", "Moves the view. Above zero shows more on the right, below zero more on the left", x, y, w, .05f, -40, 40, "%.1f m"); field(i, CAM "lookAtOffset/1", "Look up or down", "Moves the view. Above zero shows more above, below zero more below", x, y, w, .05f, -40, 40, "%.1f m");
    field(i, CAM "blendingZoneStart", "Soft edge", "Over how far the view changes when players come in. The game uses 0 to 15", x, y, w, .05f, 0, 40, "%.1f m"); field(i, CAM "modifierPriority", "Priority", "Only matters where camera zones overlap. The game uses 0 to 8", x, y, w, .1f, 0, 100, "%.0f");
    static constexpr const char* SIDES[] = {"Left", "Right", "Top", "Bottom"}; auto stop = [&](const char* side) { const Value* v = i.setting(std::string(CAM "constraint") + side + "IsActive"); return v && v->truthy(); }; auto put_ = [&](const char* side, bool on) { i.set(std::string(CAM "constraint") + side + "IsActive", Value(on)); };
    bool in = true, any = false; for (const char* side : SIDES) in &= stop(side), any |= stop(side); if (ui_.checkbox("keep", {x, y, w, 24}, "View stays inside it", in)) for (const char* side : SIDES) put_(side, in); if (ui_.hover({x, y, w, 24})) ui_.tip("The camera stops at all four edges of the zone. In a zone no larger than the screen it stands still"); y += 28;
    { const float q = (w - 12) / 4; int k = 0; for (const char* side : SIDES) { const Rect r{x + float(k++) * (q + 4), y, q, 24}; const bool on = stop(side); if (ui_.button(std::string("edge") + side, r, side, on)) put_(side, !on); if (ui_.hover(r)) ui_.tip(on ? "The camera stops at this edge. Click to let it pass" : "The camera passes this edge. Click to stop it there"); } y += 32; }
    if (any) for (const char* line : {"The edge of the screen stops players.", "Where they should leave, let a zone of", "higher priority overlap"}) { ui_.label(line, x, y + 6, 12, fade(INK, .7f)); y += 18; }
  }
}
/** One movement for all of the chosen group. One of them keeps it, best one that has none of its own. */
void Editor::inspectCrowd(float x, float& y, float w) {
  Item* i = rider(); if (i) { inspectMotion(*i, x, y, w); if (i->motion.whole && !i->motion.kind) i->motion.whole = false; if (i->motion.signals()) inspectLinks(*i, x, y, w); }
  else {
    for (int id : chosen_) if (Item* k = level_.find(id); k && !k->locked && (!i || (i->motion.kind && !k->motion.kind))) i = k; if (!i) return; Item draft = *i; draft.motion = {}; inspectMotion(draft, x, y, w); if (draft.motion.kind) i->motion = draft.motion, i->motion.whole = true, i->motion.kind == Motion::Steps ? pickStep(0) : void();
  }
  int own = 0; for (int id : chosen_) if (const Item* k = level_.find(id)) own += k->motion.kind && k != i; if (i->motion.whole && own) { ui_.label(own > 1 ? "The movements of " + std::to_string(own) + " of them rest" : "The movement of one of them rests", x, y + 2, 12, 0xffa02818); if (ui_.hover({x, y - 6, w, 18})) ui_.tip("What they do by themselves waits as long as the group moves as one"); y += 20; }
}
void Editor::inspectMotion(Item& i, float x, float& y, float w) {
  if (level_.rests(i)) { ui_.label("Movement", x, y + 10, 15); y += 24; ui_.label("Its whole group moves as one.", x, y + 6, 12, 0xff7a5030); ui_.label("Select the group to change that", x, y + 21, 12, 0xff7a5030); y += 40; return; }
  Motion& m = i.motion; ui_.label("Movement", x, y + 10, 15); y += 24; const char* n[] = {"Still", "Line", "Circle", "Spin"}; const char* tips[] = {"It stays where it is", "Goes to another place, and back again", "Goes round and round a point", "Turns on the spot"}; float q = (w - 12) / 4;
  for (int k = 0; k < 4; k++) { Rect b{x + float(k) * (q + 4), y, q, 26}; if (ui_.button(std::string("mo") + n[k], b, n[k], m.kind == k)) { m.kind = k; if (k == Motion::Circle && m.to == Vec2{8, 0}) m.to = {4, 0}; } if (ui_.hover(b)) ui_.tip(tips[k]); } y += 30;
  { const bool steps = m.kind == Motion::Steps; Rect b{x, y, w, 26}; if (ui_.button("moSteps", b, "Advanced: timeline", steps) && !steps) { m.unfold(); reel_ = {}; reel_.of = i.id; pickStep(0); } if (ui_.hover(b)) ui_.tip("Several moves one after the other, with waits, turns, sizes and more. Goes on from the movement it has now"); y += 32; }
  if (!m.kind) { y += 4; return; }
  bool line = m.kind == Motion::Line; float length = m.to.length(); char t[110];
  if (m.kind == Motion::Steps) { if (strideOf_ != i.id || reel_.of != i.id) stride_ = 0, strideOf_ = i.id, reel_ = {}, reel_.of = i.id; inspectSteps(i, x, y, w); } else {
  ui_.label(line ? m.waits ? "Goes there once and stays" : "Goes there and back, on and on" : m.kind == Motion::Circle ? "Goes around the blue handle" : i.flip && !i.ground ? "Turns to the right, on and on" : "Turns to the left, on and on", x, y + 7, 12, 0xff7a5030); y += 19;
  if (line) { ui_.number("mx", {x, y, w / 2 - 3, 24}, m.to.x, .05f, -9999, 9999, "right %.1f m"); ui_.number("my", {x + w / 2 + 3, y, w / 2 - 3, 24}, m.to.y, .05f, -9999, 9999, "up %.1f m"); if (ui_.hover({x, y, w, 24})) ui_.tip("How far it goes. Below zero is left and down. Or drag the blue handle in the level"); y += 28; }
  if (m.kind == Motion::Circle) { float v = length; if (amount("mr", "From the middle", "How big the circle is. Or drag the blue handle in the level", x, y, w, v, .05f, .1f, 9999, "%.1f m") == 1) m.to = length > .001f ? m.to * (v / length) : Vec2{v, 0}; }
  snprintf(t, sizeof t, line ? "How long it takes to get there. That is %.1f metres a second" : "How long it takes to go round once", double(length / m.seconds)); amount("ms", line ? "Time to get there" : "Time for one round", t, x, y, w, m.seconds, .02f, .1f, 120, "%.1f s");
  float pace[3]; int is = -1; for (int k = 0; k < 3; k++) { pace[k] = std::clamp(line ? length / (k == 0 ? 1.5f : k == 1 ? 8 / 3.f : 5.f) : k == 0 ? 6.f : k == 1 ? 3.f : 1.5f, .1f, 120.f); if (std::fabs(m.seconds - pace[k]) < pace[k] * .03f) is = k; } // Normal is what a new mover does
  if (int k = choose("mp", x, y, w, {"Slow", "Normal", "Fast"}, is, line ? "Picks the time that fits how far it goes" : nullptr); k >= 0) m.seconds = pace[k];
  }
  if (!m.waits) { snprintf(t, sizeof t, "Head start %.0f%%", double(m.offset * 100)); ui_.label(t, x, y + 12, 13); ui_.slider("mo", {x + w - 100, y, 100, 24}, m.offset, 0, 1); if (ui_.hover({x, y, w, 24})) ui_.tip("How much of its way it has already done at the start. Lets several movers take turns"); y += 28; }
  ui_.checkbox("mw", {x, y, w, 24}, "Wait for a trigger", m.waits); if (ui_.hover({x, y, w, 24})) ui_.tip(!m.loops() || line ? "It stays still until a trigger linked to it goes off, then goes there once" : "It stays still until a trigger linked to it goes off, and then never stops"); y += 26;
  if (m.waits && !triggered(i.id)) { ui_.label("No trigger is linked to it yet", x + 28, y + 6, 12, 0xffa02818); y += 18; } y += 8;
}
void Editor::inspectLinks(Item& i, float x, float& y, float w) {
  const Value* ex = catalog_.example(i.ref); bool can = i.motion.signals() || Cook::deed(i).kind || (!i.ground && ex && Cook::peek(*ex, "44376f1b/Children") && !Cook::peek(*ex, "d6ae6b90/Length")), set = triggered(i.id); const Entry* kind = catalog_.find(i.ref); if (kind && Cook::intro(kind->file)) can = true; if (kind && i.links.empty() && (Cook::calls(kind->file) || Cook::shapes(kind->file))) can = i.motion.signals() || Cook::deed(i).kind; const bool bumper = cook_ && cook_->bumps(i); if (bumper) can = true; if (!can && !set && i.links.empty() && !(kind && (Cook::forMurphy(kind->file) || Cook::wakes(kind->file) >= 0 || Cook::alone(kind->file)))) return;
  ui_.label("Links", x, y + 10, 15); if (can && ui_.button("lnk", {x + w - 110, y - 2, 110, 26}, tool_ == Tool::Link ? "Click a target" : "Link to...", tool_ == Tool::Link)) tool_ = tool_ == Tool::Link ? Tool::Select : Tool::Link; if (can && ui_.hover({x + w - 110, y - 2, 110, 26})) ui_.tip(kind && Cook::wheel(kind->file) ? "Then click what this should turn. A group turns as one, round its middle (L)" : bumper ? "Then click where this should throw players: a landing spot, another bumper... (L)" : "Then click what this should set off: a trigger opens a door, starts a platform... (L)"); y += 30;
  int gone = 0; for (int id : i.links) if (const Item* to = level_.find(id)) { ui_.labelFit(to->name, x + 8, y + 12, w - 90, 13, INK); if (ui_.button("un" + std::to_string(id), {x + w - 70, y, 70, 23}, "Remove")) gone = id; y += 26; }
  if (gone) std::erase(i.links, gone);
  if (can && i.links.empty() && kind && !Cook::alone(kind->file) && !Cook::calls(kind->file) && !Cook::shapes(kind->file) && (kind->file.find("logicactor/trigger/") != std::string::npos || kind->file.find("/cameradetector") != std::string::npos)) { ui_.label("It sets nothing off yet", x + 8, y + 6, 12, 0xffa02818); y += 20; }
  if (can && i.links.empty() && kind && Cook::wheel(kind->file)) { ui_.label("It turns nothing yet: link it to something", x + 8, y + 6, 12, 0xffa02818); y += 20; }
  if (kind) {
    if (const char* t = Cook::forMurphy(kind->file) ? cook_ && cook_->murphy(level_) ? "Murphy works it: press his button near it" : "!Needs Murphy: add a Murphy trigger" : i.links.empty() ? Cook::alone(kind->file) : nullptr; t && (*t != '!' || !set || Cook::forMurphy(kind->file))) { ui_.label(*t == '!' ? t + 1 : t, x + 8, y + 6, 12, *t == '!' ? 0xffa02818 : 0xff7a5030); y += 20; }
    if (float r = Cook::wakes(kind->file); !set && r >= 0) { ui_.label(r > 0 ? "Starts when a player comes close," : "Starts when a player lands on it,", x + 8, y + 6, 12, 0xff7a5030); ui_.label("or when a trigger you link says so", x + 8, y + 21, 12, 0xff7a5030); y += 35; }
  }
  for (auto& k : level_.items) if (std::find(k.links.begin(), k.links.end(), i.id) != k.links.end()) { const Entry* by = catalog_.find(k.ref); ui_.labelFit((by && Cook::wheel(by->file) ? "Turned by " : cook_ && cook_->bumps(k) ? "Players are thrown here by " : isStop(i) ? isChest(k) || isStop(k) ? "Comes after " : "Linked from " : "Set off by ") + k.name, x + 8, y + 10, w - 8, 12, 0xff7a5030); y += 20; }
  y += 6;
}
void Editor::inspectSettings(Item& i, float x, float& y, float w) {
  const Value* e = catalog_.example(i.ref);
  std::vector<std::string> looks; // where the colours of its pictures lie: ground and scenery have one place, objects one in each part that draws
  if (e && Cook::peek(*e, "/PrimitiveParameters/colorFactor/0")) looks.push_back("/PrimitiveParameters/");
  else if (e) if (const Value* parts = e->find("COMPONENTS")) for (auto& c : parts->items()) if (const std::string& kind = c["$class"].str(); kind != "966b519d" && c["PrimitiveParameters"].find("colorFog")) looks.push_back(kind + "/PrimitiveParameters/"); // 966b519d plays effects
  if (!looks.empty()) {
    auto get = [&](const char* what, int k) { std::string p = looks[0] + what + "/" + std::to_string(k); const Value *s = i.setting(p), *d = Cook::peek(*e, p); return s ? s->f() : d ? d->f() : 0.f; };
    auto set = [&](const char* what, int k, float v) { for (auto& at : looks) i.set(at + what + "/" + std::to_string(k), v); };
    auto paint = [&](const char* title, const char* what, const char* tip, bool fog) {
      uint32_t c = 0, was; for (int k = 0; k < 3; k++) c = c << 8 | uint32_t(std::clamp(get(what, k), 0.f, 1.f) * 255 + .5f); was = c; const std::string id = what + std::to_string(i.id); ui_.label(title, x, y + 10, 15); if (ui_.hover({x, y, w, 22})) ui_.tip(tip); y += 22;
      auto fixed = [&] { if (fog) for (auto& at : looks) i.set(at + "useStaticFog", 1); }; // otherwise the game takes its fog from the level
      if (ui_.colour(id, {x, y, w, 28}, c) && c != was) { for (int k = 0; k < 3; k++) set(what, k, float(c >> (16 - 8 * k) & 255) / 255); if (fog && get(what, 3) <= 0) set(what, 3, .5f); fixed(); } y += 36;
      float v = get(what, 3); char t[32]; snprintf(t, 32, "Strength %.0f%%", double(v * 100)); ui_.label(t, x, y + 12, 13); if (ui_.slider("a" + id, {x + w - 110, y, 110, 24}, v, 0, 1)) { set(what, 3, v); fixed(); } if (ui_.hover({x, y, w, 24})) ui_.tip(fog ? "0% is no fog, 100% leaves only the fog colour in the shape of the object" : "0% cannot be seen at all, 100% is the full picture"); y += 32;
    };
    paint("Tint", "colorFactor", "Colours the picture, like looking through coloured glass. White leaves it as it is", false);
    paint("Fog colour", "colorFog", "Fades it towards one colour, as if there were fog in front. The game does this to make scenery look far away", true);
  }
  ui_.checkbox("lock", {x, y, w, 24}, "Locked", i.locked); if (ui_.hover({x, y, w, 24})) ui_.tip("Keeps it from being picked by accident. Hold X to click it anyway"); y += 32;
  Item fresh = i; if (const Entry* kind = catalog_.find(i.ref)) freshen(fresh, *kind); else fresh.settings.clear();
  if (!(fresh == i)) { if (ui_.button("reset", {x, y, w, 26}, "Settings back to normal")) i.settings = fresh.settings; if (ui_.hover({x, y, w, 26})) ui_.tip("What it does, its picture and its tint. Place, size, movement and links stay"); y += 32; }
  allSettings(i, x, y, w);
}

void Editor::statusBar() {
  float W = ui_.w(), s = ui_.s; gfx_.fill({0, 690 * s, W * s, 50 * s}, 0xd014233c); Vec2 w = world(ui_.in.x, ui_.in.y); char t[110], far_[30] = ""; if (solid_) snprintf(far_, 30, "  depth %.0f", double(cam_.depth)); snprintf(t, 110, "x %.1f  y %.1f m%s   %u %s", double(w.x), double(w.y), far_, unsigned(level_.items.size()), level_.items.size() == 1 ? "object" : "objects"); ui_.label(t, W - 14, 705, 13, WHITE, 1);
  bool shut = false; for (auto& i : level_.items) shut |= i.locked; const Item* one = only();
  const char* hint = tool_ == Tool::Draw ? "Drag: box   Click: add a point   Shift: straight lines   Backspace: last point off   Enter: done" : tool_ == Tool::Place && !stamp_.empty() ? "Click: place   Ctrl: off the grid   Esc: done" : tool_ == Tool::Place && ghost_ && !ghost_->ground && catalog_.find(ghost_->ref) && catalog_.find(ghost_->ref)->pictures > 1 ? "Click: place   Shift drag: sprinkle   , .: other pictures   Q E: turn   + -: size   H: face the other way   PgUp PgDn: depth   Esc: done" : tool_ == Tool::Place ? "Click: place   Q E: turn   + -: size   H: face the other way   PgUp PgDn: depth   Esc: done" : tool_ == Tool::Link ? "Click what it should set off. Click again to unlink   Esc: done" : tool_ == Tool::Attach ? "Click what it should go along with   Esc: cancel" :
    timed() && reel_.mine ? "Space: play   Del: delete the step   Ctrl+D: copy it   Wheel: zoom   Right drag: slide   Ctrl: off the grid   Esc: deselect" : one && one->locked ? "This object is locked. Untick Locked on the right to change it   Esc: deselect" : chosen_.empty() && shut && !solid_ ? "Click or drag to select   Hold X: click locked objects too   Right drag or WASD: move the view   Wheel: zoom   F1: help" :
    solid_ && chosen_.empty() ? "Right drag: look around   WASD: fly   E, Q: up and down   Wheel: zoom   F: see all   C: the normal view" : solid_ ? (grips_ == Grips::Turn || grips_ == Grips::Size ? "Right drag: look around   WASD: fly   F: go to it   C: the normal view" : "Blue handle: nearer or further away   Right drag: look around   WASD: fly   F: go to it   C: the normal view") :
    chosen_.empty() ? "Click or drag to select   Right drag or WASD: move the view   Wheel: zoom   F: see all   F1: help" : "Drag: move   Alt drag: copy   Arrows: nudge   Del: delete   L: link   U: attach   F: go to it   Esc: deselect";
  ui_.label(hint, 14, 705, 13, 0xffd8e8ff);
  if ((checked_ -= ui_.dt) < 0) { problems_ = problems(); checked_ = 2; }
  float y = 676 - timelineHeight(); for (auto& p : problems_) { float n = gfx_.textWidth(p, 13 * .78f) + 24, x = 250; gfx_.fill({x * s, (y - 11) * s, n * s, 22 * s}, 0xd0a04010); ui_.label(p, x + 12, y, 13, WHITE); y -= 25; }
}

void Editor::pages() {
  static const int DEEP[] = {0, 2, 3, 1, 1, 1, 9, 1, 3, 3, 4, 4, 3, 1, 3, 1, 2, 5, 1, 2, 2, 3, 3, 4, 4}; static_assert(std::size(DEEP) == size_t(Page::COUNT)); // None, Levels, New, Mood, Help, Level, Confirm, Browse, Details, Hidden, Link, Account, Profile, Preset, Import, Pause, Settings, Rate, Hello, Changes, Recap, Assets, Needs, Share, Pick
  static Vec2 from; static float turned = -9; auto name = [](Page p) { return "page" + std::to_string(int(p)); };
  if (page_ != shownPage_) { // deeper pages come from the right, and going back turns that around
    int was = DEEP[int(shownPage_)], now = DEEP[int(page_)]; if (backwards_ && now == was) now--; backwards_ = false; bool pop = !was || !now || was == 9 || now == 9; ui_.noise(now == 9 ? Sound::Ask : !now ? Sound::PageOut : pop ? Sound::PageIn : Sound::Swipe, pop || now >= was ? 1.f : .85f); float way = pop ? 0 : now >= was ? 1.f : -1.f; from = page_ == Page::Mood ? Vec2{340, 0} : pop ? Vec2{0, now == 9 ? 0.f : 40.f} : Vec2{110 * way, 0};
    if (shownPage_ != Page::None) ui_.leaveTo(name(shownPage_), shownPage_ == Page::Mood ? Vec2{340, 0} : pop ? Vec2{0, 40} : Vec2{-110 * way, 0}); turned = shownPage_ != Page::None && shownPage_ != Page::Mood && page_ != Page::Mood ? ui_.time() : -9; shownPage_ = page_; if (page_ == Page::Levels) ui_.replay("levels"); if (page_ == Page::Help) ui_.replay("help"); if (page_ == Page::Details) ui_.replay("times");
  }
  if (float dark = ui_.glow("dark", page_ == Page::Pause || page_ == Page::Settings || (page_ == Page::Changes && newsFrom_ == Page::Pause) || (page_ == Page::Confirm && other_), 9); dark > 0) gfx_.fill({0, 0, gfx_.width(), gfx_.height()}, fade(0xa008142a, dark));
  if (page_ == Page::None) return;
  if (page_ != Page::Confirm) { asked_ = page_; other_ = nullptr; }
  Page now0 = page_; float W = ui_.w(); bool side = page_ == Page::Mood; bool small = page_ == Page::Pause || page_ == Page::Settings; const float wide = page_ == Page::Browse || page_ == Page::Levels || page_ == Page::Details || page_ == Page::Profile || page_ == Page::Assets || page_ == Page::Pick ? std::min(940.f, W - 20) : 760; Rect r = side ? Rect{W - 330, 54, 324, 624} : now0 == Page::Rate ? Rect{W / 2 - 200, 270, 400, 230} : small ? Rect{W / 2 - 190, page_ == Page::Pause ? 86.f : 110.f, 380, page_ == Page::Pause ? 555.f : 500.f} : Rect{W / 2 - wide / 2, 62, wide, 600};
  if (ui_.time() - turned < .3f) ui_.panel(r); // so that the level does not shine through while one page takes over from another
  Page now = page_; ui_.layer(name(now), from, from.x ? 1 : now == Page::Confirm ? .75f : .9f, [&] { page(r); return page_ == now && open_; });
}
void Editor::page(Rect r) {
  float W = ui_.w(); ui_.panel(r);
  if (page_ == Page::Levels) levelsPage(r); else if (page_ == Page::New) newPage(r); else if (page_ == Page::Mood) moodPage(r); else if (page_ == Page::Help) helpPage(r); else if (page_ == Page::Level) levelPage(r);
  else if (page_ == Page::Browse) browsePage(r); else if (page_ == Page::Details) detailsPage(r); else if (page_ == Page::Hidden) hiddenPage(r); else if (page_ == Page::Link) linkPage(r); else if (page_ == Page::Account) accountPage(r); else if (page_ == Page::Profile) profilePage(r); else if (page_ == Page::Preset) presetPage(r); else if (page_ == Page::Import) importPage(r);
  else if (page_ == Page::Pause) pausePage(r); else if (page_ == Page::Settings) settingsPage(r); else if (page_ == Page::Rate) ratePage(r); else if (page_ == Page::Hello) helloPage(r); else if (page_ == Page::Changes) changesPage(r); else if (page_ == Page::Recap) recapPage(r); else if (page_ == Page::Assets) assetsPage(r); else if (page_ == Page::Needs) needsPage(r); else if (page_ == Page::Share) sharePage(r); else if (page_ == Page::Pick) pickPage(r);
  else if (page_ == Page::Confirm) {
    if (other_) {
      ui_.labelFit(confirmText_, W / 2, 300, r.w - 60, 18, INK, .5f); float x = W / 2 - 266;
      if (ui_.button("yes", {x, 350, 170, 36}, "Save", true)) { auto f = confirm_; page_ = Page::Levels; f(); } else if (ui_.button("no", {x + 181, 350, 170, 36}, "Don't save")) { auto f = other_; page_ = Page::Levels; f(); } else if (ui_.button("stay", {x + 362, 350, 170, 36}, "Stay")) page_ = asked_;
      return;
    }
    ui_.label(confirmText_, W / 2, 300, 18, INK, .5f);
    if (ui_.button("yes", {W / 2 - 170, 350, 160, 36}, "Yes", true)) { auto f = confirm_; page_ = Page::Levels; f(); } else if (ui_.button("no", {W / 2 + 10, 350, 160, 36}, "No")) page_ = asked_;
  }
}
void Editor::levelsPage(Rect r) {
  if (menuTabs(r, MenuTab::Mine)) return; const float x = r.x + 40, w = r.w - 80, line = r.y + 74; const bool editing = this->editing();
  if (ui_.button("tpc", {x, line, 110, 30}, "On this PC", !mineShown()) && mineShown()) goLevels(false); if (ui_.button("tshared", {x + 116, line, 130, 30}, "Shared online", mineShown()) && !mineShown()) goLevels(true);
  // From the right.
  float bx = x + w; auto next = [&](const char* id, const char* t, float wide, bool on = false) { bx -= wide; const Rect q{bx, line, wide, 30}; bx -= 8; return ui_.button(id, q, t, on); };
  if (next("new", "New level", 110, true)) { newName_.clear(); newHub_ = false; newUnder_.clear(); page_ = Page::New; return; }
  if (next("import", "Import", 76)) { importing_ = false; page_ = Page::Import; import_.look(folder_); return; } if (ui_.hover({bx + 8, line, 76, 30})) ui_.tip("Opens levels made with Ubi-Canvas or other modding tools");
  if (next("folder", "Show folder", 104)) openPath(store_.folder());
  if (editing && next("copyl", "Save as copy", 116)) { level_.name += " copy"; if (!level_.hub.empty()) level_.hub = newHubKey(); save(true); levels_ = store_.list(); }
  if (mineShown()) return onlineList(r, r.y + 118);
  discordButton(r);
  if (editing && ui_.button("game", {x, r.y + r.h - 54, 150, 28}, "Back to the game")) { auto go = [this] { backToGame(); }; if (dirty_) { confirmText_ = "Leave the open level without saving it?"; confirm_ = go; page_ = Page::Confirm; } else go(); return; }
  if (menuClose(r)) return;
  float y = r.y + 118;
  if (store_.hasAutosave() && !editing) { if (ui_.button("auto", {x, y, w, 30}, "Continue where you left off")) { Level l; if (store_.openAutosave(l)) { level_ = kept_ = l; forget(); chosen_.clear(); file_.clear(); dirty_ = true; page_ = Page::None; cam_ = {0, 5, 34}; startEditing(); return; } say("The last unsaved work cannot be opened", true); store_.clearAutosave(); } y += 38; }
  if (levels_.empty()) { ui_.label("No levels yet. Make your first one!", r.x + r.w / 2, y + 60, 17, INK, .5f); return; }
  ui_.scroll("levels", {x, y, w, r.y + r.h - 70 - y}, [&](float t) {
    float t0 = t; for (auto& [k, sub] : nested()) { const auto row0 = std::pair(t, 0); t += 40; [[maybe_unused]] const float next = t; t = row0.first; struct Step { float& t; ~Step() { t += 40; } } step{t};
      auto& e = levels_[k]; if (t < r.y || t > r.y + r.h) continue; std::string id = std::to_string(k); FILETIME ft{DWORD(e.time), DWORD(e.time >> 32)}, lt; SYSTEMTIME st; FileTimeToLocalFileTime(&ft, &lt); FileTimeToSystemTime(&lt, &st); char d[40]; snprintf(d, 40, "%d-%02d-%02d %02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
      auto row = ui_.row("levels", t); float lit = ui_.glow("lv" + e.name, ui_.hover({x, t, w - 14, 36})); gfx_.fill({x * ui_.s, t * ui_.s, (w - 14) * ui_.s, 36 * ui_.s}, fade(0xff406fb4, .2f * lit));
      const float in = sub ? 30 : 0; if (sub) gfx_.fill({(x + 16) * ui_.s, (t + 4) * ui_.s, 3 * ui_.s, 28 * ui_.s}, fade(0xff7a5030, .5f)); ui_.labelFit(e.name, x + 10 + in + 5 * lit, t + 18, 330 - in - (e.hub.empty() ? 0.f : 96.f), 16, INK); if (e.hub.empty()) ui_.label(d, x + 352, t + 18, 13, 0xff7a5030);
      else { int n = 0; for (auto& o : levels_) n += o.under == e.hub; const bool shut = shut_.count(e.hub); if (ui_.button("fold" + id, {x + 252, t + 3, 96, 30}, amount(n, "level", "levels"), !shut && n, n > 0)) { if (shut) shut_.erase(e.hub); else shut_.insert(e.hub); break; } if (ui_.hover({x + 252, t + 3, 96, 30})) ui_.tip(!n ? "A hub without levels yet" : shut ? "A hub. Click to see the levels under it" : "A hub. Click to put its levels away");
        if (ui_.button("addsub" + id, {x + 354, t + 3, 116, 30}, "+ Add level")) { newName_.clear(); newHub_ = false; newUnder_ = e.hub; newUnderName_ = e.name; page_ = Page::New; break; } if (ui_.hover({x + 354, t + 3, 116, 30})) ui_.tip("Makes a new level under this hub"); }
      auto file = e.file; if (ui_.button("open" + id, {x + w - 200, t + 3, 90, 30}, "Edit", file == file_)) { auto go = [this, file] { openLevel(file); }; if (editing && dirty_) { confirmText_ = "Leave the open level without saving it?"; confirm_ = go; page_ = Page::Confirm; } else go(); break; }
      if (ui_.button("rm" + id, {x + w - 104, t + 3, 86, 30}, "Delete")) { confirmText_ = "Move \"" + e.name + "\" to the recycle bin?"; confirm_ = [this, file] { if (!store_.remove(file)) say("Could not delete it", true); if (file == file_) { file_.clear(); dirty_ = false; unsaved_ = 0; } levels_ = store_.list(); }; page_ = Page::Confirm; break; }
    }
    return t - t0;
  });
}
void Editor::newPage(Rect r) {
  float x = r.x + 40, w = r.w - 80; ui_.label("New level", r.x + r.w / 2, r.y + 42, 24, INK, .5f);
  ui_.label("Name", x, r.y + 86, 15); ui_.textField("newname", {x + 70, r.y + 72, 380, 28}, newName_, newHub_ ? "My hub" : "My level"); if (!newUnder_.empty()) ui_.labelFit("Under \"" + newUnderName_ + "\"", x + 466, r.y + 86, w - 466, 15, 0xff7a5030); else { ui_.checkbox("newhub", {x + 466, r.y + 74, w - 466, 24}, "Make it a hub", newHub_); if (ui_.hover({x + 466, r.y + 74, w - 466, 24})) ui_.tip("A place with paintings that lead to other levels of yours. It only needs a Start and an exit, and nobody has to finish it"); }
  ui_.label("Look (you can change everything later)", x, r.y + 126, 15);
  if (picturesMissing()) { if (ui_.button("pics", {r.x + r.w - 50 - 150, r.y + 109, 150, 28}, "Show pictures")) wantPictures_ = true; if (ui_.hover({r.x + r.w - 200, r.y + 109, 150, 28})) ui_.tip("Photographs the looks in your own game. Takes up to four minutes, once"); }
  for (int k = 0; k < int(std::size(THEMES)); k++) {
    Rect q{x + float(k % 3) * (w / 3), r.y + 146 + float(k / 3) * 88, w / 3 - 10, 78}; if (tile("th" + std::to_string(k), q, THEMES[k].name, THEMES[k].sky, lookPicture(k), theme_ == k)) theme_ = k;
  }
  if (ui_.button("create", {r.x + r.w / 2 - 170, r.y + r.h - 66, 160, 38}, "Create", true)) { auto go = [this] { newLevel(theme_, newName_.empty() && newHub_ ? "My hub" : newName_); if (newHub_) level_.hub = newHubKey(), roomFor(0); level_.under = newUnder_; kept_ = level_; }; if (stage_->state() == Stage::Editing && dirty_) { confirmText_ = "Leave the open level without saving it?"; confirm_ = go; page_ = Page::Confirm; } else go(); return; }
  if (ui_.button("cancel", {r.x + r.w / 2 + 10, r.y + r.h - 66, 160, 38}, "Cancel")) page_ = Page::Levels;
}
bool Editor::tile(const std::string& id, Rect q, const char* name, uint32_t colour, const Texture* t, bool on) {
  bool over = ui_.hover(q); float lit = ui_.glow(id, over || on); const Rect in = q; ui_.grow(q, 1 + .045f * lit); auto fill = [&](Rect b, uint32_t c) { gfx_.fill({b.x * ui_.s, b.y * ui_.s, b.w * ui_.s, b.h * ui_.s}, c); };
  fill({in.x - 3, in.y - 3, in.w + 6, in.h + 6}, on ? 0xffe2742a : over ? GOLD : 0xff7a4d22); fill(in, colour);
  const bool small = in.w < 150; const float bar = small ? 22 : 26, ph = small ? in.h - bar : in.h; // on a small one the name stands below the picture
  if (t) { const float k = std::min(t->w / in.w, t->h / ph), cw = in.w * k, ch = ph * k; gfx_.image(*t, {in.x * ui_.s, in.y * ui_.s, in.w * ui_.s, ph * ui_.s}, {(t->w - cw) / 2, (t->h - ch) / 2, cw, ch}); }
  fill({in.x, in.y + in.h - bar, in.w, bar}, small ? 0xff14233c : 0xb014233c); ui_.label(name, in.x + in.w / 2, in.y + in.h - bar / 2, small ? 13 : 15, WHITE, .5f); gfx_.pop(); return over && ui_.in.pressed;
}
void Editor::recapPage(Rect r) {
  const float x = r.x + 40, step = (r.w - 80 + 10) / 6; float y = r.y + 70; ui_.label("Behind the score screen", r.x + r.w / 2, r.y + 40, 22, INK, .5f); int at = 0;
  if (recapsMissing()) { const Rect b{r.x + r.w - 40 - 130, r.y + 28, 130, 28}; if (ui_.button("recappics", b, "Show pictures")) wantRecaps_ = true; if (ui_.hover(b)) ui_.tip("Photographs them in your own game. Takes less than a minute, once"); }
  auto put = [&](const char* id, const char* name, const Texture* t) { Rect q{x + float(at % 6) * step, y + float(at / 6) * 94, step - 10, 84}; at++; if (tile("rc" + std::string(id), q, name, *id ? 0xff2c4468 : 0xff05070a, t, level_.recap == id) && level_.recap != id) { level_.recap = id; ui_.noise(Sound::Place); } };
  auto part = [&](const char* t) { if (at) y += float((at + 5) / 6) * 94; at = 0; ui_.label(t, x, y + 10, 15, 0xff7a5030); y += 24; };
  part("Rayman Legends"); put("", "Plain dark", nullptr); bool old = false; for (int k = 0; k < int(std::size(RECAPS)); k++) { if (RECAPS[k].origins && !old) old = true, part("Back to Origins"); put(RECAPS[k].id, RECAPS[k].name, recapPicture(k)); }
  if (ui_.button("recapdone", {r.x + r.w / 2 - 70, r.y + r.h - 56, 140, 34}, "Done", true)) page_ = Page::Level;
}
void Editor::moodPage(Rect r) {
  float x = r.x + 22, w = r.w - 50; Mood& m = level_.mood; ui_.label("Mood", r.x + r.w / 2, r.y + 34, 20, INK, .5f);
  ui_.scroll("mood", {x - 6, r.y + 54, r.w - 32, r.h - 74}, [&](float y) {
    float y0 = y; auto head = [&](const char* t) { ui_.label(t, x, y + 10, 15); y += 22; };
    head("Music"); pickSong("song", x, y, w, level_.music, "None", bridge::musicMuted() ? "Music is off in the game's own options, so you will not hear it" : "Starts when you play the level");
    head("Sky"); ui_.colour("sky", {x, y, w, 28}, m.sky); y += 38; head("Light");
    { static const char* PART[] = {"Background", "Middle", "Foreground"}; static const char* WHERE[] = {"What lies deeper than -0.9: walls behind, far scenery and what is set to Behind", "Where the players are: everything from depth -0.9 to 0.9", "What lies nearer than depth 0.9, such as what is set to In front"};
      const float wide = (w - 8) / 3; for (int k = 0; k < 3; k++) { Rect q{x + float(k) * (wide + 4), y, wide, 26}; if (ui_.button("lit" + std::to_string(k), q, PART[k], lit_ == k)) lit_ = k; if (ui_.hover(q)) ui_.tip(WHERE[k]); } y += 34;
      uint32_t &a = lit_ == 0 ? m.light : lit_ == 1 ? m.midLight : m.foreLight, &b = lit_ == 0 ? m.back : lit_ == 1 ? m.midBack : m.foreBack; const std::string id = std::to_string(lit_);
      ui_.label("From the front (middle grey is normal)", x, y + 8, 13); y += 19; ui_.colour("light" + id, {x, y, w, 28}, a); y += 34; ui_.label("From behind, on the edges (black is none)", x, y + 8, 13); y += 19; ui_.colour("back" + id, {x, y, w, 28}, b); y += 36;
      const bool plain = (a | 0xff000000) == Mood::PLAIN && (b | 0xff000000) == Mood::NONE; Rect q{x, y, (w - 6) / 2, 26}, all{x + (w + 6) / 2, y, (w - 6) / 2, 26};
      if (ui_.button("litno", q, "Normal light", false, !plain)) a = Mood::PLAIN, b = Mood::NONE; if (ui_.button("litall", all, "Use for all three")) { const uint32_t f = a, g = b; m.light = m.midLight = m.foreLight = f; m.back = m.midBack = m.foreBack = g; } y += 38; }
    head("Picture"); auto one = [&](const char* id, const char* t, const char* tip, float& v, float lo, float hi, float normal, float times, const char* format) {
      char b[24]; snprintf(b, 24, format, double(v * times)); ui_.label(t, x, y + 12, 13); ui_.slider(id, {x + 80, y, w - 80 - 62, 24}, v, lo, hi); ui_.label(b, x + w - 21, y + 12, 12, INK, 1); if (ui_.hover({x, y, w - 20, 24})) ui_.tip(tip); if (v != normal && undone(id, x + w - 18, y)) v = normal; y += 28; };
    one("glow", "Glow", "Bright objects shine. Normally 0%", m.glow, 0, 2, 0, 100, "%.0f%%"); one("sat", "Colour", "0% is black and white, 100% is normal, 200% is very colourful", m.saturation, 0, 2, 1, 100, "%.0f%%"); one("con", "Contrast", "More makes dark darker and light lighter. Normally 0%", m.contrast, -1, 1, 0, 100, "%.0f%%");
    one("bri", "Brightness", "Lighter or darker, everything at once. Normally 0%", m.brightness, -1, 1, 0, 100, "%.0f%%"); one("blur", "Blur", "Like glasses that do not fit. In dots on the screen, normally 0", m.blur, 0, 16, 0, 1, "%.0f");
    ui_.checkbox("tv", {x, y, w, 24}, "Old television", m.oldTv); y += 26; ui_.checkbox("noise", {x, y, w, 24}, "Film grain", m.noise); y += 26; ui_.checkbox("fish", {x, y, w, 24}, "Fisheye", m.fisheye); y += 26; ui_.checkbox("neg", {x, y, w, 24}, "Negative", m.negative); y += 26; ui_.checkbox("mos", {x, y, w, 24}, "Big pixels", m.mosaic); y += 32;
    if (ui_.button("mreset", {x, y, w, 28}, "All of it back to normal")) m = Mood{}; if (ui_.hover({x, y, w, 28})) ui_.tip("Sky, light and picture. The music stays"); y += 40; return y - y0;
  });
}
void Editor::helpPage(Rect r) {
  static const char* L[][2] = {{"F2", "switch between editing and playing"}, {"F5 / P", "play from the start / from the cursor"}, {"Right or middle drag, WASD", "move the view"}, {"Wheel", "zoom"}, {"C", "3D view: right drag looks around, WASD, E and Q fly"}, {"F / Home / End", "see it all or go to the selection / start / exit"},
    {"Click, Shift click, drag", "select, add to the selection, select in a box"}, {"Click again", "reach what lies beneath"}, {"X held", "click locked objects too"}, {"Alt drag, Ctrl+D", "make a copy; Ctrl+D again repeats the distance"}, {"Arrows, Shift or Alt", "nudge, further or finer"}, {"Q E, + -, H, PgUp PgDn", "turn, resize, mirror, depth"},
    {"M", "next kind of handles: normal, move, rotate, scale"}, {"T", "drop onto the ground below"}, {"K", "select all of the same kind"}, {"I", "pick up the object under the mouse to place more of it"}, {", and .", "previous and next picture of scenery"}, {"1 2 3, N, Shift+N", "hide what is behind, at, in front; the selection; show all"}, {"O", "list everything in the level"}, {"B", "draw ground in the last style"}, {"Double click an edge", "add a point to ground"}, {"L", "link: what should this set off?"}, {"U", "attach: what should this go along with?"}, {"Ctrl+Z / Ctrl+Y", "undo / redo"}, {"Ctrl+C X V", "copy, cut, paste, also between levels"}, {"Ctrl+G / Ctrl+Shift+G", "group / ungroup"}, {"R held", "see how far a jump goes from the mouse"}, {"J", "show or hide the way you took in the last test"}, {"Ctrl held", "place freely, off the grid"}, {"Ctrl+S / Ctrl+F", "save / search every object"}, {"Drag a number", "change it; click it to type"}};
  ui_.label("Mouse and keys", r.x + r.w / 2, r.y + 40, 22, INK, .5f); float y = r.y + 72; for (auto& l : L) { auto row = ui_.row("help", y); ui_.label(l[0], r.x + 300, y, 14, 0xff1c4a90, 1); ui_.label(l[1], r.x + 316, y, 14); y += std::min(24.5f, (r.h - 72 - 62) / float(std::size(L))); }
  ui_.label("Version " EDITOR_VERSION, r.x + r.w - 50, r.y + r.h - 39, 13, 0xff7a5030, 1);
  bool on = !settings_.find("sounds") || settings_["sounds"].truthy(); if (ui_.checkbox("sounds", {r.x + 50, r.y + r.h - 51, 150, 24}, "Editor sounds", on)) { settings_.at("sounds") = on; store_.saveSettings(settings_); if (on) { sounds_.volume = bridge::effectsVolume(); ui_.noise(Sound::Place); } }
  if (ui_.button("close", {r.x + r.w / 2 - 70, r.y + r.h - 56, 140, 34}, "Close")) page_ = Page::None;
}
void Editor::levelPage(Rect r) {
  float x = r.x + 50, w = r.w - 100, y = r.y + 76; ui_.label("About this level", r.x + r.w / 2, r.y + 40, 22, INK, .5f);
  auto line = [&](const char* id, const char* t, std::string& v, const char* hint, size_t max) { ui_.label(t, x, y + 14, 15); ui_.textField(id, {x + 110, y, w - 110, 28}, v, hint, max); y += 38; };
  bool gone = false, fine = false; const Rect all{x, y, w + 16, r.y + r.h - 92 - y}; ui_.scroll("about", all, [&](float top) { y = top; // everything but the buttons, which stay at the bottom
  line("lname", "Name", level_.name, "My level", 60); line("labout", "About", level_.about, "What is it like?", 300); hubRow(x, y, w); const bool hub = !level_.hub.empty(); Goals& g = level_.goals; float at = 0; if (!hub) {
  ui_.label("Difficulty", x, y + 12, 15); if (int k = skulls("lhard", x + 110, y + 12, 24, level_.hard)) level_.hard = level_.hard == k ? 0 : k; ui_.label(level_.hard ? "Your guess, until a few players have voted" : "How hard is it? Players who finish it vote later", x + 256, y + 12, 14, 0xff7a5030); y += 36;
  ui_.label("Lums for", x, y + 12, 15); at = x + 110; int* cup[] = {&g.bronze, &g.silver, &g.gold}; static constexpr const char* CUPS[] = {"bronze", "silver", "gold"};
  for (int k = 0; k < 3; k++) { ui_.label(CUPS[k], at, y + 12, 14, 0xff7a5030); float v = float(*cup[k]); if (ui_.number(std::string("cup") + CUPS[k], {at + 50, y, 66, 24}, v, 5, float(k + 1), 99997.f + float(k), "%.0f")) { *cup[k] = int(std::lround(v)); if (k == 2 && g.silver >= g.gold) { g.silver = std::max(2, g.gold / 2); g.bronze = g.gold / 4; } if (k == 1 && g.bronze >= g.silver) g.bronze = g.silver / 2; g.tidy(); } if (ui_.hover({at, y, 116, 24})) ui_.tip("How many lums this cup takes on the score screen"); at += 134; }
  if (g.cups() && ui_.button("cupsback", {at, y, 90, 24}, "Normal")) { Goals was = g; g = Goals{}; g.teensies = was.teensies; g.murphy = was.murphy; g.critters = was.critters; } y += 34;
  ui_.label("Teensies", x, y + 12, 15); at = x + 110; static constexpr struct { int room; const char *text, *tip; } ROOMS[] = {{10, "Out of 10", "The big counter, like in most levels of the game"}, {3, "Out of 3", "The small counter, like in the short levels of the game"}, {0, "None", "No Teensy counter at all, also not in the pause menu"}};
  for (auto& o : ROOMS) { if (ui_.button("room" + std::to_string(o.room), {at, y, 100, 24}, o.text, g.teensies == o.room)) roomFor(o.room); if (ui_.hover({at, y, 100, 24})) ui_.tip(o.tip); at += 108; }
  { float v = float(g.teensies); ui_.label("or", at + 2, y + 12, 14, 0xff7a5030); if (ui_.number("roomown", {at + 24, y, 60, 24}, v, .1f, 0, 999, "%.0f")) roomFor(int(std::lround(v))); if (ui_.hover({at, y, 84, 24})) ui_.tip("Any other number. Then a Teensy with the count shows instead of the game's counter"); at += 92; }
  const int cages = teensies(), fit = g.teensies; ui_.label(!fit ? cages ? std::to_string(cages) + " placed, not counted" : "" : !cages ? "None placed yet" : cages > fit ? std::to_string(cages) + " placed, more than fit" : std::to_string(cages) + " placed", at + 6, y + 12, 14, fit && cages > fit ? 0xffa02818 : 0xff7a5030); y += 34; }
  if (!hub) { const Recap* k = recapOf(level_.recap.c_str()); ui_.label("Score screen", x, y + 12, 15); const Rect b{x + 110, y, 208, 24}; if (ui_.button("recap", b, k ? std::string(k->name) + (k->origins ? " (Origins)" : "") : "Plain dark", k != nullptr)) page_ = Page::Recap; if (ui_.hover(b)) ui_.tip("What players see behind their lums and cups at the end"); y += 34; }
  ui_.checkbox("remix", {x, y, 220, 24}, "Others can remix this", level_.remix); if (ui_.hover({x, y, 220, 24})) ui_.tip("Once shared, anyone can open a copy in their editor. When off, they can only play it. Counts from the next time you share"); y += 32;
  int ground = 0, objects = 0, moving = 0, links = 0, locked = 0; for (auto& i : level_.items) { (i.ground ? ground : objects)++; moving += i.motion.kind != 0; links += int(i.links.size()); locked += i.locked; }
  char t[160]; snprintf(t, 160, "%d ground pieces, %d objects, %d moving, %d links", ground, objects, moving, links); ui_.label(t, x, y + 16, 15); y += 40;
  ui_.label("Check-up", x, y + 10, 17); y += 30; auto p = problems(); fine = p.empty(); if (fine) ui_.label(hub ? "Ready to share. A hub needs no finish" : level_.proven() ? "Ready to share. You finished it in " + clock(level_.time) : "Ready to play. Finish it from the start (F5) and you can share it", x + 10, y + 10, 15, level_.shareable() ? 0xff287a30 : 0xff1c4a90), y += 26; for (auto& q : p) { ui_.label(q, x + 10, y + 10, 15, 0xffa02818); y += 24; }
  const int room = 8;
  if (!doubts_.empty()) {
    snprintf(t, 160, int(doubts_.size()) > room ? "Worth a look (%d of %d). Click one to go there" : "Worth a look. Click one to go there", room, int(doubts_.size())); ui_.label(t, x, y + 14, 15); y += 28;
    for (int k = 0; k < room && k < int(doubts_.size()); k++, y += 28) if (ui_.button("doubt" + std::to_string(k), {x + 10, y, w - 10, 24}, doubts_[k].text)) if (const Item* i = level_.find(doubts_[k].id)) { page_ = Page::None; select(i->id, false); look(bounds(*i)); gone = true; return y - top; }
    y += 8;
  }
  if (locked) { snprintf(t, 160, "Unlock all %d locked objects", locked); if (ui_.button("unlock", {x, y + 10, 260, 30}, t)) for (auto& i : level_.items) i.locked = false; y += 52; }
  if (!older_.empty()) { olderRows(x, y, w); y += 64; } gone = page_ == Page::None; return y - top; }); if (gone) return;
  if (fine && level_.shareable()) ui_.label((who_.empty() ? "" : "Shared as " + who_ + ". ") + "Its picture will be the view behind this page. Move the view first if you like another", r.x + r.w / 2, r.y + r.h - 76, 14, 0xff7a5030, .5f);
  if (ui_.button("share", {r.x + r.w / 2 - 230, r.y + r.h - 56, 190, 34}, level_.online.empty() ? "Share online" : "Share the new version", true, !online_.busy() && !sharing_ && fine && level_.shareable())) share();
  if (const Rect b{r.x + r.w / 2 + 200, r.y + r.h - 56, 140, 34}; !level_.online.empty() && (level_.author.empty() || level_.author == who_)) { if (ui_.button("retake", b, "Retake picture", false, !online_.busy() && !sharing_)) return retakeHere(); if (ui_.hover(b)) ui_.tip("Choose a new picture for the level that is online. Nothing else about it changes"); }
  if (ui_.button("close", {r.x + r.w / 2 + 40, r.y + r.h - 56, 140, 34}, "Close")) page_ = Page::None;
}

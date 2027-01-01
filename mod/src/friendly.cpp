// The rows of the properties panel that every kind of thing shares, and the game settings behind them.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>
#include "cook.h"
#include "editor.h"
#include "friendly.h"
#include "share.h"

namespace {
constexpr float ROUND = 6.2831853f;
constexpr uint32_t CHANGED = 0xff1c4a90, SOFT = 0xff7a5030, WARN = 0xffa02818;
bool contains(const std::string& a, const std::string& b) { return std::search(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) { return tolower(uint8_t(x)) == tolower(uint8_t(y)); }) != a.end(); }
bool listed(const char* list, const std::string& name) { return ("|" + std::string(list) + "|").find("|" + name + "|") != std::string::npos; }
/** "lookAtOffset" -> "Look at offset". */
std::string words(const std::string& k) { std::string o; for (size_t i = 0; i < k.size(); i++) { char c = k[i]; if (c == '_') { o += ' '; continue; } if (i && isupper(uint8_t(c)) && !isupper(uint8_t(k[i - 1]))) o += ' '; o += i ? char(tolower(uint8_t(c))) : char(toupper(uint8_t(c))); } return o; }
/** Whether a number of the game with this name is an angle. The game keeps those in radians, but for a few that are far too big for it. */
bool isAngle(const std::string& path, float normal) {
  std::string k = path.substr(path.rfind('/') + 1); if (!k.empty() && isdigit(uint8_t(k[0]))) { const size_t end = path.rfind('/'), from = path.rfind('/', end - 1) + 1; k = path.substr(from, end - from); }
  if (std::fabs(normal) > ROUND * 1.01f) return false; if (contains(path, "gyroData/")) return k == "speed" || k == "accel" || k == "decel"; if (!contains(k, "angle")) return false;
  for (const char* on : {"use", "apply", "can", "reset", "lock", "limitAngle", "constraintLimit", "change", "waitSpecificAngle", "always", "updates", "minMax"}) if (k.rfind(on, 0) == 0 && k != "waitSpecificAngleRange") return false; // switches
  for (const char* no : {"multiplier", "smooth", "cosAngle", "sinAngle", "coeff", "reduction", "angleStiff", "angleDamp", "correction", "frequency", "weightTo", "angleUsed", "angleSpeed"}) if (contains(k, no)) return false;
  return k != "kAngle" && k != "dAngle" && k != "forceAngle";
}
struct Raw { std::string path, group, name; const Value* v; };
/** Every number and switch in `v`, with the names it is found under. */
void flatten(const Value& v, const std::string& path, const std::string& group, const std::string& name, std::vector<Raw>& out, int depth = 0, size_t room = 400) {
  if (v.isNumber() || v.type() == Value::Bool) { if (std::fabs(v.num()) < 1e9) out.push_back({path, group, name, &v}); return; }
  if (depth > 6 || out.size() > room) return;
  size_t n = 0; if (v.isArray()) for (auto& x : v.items()) { n++; if (x.isNumber()) flatten(x, path + "/" + std::to_string(n - 1), group, name + " " + std::to_string(n), out, depth + 1, room); else flatten(x, path + "/" + std::to_string(n - 1), group + ", " + name + " " + std::to_string(n), "", out, depth + 1, room); }
  for (auto& [k, x] : v.members()) if (k[0] != '$' && k != "Children") flatten(x, path + "/" + k, name.empty() ? group : group + ", " + name, words(k), out, depth + 1, room);
}
float shown(const Friendly& f, float v) { return f.show == Friendly::Turned ? (v ? -v : 0) : f.show == Friendly::Beat ? (v ? ROUND / std::fabs(v) : 0) : f.show == Friendly::Degrees ? v * 360 / ROUND : f.show == Friendly::Percent ? v * 100 : f.show == Friendly::Half ? v * 2 : v; }
float stored(const Friendly& f, float v) { if (f.none && f.off < 0 && v < 1) return f.off; return f.show == Friendly::Whole ? std::round(v) : f.show == Friendly::Turned ? (v ? -v : 0) : f.show == Friendly::Beat ? ROUND / std::max(v, .01f) : f.show == Friendly::Degrees ? v * ROUND / 360 : f.show == Friendly::Percent ? v / 100 : f.show == Friendly::Half ? v / 2 : v; }
}

std::string Editor::placeOf(const Item& i, const std::string& path) {
  const Value* e = catalog_.example(i.ref); if (!e) return "";
  auto ok = [&](const std::string& p) { const Value* v = catalog_.stock(i.ref, p); return v && (v->isNumber() || v->type() == Value::Bool); };
  if (ok(path)) return path;
  if (path.rfind("~f3259b14/", 0) == 0) if (std::string p = "~5e4bcf60" + path.substr(9); ok(p)) return p;
  if (path.rfind("8ddacc87/", 0) == 0) for (const char* part : {"42014318", "aeae137a", "b5aa3b09"}) if (std::string p = part + path.substr(8); ok(p)) return p; // the red fish, a few shooters, the anglerfish
  return "";
}
float Editor::valueOf(const Item& i, const std::string& path) {
  std::string p = placeOf(i, path); if (p.empty()) return 0; if (const Value* s = i.setting(p)) return s->f(); return catalog_.stock(i.ref, p)->f();
}
bool Editor::triggered(int id) const { const Item* i = level_.find(id); if (i && i->motion.whole) { const auto all = level_.crew(*i); for (auto& k : level_.items) for (int l : k.links) if (std::find(all.begin(), all.end(), l) != all.end()) return true; return false; } for (auto& k : level_.items) for (int l : k.links) if (l == id) return true; return false; }

bool Editor::undone(const std::string& id, float x, float y) { Rect r{x, y + 3, 18, 18}; bool hit = ui_.iconButton("undo/" + id, r, Icon::Reset); if (ui_.hover(r)) ui_.tip("Back to normal"); return hit; }
int Editor::amount(const std::string& id, const std::string& name, const std::string& tip, float x, float& y, float w, float& v, float per, float lo, float hi, const char* format, bool changed) {
  ui_.labelFit(name, x, y + 12, w - (changed ? 110.f : 90.f), 13, changed ? CHANGED : INK); if (!tip.empty() && ui_.hover({x, y, w, 24})) ui_.tip(tip);
  int hit = ui_.number(id, {x + w - 86, y, 86, 24}, v, per, lo, hi, format); if (changed && undone(id, x + w - 108, y)) hit = 2; y += 28; return hit;
}
bool Editor::field(Item& i, const char* path, const char* name, const char* tip, float x, float& y, float w, float per, float lo, float hi, const char* format) {
  std::string p = placeOf(i, path); if (p.empty()) return false; float v = valueOf(i, p);
  int c = amount("f/" + p, name, tip, x, y, w, v, per, lo, hi, format, i.setting(p)); if (c == 1) i.set(p, v); if (c == 2) unset(i, p); return c;
}
int Editor::choose(const std::string& id, float x, float& y, float w, std::initializer_list<const char*> names, int now, const char* tip) {
  float n = float(names.size()), q = (w - 4 * (n - 1)) / n; int k = 0, hit = -1;
  for (auto* t : names) { if (ui_.button(id + t, {x + float(k) * (q + 4), y, q, 24}, t, k == now)) hit = k; k++; } if (tip && ui_.hover({x, y, w, 24})) ui_.tip(tip); y += 30; return hit;
}
void Editor::depthButtons(float& z, float x, float& y, float w) {
  int now = z < -.005f ? 0 : z > .005f ? 2 : 1, hit = choose("dp", x, y, w, {"Behind", "Players", "In front"}, now, "Behind the players, level with them, or in front of them. The number says how far");
  if (hit >= 0 && hit != now) z = float(hit - 1);
}

void Editor::inspectBehaviour(Item& i, float x, float& y, float w) {
  bool settle = false;
  const Entry* e = catalog_.find(i.ref); bool any = false;
  if (e && !i.ground && Cook::post(e->file)) {
    if (bool tied = !i.setting(Cook::FREE); ui_.checkbox("tied", {x, y, w, 24}, "A Teensy is tied to it", tied)) { if (tied) { unset(i, Cook::FREE); numberTeensies({i.id}); } else i.set(Cook::FREE, 1); }
    if (ui_.hover({x, y, w, 24})) ui_.tip("Breaking the post frees the Teensy, which counts like any other. Off: it is only a post"); y += 32; any = true;
  }
  if (e && !i.ground && Cook::cheer(e->file)) {
    ui_.label("What it does", x, y + 10, 15); y += 24; any = true; const Value* s = i.setting(Cook::CHEER_LUMS); const int n = s ? s->i() : Cook::CHEER_STOCK; static int before = Cook::CHEER_STOCK; if (n > 0) before = n;
    if (bool on = n > 0; ui_.checkbox("cheerlums", {x, y, w, 24}, "Gives lums", on)) { if (!on) i.set(Cook::CHEER_LUMS, 0); else if (before == Cook::CHEER_STOCK) unset(i, Cook::CHEER_LUMS); else i.set(Cook::CHEER_LUMS, before); } if (ui_.hover({x, y, w, 24})) ui_.tip("The players get lums while they cheer. They count for the cups"); y += 28;
    if (n > 0) { float v = float(n); const int c = amount("cheern", "How many", "Normally 25", x, y, w, v, .05f, 1, float(Cook::CHEER_MOST), "%.0f", s); if (c == 1) { const int to = std::clamp(int(std::lround(v)), 1, Cook::CHEER_MOST); if (to != n) i.set(Cook::CHEER_LUMS, to); } if (c == 2) unset(i, Cook::CHEER_LUMS); }
    if (bool on = i.setting(Cook::CHEER_ENDS) != nullptr; ui_.checkbox("cheerends", {x, y, w, 24}, "Ends the level", on)) { if (on) i.set(Cook::CHEER_ENDS, 1); else unset(i, Cook::CHEER_ENDS); } if (ui_.hover({x, y, w, 24})) ui_.tip("On: the level is finished after they cheered. Off: they go on playing"); y += 28;
    if (!triggered(i.id)) { ui_.label("Link a chest or a trigger to it (L)", x, y + 4, 12, WARN); y += 20; }
  }
  if (level_.goals.framed() && holdsTeensy(i)) { ui_.label("Teensy", x, y + 10, 15); y += 24; teensyRow(i, x, y, w); y += 4; }
  if (holdsTeensy(i)) {
    static const std::vector<std::pair<int, const char*>> WHO{{0, "Teensy"}, {1, "Baby"}, {2, "Jester"}, {3, "Princess"}, {4, "Prince"}, {5, "Queen"}, {6, "King"}};
    const Value *own = i.setting(Cook::LOOK), *has = Cook::peek(*catalog_.example(i.ref), Cook::LOOK); ui_.label("Who it is", x, y + 10, 13, own ? CHANGED : INK); y += 22;
    if (int k = pickRow("teensylook", x, y, w, WHO, own ? own->i() : has ? has->i() : 5, "The Teensy that waits here"); k >= 0) i.set(Cook::LOOK, Value(k)); y += 4;
    static const std::vector<std::pair<int, const char*>> WEAR{{1, "Yellow, as in the jungle"}, {2, "Orange, as in the food world"}, {3, "Green, as in the music world"}, {4, "Blue, as in the mountains"}, {5, "Purple, as in the ocean"}};
    ui_.label("Clothes", x, y + 10, 13, i.setting(Cook::CLOTHES) ? CHANGED : INK); y += 22; if (int k = pickRow("teensywear", x, y, w, WEAR, cook_ ? cook_->clothes(i) : 2, "The colour of its clothes. In the game every world has its own"); k > 0) i.set(Cook::CLOTHES, Value(k)); y += 4;
  }
  if (e && !placeOf(i, "35f701e3/actorSpawnType").empty()) {
    static constexpr struct { const char *name, *dir, *file; int type; } INSIDE[] = {{"A turnip with a heart", "world/common/enemy/turnipheart/", "turnipheart.act", 0}, {"A turnip", "world/common/enemy/turnip/", "turnip.act", 1}, {"A lum cage", "world/common/enemy/lumscage/", "lumscage.act", 2}, {"A Lividstone", "world/common/enemy/jacquouille/basicjacquouille/", "basicjacquouille_drag.act", 0}, {"A skeleton", "world/food/common/enemy/mexicanskeleton/", "mexicanskeleton_drag.act", 0}, {"A janod", "world/music/common/enemy/musicjanod/", "musicjanod_drag.act", 0}, {"A minotaur", "world/mountain/common/enemy/minotaur/", "minotaur_grab.act", 0}};
    static const std::vector<std::pair<int, const char*>> ROWS = [] { std::vector<std::pair<int, const char*>> r; for (auto& p : INSIDE) r.push_back({int(r.size()), p.name}); return r; }(), MORE = [] { auto r = ROWS; r.push_back({int(r.size()), "A Teensy"}); return r; }(); const bool plant = Cook::plant(e->file); const int teensy = int(ROWS.size());
    const std::string at = "35f701e3/actorSpawnedPath/"; auto text = [&](const std::string& p) { const Value* v = i.setting(p); if (!v) v = Cook::peek(*catalog_.example(i.ref), p); return v ? v->str() : std::string(); };
    int now = -1; for (auto& r : ROWS) if (text(at + "file") == INSIDE[r.first].file) now = r.first; if (plant && i.setting(Cook::IN_PLANT)) now = teensy; ui_.label("What is inside", x, y + 10, 13, i.setting(at + "file") || now == teensy ? CHANGED : INK); y += 22;
    if (int k = pickRow("inside", x, y, w, plant ? MORE : ROWS, now, plant ? "What comes out when players ground pound next to it" : "What players pull out when they hit it"); k == teensy) { if (!level_.hub.empty()) say("A hub cannot have Teensies"); else if (now != teensy) { i.set(Cook::IN_PLANT, 1); numberTeensies({i.id}); } } else if (k >= 0) { unset(i, Cook::IN_PLANT); unset(i, Cook::PLACE); unset(i, Cook::LOOK); unset(i, Cook::CLOTHES); i.set(at + "dir", Value(INSIDE[k].dir)); i.set(at + "file", Value(INSIDE[k].file)); i.set("35f701e3/actorSpawnType", Value(INSIDE[k].type)); } y += 4;
  }
  for (auto& f : FRIENDLY) {
    std::string p = placeOf(i, f.path); if (p.empty()) continue; const Value* s = i.setting(p); if (f.only && !strcmp(f.only, "Dark Rayman") && i.setting(Cook::LEAVES)) continue;
    const bool growth = !strncmp(f.path, GROW, strlen(GROW)); // every kind of root has these, also those of the long list
    if (f.only && !s && !(e && (listed(f.only, e->name) || (growth && !e->tested() && e->file.find("root", e->file.rfind('/') + 1) != std::string::npos)))) continue;
    if (f.needs && (f.is ? int(valueOf(i, f.needs)) != f.is : valueOf(i, f.needs) <= 0)) continue;
    if (!any) { any = true; ui_.label(!e || !e->family ? "What it does" : strcmp(e->family, "Dark Rayman") ? "How often" : "How he follows", x, y + 10, 15); y += 24; }
    const std::string same = !strcmp(f.path, GROW "retractSpeed") ? placeOf(i, GROW "useSameSpeed") : std::string(); const bool shared = !same.empty() && valueOf(i, same) != 0; // the game then only looks at how fast it grows
    float was = valueOf(i, shared ? placeOf(i, GROW "growSpeed") : p), v = shown(f, was);
    Chain c; bool grows = (!strcmp(f.path, "7a3f8663/nbLumsInPattern") || !strcmp(f.path, "7a3f8663/distanceBetweenFinalPositions")) && chain(i, c); float spare = std::max(0.f, c.length - c.need);
    auto fit = [&] { if (grows) if (Chain n; chain(i, n)) lengthen(i, n.need + spare); }; // the way they fly stays as long as it was
    auto put = [&](float n) {
      i.set(p, catalog_.stock(i.ref, p)->type() == Value::Bool ? Value(n != 0) : Value(n));
      for (std::string q : f.with) { bool over = q.rfind("1:", 0) == 0; if (over) q = q.substr(2); if (!placeOf(i, q).empty()) i.set(q, over ? 1 / n : n); }
      if (shared) i.set(same, catalog_.stock(i.ref, same)->type() == Value::Bool ? Value(false) : Value(0)); fit();
    };
    auto drop = [&] { unset(i, p); for (std::string q : f.with) unset(i, q.rfind("1:", 0) == 0 ? q.substr(2) : q); if (!same.empty()) unset(i, same); fit(); };
    if (f.kind == Friendly::Switch) { bool on = was != 0; if (ui_.checkbox("s/" + p, {x, y, w, 24}, f.name, on)) put(on); if (ui_.hover({x, y, w, 24})) ui_.tip(f.tip); y += 26; }
    else if (f.kind == Friendly::Amount) {
      bool none = f.none && (std::fabs(v - f.off) < .005f || (f.off < 0 && v < 1));
      int c = amount("s/" + p, f.name, f.tip, x, y, w, v, f.per, f.lo, f.hi, none ? f.none : f.format, s); if (c == 1 && stored(f, v) != was) put(stored(f, v)); if (c == 2) drop();
    } else {
      std::vector<Friendly::Option> can; for (auto& o : f.options) if (!o.only || o.value == int(was) || (e && listed(o.only, e->name))) can.push_back(o); int n = int(can.size()), at = 0; for (int k = 0; k < n; k++) if (can[size_t(k)].value == int(was)) at = k; auto& o = can[size_t(at)];
      ui_.label(f.name, x, y + 12, 13, s ? CHANGED : INK); if (s && undone(p, x + gfx_.textWidth(f.name, 13) + 8, y)) drop(); y += 24; if (ui_.hover({x, y, w, 28})) ui_.tip(o.tip);
      int step = ui_.iconButton(p + "<", {x, y, 28, 28}, Icon::Left) ? n - 1 : ui_.iconButton(p + ">", {x + w - 28, y, 28, 28}, Icon::Right) ? 1 : 0; ui_.labelFit(o.name, x + w / 2, y + 14, w - 64, 14, INK, .5f); if (step) { const int to = can[size_t((at + step) % n)].value; put(float(to)); if (!strcmp(f.path, FOE "appearType") && to != 3 && to < 6 && valueOf(i, FOE "useTrigger") == 0) i.set(placeOf(i, FOE "useTrigger"), Cook::peek(*catalog_.example(i.ref), placeOf(i, FOE "useTrigger"))->type() == Value::Bool ? Value(true) : Value(1)); settle |= !strcmp(f.path, "5e302a40/mode"); } y += 32;
    }
    if (!strcmp(f.path, "8ddacc87/useTrigger") && was != 0 && !triggered(i.id)) { ui_.label("No trigger is linked to it yet", x + 28, y + 6, 12, WARN); y += 18; }
    if ((((!strcmp(f.path, "b5a9e174/autoStart") || !strcmp(f.path, GROW "startCursor")) && was == 0) || (!strcmp(f.path, "7a3f8663/spawnMode") && (was == 0 || was == 4))) && !triggered(i.id)) { ui_.label("Needs a trigger linked to it", x, y + 4, 12, WARN); y += 18; }
  }
  if (Chain c; chain(i, c)) {
    if (!any) { any = true; ui_.label("Shape", x, y + 10, 15); y += 24; }
    char t[80]; snprintf(t, 80, c.rope ? "Length: %.1f m" : c.lums ? "Path: %.1f m, %d points" : "Length: %.1f m, %d points", double(c.length), int(c.at.size())); bool own = i.setting(Cook::PATH); ui_.label(t, x, y + 12, 13, own ? CHANGED : INK); if (own && undone("path", x + w - 18, y)) unset(i, Cook::PATH); y += 24;
    if (c.rope) { ui_.label(c.tied ? "Tied to what it is linked to." : "Pull the blue dot to where it ends, or", x, y + 6, 12, SOFT); ui_.label(c.tied ? "Take the link away to move its end." : "link it to a cage or a platform (L).", x, y + 21, 12, SOFT); y += 34; }
    else { ui_.label("Pull the blue dots. Double click the line", x, y + 6, 12, SOFT); ui_.label("to add one, Del takes one away.", x, y + 21, 12, SOFT); y += 34; }
    if (c.lums && c.length < c.need - .05f) { ui_.label("Too short, so the lums close up", x, y + 8, 12, WARN); y += 18; }
    else if (c.lums && c.length < c.need + .5f && valueOf(i, "7a3f8663/spawnMode") == 1) { ui_.label("No room to fly. Make the path longer", x, y + 8, 12, WARN); y += 18; }
  }
  if (any) y += 8; if (settle) settleTrigger(i);
}

void Editor::allSettings(Item& i, float x, float& y, float w) {
  if (ui_.button("more", {x, y, w, 26}, showSettings_ ? "Hide all game settings" : "All game settings", showSettings_)) showSettings_ = !showSettings_; if (ui_.hover({x, y, w, 26})) ui_.tip("For experts: every number the game keeps for this, under the game's own names"); y += 32;
  if (showSettings_) if (const Entry* own = catalog_.find(i.ref); own && !own->file.empty()) {
    if (ui_.button("astext", {x, y, w, 26}, "Make my own version")) { std::wstring to; const std::string bad = share::asText(catalog_, i.ref, market_.folder(), to); if (!bad.empty()) say(bad, true); else { say("Saved as text in my assets. Change it, then add it under Assets, On this PC"); openPath(market_.folder() + L"\\" + to); } }
    if (ui_.hover({x, y, w, 26})) ui_.tip("For experts: saves the files of this object as text, to change them into an object of your own"); y += 32; }
  const Value* e = catalog_.example(i.ref); if (!showSettings_ || !e) return;
  ui_.textField("ssearch", {x, y, w, 24}, settingSearch_, "Search settings..."); y += 30;
  std::vector<Raw> all; auto& parts = (*e)["COMPONENTS"].items(); int n = 0;
  for (auto& c : parts) { n++; if (!c.isObject()) continue; std::string id = c["$class"].str(), name; for (auto& p : PARTS) if (id == p[0]) name = p[1]; if (name.empty()) name = "Part " + std::to_string(n); flatten(c, id, name, "", all); }
  if (const Catalog::Recipe* k = catalog_.recipe(i.ref)) for (int turn = 0; turn < 2; turn++) for (auto& [id, c] : k->parts.of) { // what its template says, the parts with a name first
    const char* name = nullptr; for (auto& p : KNOWN) if (id == p[0]) name = p[1]; if ((name != nullptr) != (turn == 0)) continue; static const std::set<std::string> LOOKS{"d94d6c53", "e355c68", "c61d05", "9e401f14", "68ed319a", "1b857bce", "af05b0cd", "c26beeb1", "72853946"}; if (LOOKS.count(id)) continue;
    std::vector<Raw> own; flatten(c, "~" + id, name ? std::string(name) + " (template)" : "Template " + id, "", own, 0, 1500); for (auto& r : own) if (k->parts.marks.count(r.path.substr(1))) all.push_back(std::move(r));
  }
  int found = 0; std::string head;
  for (auto& r : all) {
    if (r.path.rfind("6c8dd66e/CM/constraint", 0) == 0 && r.v->type() == Value::Bool) continue; // has buttons of its own
    if (r.path == Cook::PLACE) continue; // stands higher up, with the number it really has
    if (!settingSearch_.empty() && !contains(r.group + ", " + r.name, settingSearch_)) continue;
    bool there = y > 60 && y < 720; found++; if (head != r.group) { head = r.group; if (there) { ui_.labelFit(head, x, y + 11, w, 12, SOFT); if (ui_.hover({x, y, w, 20})) ui_.tip(head); } y += 22; }
    const bool angle = r.v->isNumber() && isAngle(r.path, r.v->f()); constexpr float DEG = 360 / ROUND; if (angle && there) {
      char t[60]; snprintf(t, 60, ". In degrees. Normally %.5g", double(r.v->f() * DEG)); float v = valueOf(i, r.path) * DEG; const float most = float(Cook::most(r.v->num())) * DEG;
      const int c = amount("f/" + r.path, r.name.c_str(), (r.name + t).c_str(), x, y, w, v, 1, -most, most, "%.5g deg", i.setting(r.path)); if (c == 1) i.set(r.path, v / DEG); if (c == 2) unset(i, r.path); continue;
    }
    if (r.path[0] == '~' && (r.v->num() == 0 || r.v->num() == 1)) if (auto m = catalog_.recipe(i.ref)->parts.marks.find(r.path.substr(1)); m->second.as == SceneCodec::Mark::Signed) { // the game keeps yes and no as numbers there
      if (there) { const Value* s = i.setting(r.path); bool on = (s ? s : r.v)->num() != 0; if (ui_.checkbox("s/" + r.path, {x, y, w, 24}, r.name, on)) { if (on == (r.v->num() != 0)) unset(i, r.path); else i.set(r.path, Value(on ? 1 : 0)); } if (ui_.hover({x, y, w, 24})) ui_.tip(r.name + (r.v->num() != 0 ? ". Normally on" : ". Normally off")); } y += 28; continue;
    }
    char t[60]; snprintf(t, 60, r.v->type() == Value::Bool ? (r.v->truthy() ? ". Normally on" : ". Normally off") : ". Normally %g", r.v->num());
    if (!there) y += 28; else if (r.v->type() == Value::Bool) { const Value* s = i.setting(r.path); bool on = (s ? s : r.v)->truthy(); if (ui_.checkbox("s/" + r.path, {x, y, w, 24}, r.name, on)) i.set(r.path, Value(on)); if (ui_.hover({x, y, w, 24})) ui_.tip(r.name + t); y += 28; }
    else field(i, r.path.c_str(), r.name.c_str(), (r.name + t).c_str(), x, y, w, std::max(.01f, std::fabs(r.v->f()) * .01f), -float(Cook::most(r.v->num())), float(Cook::most(r.v->num())), "%g");
  }
  if (!found) { ui_.label(settingSearch_.empty() ? "It has none" : "Nothing found", x, y + 10, 13); y += 24; }
}

/** What a setting does, drawn in the level around the selected thing. */
void Editor::effects(const Item& i) {
  float s = ui_.s; auto line = [&](Vec2 a, Vec2 b, uint32_t c, float t) { gfx_.line(screen(a) * s, screen(b) * s, t * s, c); };
  auto frame = [&](Bounds b, uint32_t c) { Vec2 q{b.hi.x, b.lo.y}, r{b.lo.x, b.hi.y}; line(b.lo, q, c, 1.5f); line(q, b.hi, c, 1.5f); line(b.hi, r, c, 1.5f); line(r, b.lo, c, 1.5f); };
  if (i.ground) return;
  if (Vec2 at, size; !triggered(i.id) && cook_ && cook_->wakeArea(i, at, size, &level_)) { const Entry* e = catalog_.find(i.ref); float a = e && Cook::wakes(e->file) > 0 ? 0 : i.angle; const Vec2 h = size * .5f, q[] = {at + Vec2{-h.x, -h.y}.turned(a), at + Vec2{h.x, -h.y}.turned(a), at + h.turned(a), at + Vec2{-h.x, h.y}.turned(a)}; for (int k = 0; k < 4; k++) line(q[k], q[(k + 1) % 4], 0x90ff7ad0, 1.5f); Vec2 t = screen(at + Vec2{0, h.y}); ui_.label("Starts when a player is in here", t.x, t.y - 10, 12, WHITE, .5f); }
  if (valueOf(i, "8ddacc87/useRoaming") > 0) {
    float l = valueOf(i, "8ddacc87/limitLeft"), r = valueOf(i, "8ddacc87/limitRight"); Vec2 p = i.pos;
    if (l) line(p + Vec2{l, -.3f}, p + Vec2{l, 2.5f}, GOLD, 2); if (r) line(p + Vec2{r, -.3f}, p + Vec2{r, 2.5f}, GOLD, 2); if (l || r) line(p + Vec2{l, 0}, p + Vec2{r, 0}, fade(GOLD, .5f), 2);
  }
  if (float away = valueOf(i, "6c8dd66e/CM/lookAtOffset/2"); away > 0) {
    Vec2 h{0, bridge::viewSlope() * away}; h.x = h.y * bridge::viewAspect(); Vec2 c = i.pos + Vec2{valueOf(i, "6c8dd66e/CM/lookAtOffset/0"), valueOf(i, "6c8dd66e/CM/lookAtOffset/1")};
    frame({c - h, c + h}, 0xa0ffffff); Vec2 t = screen({c.x, c.y + h.y}); ui_.label("About what players see from its middle", t.x, t.y + 10, 12, WHITE, .5f);
  }
}

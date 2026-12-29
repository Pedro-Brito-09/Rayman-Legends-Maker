#include "../src/songs.h"
#include "../src/recaps.h"
#include <cstring>
// Cooks every palette thing, alone and as part of one big level, and reads the result back.
#include <cstdarg>
#include <cstdio>
#include "../src/cook.h"
#include "../src/friendly.h"
void logf(const char*, ...) {}
int wmain(int, wchar_t** a) {
  Catalog c; if (!c.open(a[1])) { puts("cannot open the archive"); return 1; }
  if (!a[2]) { // what a stranger's level may not do, and what an honest one may
    Cook k(c); int wrong = 0; auto with = [&](const char* name, const std::string& where, Value v) { Item i; i.id = 1; i.ref = c.named(name)->ref; i.set(where, std::move(v)); return k.thing(i); }; auto check = [&](bool ok, const char* what) { if (!ok) { printf("BAD setting: %s\n", what); wrong++; } };
    auto at = [](const Value& v, const std::string& where) { const Value* p = Cook::peek(v, where); return p ? *p : Value(); }; const Value plain = with("Lum chain", "nothing", 1);
    for (auto& [where, v] : std::vector<std::pair<std::string, Value>>{{"/LUA/file", "other.tpl"}, {"/LUA/dir", "world/any/"}, {"/POS2D/0", 5}, {"/RELATIVEZ", 1e300}, {"7a3f8663/$class", "44376f1b"}, {"7a3f8663/nbLumsInPattern", 1e9}, {"7a3f8663/moveSpeed", 1e300}, {"7a3f8663/moveSpeed", -4294967295.}, {"44376f1b/Children", 1}}) check(with("Lum chain", where, v) == plain, where.c_str());
    check(at(with("Lum chain", "7a3f8663/nbLumsInPattern", 15), "7a3f8663/nbLumsInPattern").i() == 15, "lums"); check(Cook::most(0) == 1000 && Cook::most(50) == 5000 && Cook::most(1e9) == 1e6, "most");
    if (wrong) return 1; puts("settings right");
  }
  Cook k(c); Level all; int bad = 0, n = 0, curves = 0; float x = 0; bool everything = a[2] && a[2][0] == L'a'; int part = everything && a[3] ? int(a[3][0] - L'0') : 0;
  for (auto& e : c.entries()) {
    if (!everything && !e.tested()) continue;
    if (everything && n % 4 != part) { n++; continue; }
    Item i; i.ref = e.ref; i.name = e.name; i.pos = {x += 10, 0};
    if (e.kind == Entry::Ground || e.kind == Entry::Line) { i.ground = true; i.closed = e.kind == Entry::Ground; i.points = {{{x, 0}}, {{x + 8, 0}}, {{x + 8, -4}}, {{x, -4}}}; }
    i.id = ++n; Bytes b; Value v;
    if (!k.piece(i, "x", b) || !c.codec().read(b, "scene", v)) { printf("BAD %s %s: %s / %s\n", e.name.c_str(), e.ref.c_str(), k.error().c_str(), c.codec().error().c_str()); bad++; }
    if (std::vector<Vec2> at, way; !i.ground) if (Cook::pathOf(*c.example(e.ref), at, way); at.size() > 1 && at.size() < Cook::PATH_MOST) { // a curve with one more point is written as asked
      curves++; at.push_back(at.back() + Vec2{3, -2}); way.push_back({1, 1}); std::string s; for (size_t q = 0; q < at.size(); q++) { char w[100]; snprintf(w, 100, "%s%.4g,%.4g,%.3g,%.3g", q ? ";" : "", double(at[q].x), double(at[q].y), double(way[q].x), double(way[q].y)); s += w; }
      Item j = i; j.set(Cook::PATH, Value(s)); Value r; std::vector<Vec2> to, by; bool ok = s.size() < 300 && k.piece(j, "x", b) && c.codec().read(b, "scene", r); if (ok) Cook::pathOf(r["ACTORS"][0], to, by);
      ok = ok && to.size() == at.size(); for (size_t q = 0; ok && q < at.size(); q++) ok = (to[q] - at[q]).length() < .02f + .001f * at[q].length(); if (!ok) { printf("BAD curve of %s, %d of %d points\n", e.name.c_str(), int(to.size()), int(at.size())); bad++; }
    }
    if (!everything) { i.points.empty() ? void(i.pos = {x * 1.1f, x / 3}) : void(i.points[0].at.x += .1f); i.angle = i.ground ? 0 : x / 7; i.set("a/b", x / 9); i.set("a/c", "text \"quoted\""); i.motion.kind = n % 4; i.motion.offset = i.motion.kind ? .3f : 0; i.motion.waits = i.motion.kind && n % 3 == 0; all.add(i); if (n > 1) all.items.back().links = {1}; }
  }
  if (!everything) {
    std::string t = all.save(), why; Level back, again; if (!back.load(t, why) || back.save() != t || !again.load(back.save(), why) || !(again == back) || back.items.size() != all.items.size()) {
      printf("BAD level text %s, same text %d, mood %d, count %d %d, next %d %d\n", why.c_str(), back.save() == t, back.mood == all.mood, int(back.items.size()), int(all.items.size()), back.nextId, all.nextId); bad++;
      for (size_t q = 0, shown = 0; q < back.items.size() && shown < 3; q++) if (auto &g = back.items[q], &h = all.items[q]; !(g == h)) { shown++; printf("  %s: ref %d name %d pos %d angle %d points %d closed %d settings %d links %d motion %d\n", h.name.c_str(), g.ref == h.ref, g.name == h.name, g.pos == h.pos, g.angle == h.angle, g.points == h.points, g.closed == h.closed, g.settings == h.settings, g.links == h.links, g.motion == h.motion); }
    }
    // Prize bubbles need a trigger of their own, except those a bulb hands out.
    { Level p; auto put = [&](const char* name, Vec2 at) { Item i; const Entry* e = c.named(name); i.ref = e->ref; i.name = name; i.pos = at; p.add(i); return p.items.back().id; };
      int heart = put("Heart bubble", {0, 0}), alone = put("Big lum bubble", {60, 0}), linked = put("Lum bubble", {20, 0}), bulb = put("Big lum bubble", {40, 0}), t = put("Trigger, once", {15, 0}), b1 = put("Bulb of lums", {40, -3}); p.find(t)->links = {linked}; p.find(b1)->links = {bulb};
      for (bool play : {false, true}) { Bytes b; Value v; std::string got; if (k.level(p, play, nullptr, b) && c.codec().read(b, "scene", v)) for (auto& a : v["ACTORS"].items()) { if (a["USERFRIENDLY"].str() == Cook::liveName(heart)) got += a["LUA"]["file"].str() + " "; else if (a["LUA"]["file"].str() == "trigger_box_once_bubbleprize.tpl") for (auto& q : a["COMPONENTS"].items()) if (q["$class"].str() == "44376f1b") for (auto& kid : q["Children"].items()) got += a["USERFRIENDLY"].str() + ">" + kid["Path"]["id"].str() + " "; }
        std::string want = play ? Cook::liveName(t) + "p>" + Cook::liveName(linked) + " " + Cook::liveName(alone) + "p>" + Cook::liveName(alone) + " bubbleprize_heart_fixed.tpl " : "bubbleprize_heart.tpl "; if (got != want) { printf("BAD prizes: '%s', not '%s'\n", got.c_str(), want.c_str()); bad++; } else puts("prizes right"); } }
    // Every Teensy gets its own place in the counter, from left to right, also the ones that come with a cage. Goals survive saving, but a plain level does not mention them.
    { auto places = [&](int cages, int room, int own = -1) { Level p; p.goals.teensies = room; const Entry* e = c.named("Flying cage"); for (int n = 0; n < cages; n++) { Item i; i.ref = e->ref; i.name = e->name; i.pos = {float(-10 * n), 0}; if (own >= 0) i.set(Cook::PLACE, Value(own + n)); p.add(i); } std::vector<std::pair<float, int>> got; Bytes b; Value v; if (k.level(p, true, nullptr, b) && c.codec().read(b, "scene", v)) for (auto& a : v["ACTORS"].items()) for (auto& q : a["COMPONENTS"].items()) if (q["$class"].str() == "2fba13a8") got.push_back({a["POS2D"][0].f(), q["prisonerIndexType"].i()}); std::sort(got.begin(), got.end()); std::string t = std::to_string(room) + ":"; for (auto& g : got) t += " " + std::to_string(g.second); return t; };
      for (auto& [got, want] : {std::pair{places(0, 10), "10:"}, {places(3, 3), "3: 7 8 9"}, {places(5, 10), "10: 0 1 2 3 4"}, {places(2, 10), "10: 0 1"}, {places(4, 3), "3: 7 8 9 9"}, {places(3, 10, 4), "10: 6 5 4"}, {places(2, 3, 1), "3: 7 8"}, {places(12, 12), "12: 0 1 2 3 4 5 6 7 8 9 10 11"}, {places(2, 0), "0: 0 1"}, {places(3, 5), "5: 0 1 2"}}) if (got != want) { printf("BAD Teensies: '%s', not '%s'\n", got.c_str(), want); bad++; }
      Level l, m; std::string why; bool plain = l.save().find("bronze") == std::string::npos && l.save().find("teensies") == std::string::npos; l.goals = {20, 45, 70, 3}; bool same = m.load(l.save(), why) && m == l; Level odd; bool tidy = odd.load("{\"format\":1,\"mood\":{\"bronze\":500,\"silver\":20,\"gold\":1,\"teensies\":7}}", why) && odd.goals.bronze < odd.goals.silver && odd.goals.silver < odd.goals.gold && odd.goals.teensies == 7 && !odd.remix && l.save().find("remix") == std::string::npos; l.remix = true; same = same && m.load(l.save(), why) && m == l && m.remix; for (int own : {0, 7, 25}) { l.goals.teensies = own; same = same && m.load(l.save(), why) && m == l && m.goals.teensies == own; }
      if (!plain || !same || !tidy) { printf("BAD goals %d %d %d\n", plain, same, tidy); bad++; } else puts("Teensies and goals right"); }
    { using P = std::vector<std::pair<float, int>>; auto same = [&](int room, const P& p, std::vector<int> want) { if (Cook::places(room, p) != want) { puts("BAD places"); bad++; } }; same(10, P{{5, -1}, {1, 4}, {0, -1}, {2, 0}}, {2, 4, 1, 0}); same(3, P{{0, 2}, {1, 8}, {2, -1}}, {7, 8, 9}); }
    { Level p, m; std::string why; const Entry* e = c.named("Rising platform"); Item i; i.ref = e->ref; i.name = e->name; p.add(i); auto comes = [&] { Bytes b; k.level(p, true, nullptr, b); Value v; std::string t; if (c.codec().read(b, "scene", v)) t = v.dump(); return std::pair{t.find("murphy_comes") != std::string::npos, t.find("murphyforcedaction") != std::string::npos}; };
      auto on = comes(); bool quiet = p.save().find("urphy") == std::string::npos; const std::string before = p.fingerprint(); p.goals.murphy = false; quiet = quiet && p.fingerprint() != before; auto off = comes(); bool same = m.load(p.save(), why) && m == p && !m.goals.murphy; if (!on.first || !on.second || off.first || off.second || !quiet || !same) { printf("BAD Murphy %d %d %d %d %d %d\n", on.first, on.second, off.first, off.second, quiet, same); bad++; } else puts("Murphy right"); }
    // His wagon stands where it is put. His wheel turns what it is linked to: a group as one, a single object by itself. Small creatures only join in when the level says so.
    { auto text = [&](const Level& l) { Bytes b; Value v; k.level(l, true, nullptr, b); return c.codec().read(b, "scene", v) ? v.dump() : std::string(); }; auto add = [&](Level& l, const char* n, Vec2 at) { const Entry* e = c.named(n); Item i; if (!e) { printf("BAD no %s\n", n); bad++; return 0; } i.ref = e->ref; i.name = n; i.pos = at; return l.add(i).id; };
      auto count = [](const std::string& s, const std::string& w) { int n = 0; for (size_t p = s.find(w); p != std::string::npos; p = s.find(w, p + 1)) n++; return n; }; auto zones = [&](const Level& l) { return count(text(l), "trigger_box_murphyforcedaction"); }; int wrong = 0;
      Level w; int wheel = add(w, "Murphy's wheel", {0, 5}), a = add(w, "Lum cage", {10, 5}), b = add(w, "Lum cage", {14, 5}), d = add(w, "Lum cage", {-10, 5}); w.find(a)->group = w.find(b)->group = 1; const std::string mid = Cook::liveName(wheel) + "w";
      const std::string none = text(w); w.find(wheel)->links = {a, b, d}; const std::string all = text(w); if (none.find(mid + "0") != std::string::npos || all.find(mid + "0") == std::string::npos || all.find(mid + "1") == std::string::npos || all.find(mid + "2") != std::string::npos) { puts("BAD wheel"); wrong++; }
      Level g; add(g, "Wagon", {0, 5}); if (zones(g) < 1) { puts("BAD wagon"); wrong++; }
      Level r; add(r, "Rat", {0, 5}); const std::string was = r.fingerprint(); int off = zones(r); r.goals.critters = true; int on = zones(r); Level m; std::string why; bool same = m.load(r.save(), why) && m == r && m.goals.critters && r.fingerprint() != was; r.goals.murphy = false; if (off || on < 1 || zones(r) || !same) { printf("BAD creatures %d %d %d\n", off, on, same); wrong++; }
      if (wrong) bad++; else puts("Murphy's wagon, wheel and creatures right"); }
    // Every background of the score screen is in the game, stands where we say, and has a name of its own. A level keeps its choice, which does not make it another level.
    { int wrong = 0; for (auto& q : RECAPS) { const std::string at = "world/scorerecap/level/" + std::string(q.scene) + ".isc"; const Value* s = c.scene(at); Bytes b; Value v; bool ok = s && std::fabs((*s)["ACTORS"][1]["POS2D"][0].f() - q.x) < .02f && std::fabs((*s)["ACTORS"][1]["POS2D"][1].f() - q.y) < .02f && k.backdrop(at, "x", {1, 2}, b) && c.codec().read(b, "scene", v) && v["ACTORS"].size() == 1 && recapOf(q.id) == &q; if (!ok) { printf("BAD score screen %s\n", q.scene); wrong++; } }
      Bytes b; Level l, m; std::string why; const std::string was = l.fingerprint(); bool plain = l.save().find("recap") == std::string::npos; l.recap = "castle"; bool same = m.load(l.save(), why) && m == l && l.fingerprint() == was; if (!plain || !same || recapOf("") || recapOf("cast") || recapOf("../x") || k.backdrop("world/none.isc", "x", {}, b)) { printf("BAD score screen %d %d\n", plain, same); wrong++; }
      bad += wrong; if (!wrong) puts("score screens right"); }
    // Each part of the depth has its own light. A plain level does not mention them and has one resolver, as before.
    { auto lamps = [&](const Mood& m) { Bytes b; Value v; std::string t; if (k.mood(m, "m", b) && c.codec().read(b, "scene", v)) for (auto& a : v["ACTORS"].items()) for (auto& q : a["COMPONENTS"].items()) { char s[90]; if (q["$class"].str() == "aebb218b") { snprintf(s, 90, "sky %.2f ", double(q["clearFrontLightColor"][0].f())); t += s; } if (q["$class"].str() == "93d66a6e") { snprintf(s, 90, "%.1f %d %.2f %.2f ", double(a["RELATIVEZ"].f()), q["clearFrontLightBuffer"].i(), double(q["clearFrontLightColor"][0].f()), double(q["clearBackLightColor"][1].f())); t += s; } } return t; };
      Level l, m; std::string why; bool plain = l.save().find("midLight") == std::string::npos && l.save().find("foreBack") == std::string::npos; l.mood.light = 0xff330000; std::string one = lamps(l.mood); l.mood.midLight = 0xff660000; l.mood.midBack = 0xff003300; l.mood.foreLight = 0xffff0000; std::string all = lamps(l.mood); bool same = m.load(l.save(), why) && m == l;
      if (!plain || !same || one != "sky 0.20 -0.9 1 0.50 0.00 " || all != "sky 0.20 -0.9 1 0.40 0.20 0.9 1 1.00 0.00 ") { printf("BAD light %d %d '%s' '%s'\n", plain, same, one.c_str(), all.c_str()); bad++; } else puts("light right"); }
    // Fog and tint reach the game, on scenery as well as on objects.
    { int things = 0, lost = 0; for (auto& e : c.entries()) { if (!e.tested()) continue; const Value* x = c.example(e.ref); if (!x) continue; std::string at; if (Cook::peek(*x, "/PrimitiveParameters/colorFog/0")) at = "/PrimitiveParameters/"; else if (const Value* parts = x->find("COMPONENTS")) for (auto& q : parts->items()) if (at.empty() && q["$class"].str() != "966b519d" && q["PrimitiveParameters"].find("colorFog")) at = q["$class"].str() + "/PrimitiveParameters/";
        if (at.empty()) continue; things++; Item i; i.ref = e.ref; if (x->find("PointsList")) { i.ground = true; i.points = {{{0, 0}}, {{4, 0}}, {{4, -4}}, {{0, -4}}}; } i.set(at + "colorFog/1", .25f); i.set(at + "colorFog/3", .5f); i.set(at + "useStaticFog", 1); Bytes b; Value v; if (!k.piece(i, "x", b) || !c.codec().read(b, "scene", v)) continue;
        const Value& t = v["ACTORS"].size() ? v["ACTORS"][0] : v["FRISE"][0]; const Value *g = Cook::peek(t, at + "colorFog/1"), *a = Cook::peek(t, at + "colorFog/3"), *u = Cook::peek(t, at + "useStaticFog"); if (!g || !a || !u || std::fabs(g->f() - .25f) > .003f || std::fabs(a->f() - .5f) > .003f || u->i() != 1) { if (lost++ < 5) printf("BAD fog on %s\n", e.name.c_str()); } }
      printf("fog on %d kinds of things\n", things); if (lost || !things) bad++; }
    // One trigger that is linked to a fire and to a root works both, each through the kind of trigger it listens to, once.
    { Level p; auto put = [&](const char* name, Vec2 at) { Item i; i.ref = c.named(name)->ref; i.name = name; i.pos = at; p.add(i); return p.items.back().id; };
      int fire = put("Fire patch", {0, 0}), root = put("Thorn root", {20, 0}), t = put("Trigger, once", {10, 0}); p.find(t)->links = {fire, root};
      Bytes b; Value v; std::string got; if (k.level(p, true, nullptr, b) && c.codec().read(b, "scene", v)) for (auto& a : v["ACTORS"].items()) if (a["LUA"]["file"].str().rfind("trigger_box", 0) == 0) for (auto& q : a["COMPONENTS"].items()) if (q["$class"].str() == "44376f1b") for (auto& kid : q["Children"].items()) got += a["LUA"]["file"].str() + ">" + kid["Path"]["id"].str() + " ";
      auto times = [&](const std::string& w) { int n = 0; for (size_t q = got.find(w); q != std::string::npos; q = got.find(w, q + 1)) n++; return n; };
      if (times("trigger_box_openonce.tpl>" + Cook::liveName(fire) + " ") != 1 || times("trigger_box_once.tpl>" + Cook::liveName(root) + " ") != 1 || times(">") != 2) { printf("BAD links: '%s'\n", got.c_str()); bad++; } else puts("links right"); }
    for (bool play : {false, true}) { Bytes b; Value v; if (!k.level(all, play, nullptr, b) || !c.codec().read(b, "scene", v) || !k.missing().empty()) { printf("BAD level %s\n", k.error().c_str()); bad++; } else printf("level %u bytes, %u actors, %u friezes\n", unsigned(b.size()), unsigned(v["ACTORS"].size()), unsigned(v["FRISE"].size())); }
    size_t quiet = 0; { Bytes b; Value v; if (k.level(all, true, nullptr, b) && c.codec().read(b, "scene", v)) quiet = v["ACTORS"].size(); }
    int songs = 0; Level tune; for (auto& i : all.items) if (i.ref == c.named("Start")->ref) { tune.items.push_back(i); break; }
    { Bytes b; Value v; k.level(tune, true, nullptr, b); c.codec().read(b, "scene", v); size_t bare = v["ACTORS"].size(); for (auto& song : SONGS) { tune.music = song.id; Value w; if (k.level(tune, true, nullptr, b) && c.codec().read(b, "scene", w) && w["ACTORS"].size() == bare + 2) songs++; else { printf("BAD song %s\n", song.id); bad++; } } }
    printf("%d songs, %u actors in the big level\n", songs, unsigned(quiet));
    { Level l = all, m; std::string why; l.cleared = l.fingerprint(); l.time = 12.5f; bool ok = l.proven() && m.load(l.save(), why) && m.proven() && m.time == 12.5f; m.name = "Other"; m.music = "x"; ok = ok && m.proven(); m.items[0].pos.x += 1; if (!m.items[0].points.empty()) m.items[0].points[0].at.x += 1; ok = ok && !m.proven(); if (!ok) { printf("BAD proof of finishing\n"); bad++; } }
    Level junk; for (const char* s : {"", "[]", "{}", "{\"format\":1,\"items\":[{\"id\":1,\"ref\":\"x\"}]}", "{\"format\":1,\"items\":[{\"id\":1,\"ref\":\"a#0\",\"at\":[1e30,0]}]}", "{\"format\":1,\"items\":[{\"id\":1,\"ref\":\"a#0\"},{\"id\":1,\"ref\":\"a#0\"}]}"}) if (junk.load(s, why)) { printf("BAD accepted %s\n", s); bad++; }
  }
  if (!everything) { // each setting with a friendly name exists on a palette thing, and a change to it reaches the game
    int named = 0; for (auto& f : FRIENDLY) {
      int works = 0, listed = 0; for (const char* q = f.only ? f.only : ""; *q; q++) listed += *q == '|'; if (f.only) listed++;
      for (auto& e : c.entries()) { if ((!e.tested() && !e.family) || (f.only && ("|" + std::string(f.only) + "|").find("|" + e.name + "|") == std::string::npos)) continue; const Value* was = Cook::peek(*c.example(e.ref), f.path); if (!was || !was->isNumber()) continue;
        Item i; i.ref = e.ref; double to = was->num() == 2 ? 3 : 2; i.set(f.path, Value(to)); i.id = 1; Level l; l.items.push_back(i); Bytes b; Value v; if (!k.level(l, true, nullptr, b) || !c.codec().read(b, "scene", v)) continue; // as it is played
        const Value* is = nullptr; for (auto& a : v["ACTORS"].items()) if (a["USERFRIENDLY"].str() == Cook::liveName(1)) is = Cook::peek(a, f.path); works += is && is->num() == to;
        if (!strcmp(f.path, "8ddacc87/appearType")) { Bytes d; Value w; if (!k.piece(i, "x", d) || !c.codec().read(d, "scene", w) || Cook::peek(w["ACTORS"][0], f.path)->i() != 3) { printf("BAD %s is not seen in the editor\n", e.name.c_str()); bad++; } } }
      if (!works || (f.only && works != listed)) { printf("BAD setting %s works on %d of %d\n", f.path, works, listed); bad++; } else named++;
    }
    printf("%d friendly settings\n", named);
  }
  printf("%d things, %d curves, %d bad\n", n, curves, bad); return bad != 0;
}

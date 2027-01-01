// Small symbols for things that cannot be seen until the level is played: in the palette, and where they stand in the level.
#include "sign.h"
#include "cook.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

namespace {
// Parts: c x y r = disc, o x y r = ring, l x y x y = line, t x y x y x y = triangle. From -1 to 1, y up. A capital letter uses the second colour.
struct Shape { const char* name; uint32_t a, b; const char* parts; };
constexpr uint32_t RED = 0xffe8503c, BLUE = 0xff3f8fe0, SKY = 0xff9fdcff, GREEN = 0xff4fae4a, PALE = 0xfffff4d8, SUN = 0xffffc93c, FIRE = 0xfff08a24, PURPLE = 0xff8a5cc8, DARK = 0xff3a3050, PINK = 0xffff7ad0, GREY = 0xff9aa4b4;
#define ARROW "l -.8 0 .5 0 t .85 0 .35 .4 .35 -.4"
constexpr Shape SHAPES[] = {
  {"Start", GREEN, PALE, "l -.5 -.9 -.5 .9 t -.45 .9 .8 .5 -.45 .1"},
  {"Landing spot", GREEN, PALE, "o 0 -.45 .5 c 0 -.45 .14 L 0 .95 0 .3 T 0 -.1 -.35 .4 .35 .4"},
  {"Checkpoint", BLUE, PALE, "l -.5 -.9 -.5 .9 t -.45 .9 .8 .5 -.45 .1 C -.12 .5 .16"},
  {"Portal", PURPLE, SKY, "o 0 0 .85 O 0 0 .58 o 0 0 .32"},
  {"One-way portal", PURPLE, SKY, "o 0 0 .85 L -.45 0 .2 0 T .55 0 .1 .35 .1 -.35"},
  {"Lum bubble", SKY, SUN, "o 0 0 .85 C 0 0 .32"},
  {"Big lum bubble", SKY, SUN, "o 0 0 .85 C 0 0 .55"},
  {"King Lum", SKY, SUN, "o 0 0 .85 C 0 -.18 .4 T -.42 .1 -.42 .6 -.1 .15 T -.2 .15 0 .68 .2 .15 T .42 .1 .42 .6 .1 .15"},
  {"Heart bubble", SKY, RED, "o 0 0 .85 C -.18 .14 .22 C .18 .14 .22 T -.4 .06 .4 .06 0 -.48"},
  {"Wind up", SKY, PALE, "l -.55 -.8 -.55 .3 t -.55 .8 -.85 .25 -.25 .25 l 0 -.5 0 .5 t 0 1 -.3 .45 .3 .45 l .55 -.8 .55 .3 t .55 .8 .25 .25 .85 .25"},
  {"Wind zone", SKY, PALE, "l -.55 -.8 -.55 .3 t -.55 .8 -.85 .25 -.25 .25 l 0 -.5 0 .5 t 0 1 -.3 .45 .3 .45 l .55 -.8 .55 .3 t .55 .8 .25 .25 .85 .25"},
  {"Sideways wind", SKY, PALE, "l -.8 .5 .3 .5 t .8 .5 .25 .75 .25 .25 l -.5 0 .5 0 t 1 0 .45 .25 .45 -.25 l -.8 -.5 .3 -.5 t .8 -.5 .25 -.25 .25 -.75"},
  {"Water current", BLUE, SKY, "l -.8 .5 .3 .5 t .8 .5 .25 .75 .25 .25 L -.5 0 .5 0 T 1 0 .45 .25 .45 -.25 l -.8 -.5 .3 -.5 t .8 -.5 .25 -.25 .25 -.75"},
  {"Root on a trigger", GREEN, PALE, "l -.8 -.8 -.5 .1 l -.5 .1 .1 .6 l .1 .6 .8 .5 c .8 .5 .14"},
  {"Dark creature", DARK, PALE, "c 0 0 .8 C -.28 .15 .2 C .28 .15 .2 c -.28 .15 .08 c .28 .15 .08"},
  {"Baby piranha", RED, PALE, "c .15 0 .55 t -.3 0 -.9 .45 -.9 -.45 C .35 .15 .14 T .7 -.1 .3 -.1 .5 -.35"},
  {"Fire patch", FIRE, SUN, "c 0 -.35 .55 t -.5 -.15 .5 -.15 0 .95 C 0 -.45 .28 T -.25 -.35 .25 -.35 0 .3"},
  {"Flame thrower", FIRE, SUN, "t -.6 0 .9 .55 .9 -.55 T -.6 0 .5 .25 .5 -.25 L -.9 .35 -.9 -.35"},
  {"Lava root", FIRE, RED, "L -.8 -.8 -.5 .1 L -.5 .1 .1 .6 L .1 .6 .8 .5 c -.5 .1 .16 c .1 .6 .16 c .8 .5 .16"},
  {"Lightning strike", SUN, PALE, "t .25 1 -.55 -.1 .1 -.1 t -.25 -1 .55 .1 -.1 .1"},
  {"Trigger, once", PINK, PALE, "o 0 0 .85 c 0 0 .3 L -.1 .55 0 .7 L 0 .7 0 .4"},
  {"Trigger, every time", PINK, PALE, "o 0 0 .85 o 0 0 .55 c 0 0 .25"},
  {"Trigger, on and off", PINK, PALE, "o -.35 0 .5 c -.35 0 .3 o .35 0 .5"},
  {"Trigger on hit", PINK, SUN, "o 0 0 .85 T 0 .6 -.18 0 .18 0 T 0 -.6 -.18 0 .18 0 T .6 0 0 .18 0 -.18 T -.6 0 0 .18 0 -.18"},
  {"Relay", PINK, PALE, "c -.6 0 .25 l -.6 0 .4 .6 l -.6 0 .4 -.6 c .55 .6 .25 c .55 -.6 .25"},
  {"Pausing relay", PINK, PALE, "o 0 0 .85 L -.22 -.4 -.22 .4 L .22 -.4 .22 .4"},
  {"Resuming relay", PINK, PALE, "o 0 0 .85 T -.3 .5 -.3 -.5 .55 0"},
  {"Defeat trigger", PINK, PALE, "o 0 0 .85 L -.4 -.4 .4 .4 L -.4 .4 .4 -.4"},
  {"Camera zone", GREY, SKY, "l -.8 -.35 .25 -.35 l .25 -.35 .25 .45 l .25 .45 -.8 .45 l -.8 .45 -.8 -.35 t .3 .05 .85 .45 .85 -.35 C -.28 .05 .2"},
  {"Camera shake", GREY, SUN, "l -.55 -.35 .3 -.35 l .3 -.35 .3 .4 l .3 .4 -.55 .4 l -.55 .4 -.55 -.35 C -.12 .02 .2 l -.9 -.5 -.75 -.2 l -.75 -.2 -.9 .1 l -.9 .1 -.75 .45 l .6 -.5 .75 -.2 l .75 -.2 .6 .1 l .6 .1 .75 .45"},
  
  {"Hide when close", DARK, PALE, "c 0 0 .85 C .25 .2 .4"},
  {"Music", SUN, PALE, "c -.5 -.6 .28 c .5 -.4 .28 l -.28 -.6 -.28 .6 l .72 -.4 .72 .8 l -.28 .6 .72 .8"},
  {"Sound", SKY, PALE, "t -.85 0 0 .75 0 -.75 L .3 -.3 .3 .3 L .65 -.6 .65 .6"},
  {"Mover", GREEN, PALE, "l 0 -.55 0 .55 l -.55 0 .55 0 t 0 1 -.28 .55 .28 .55 t 0 -1 -.28 -.55 .28 -.55 t 1 0 .55 .28 .55 -.28 t -1 0 -.55 .28 -.55 -.28"},
  {"Effect", PURPLE, SUN, "t 0 1 -.22 .1 .22 .1 t 0 -1 -.22 -.1 .22 -.1 t 1 0 .1 .22 .1 -.22 t -1 0 -.1 .22 -.1 -.22 C 0 0 .22"},
  {"Unseen", GREY, PALE, "o 0 0 .85 L -.25 .2 -.1 .45 L -.1 .45 .2 .4 L .2 .4 .25 .15 L .25 .15 0 -.1 C 0 -.5 .12"},
  {"Embers", FIRE, SUN, "c -.5 -.5 .2 C .1 -.2 .16 c -.25 .3 .14 C .5 .45 .18 c .55 -.6 .12 C -.6 .75 .1"},
  {"Confetti", PINK, SUN, "t -.8 .6 -.35 .75 -.5 .3 T .2 .85 .6 .6 .2 .45 t .5 .1 .9 .2 .65 -.25 T -.7 -.1 -.3 0 -.5 -.45 t 0 -.4 .4 -.5 .1 -.85"},
  {"Snow", SKY, PALE, "l 0 -.85 0 .85 l -.74 -.42 .74 .42 l -.74 .42 .74 -.42 C 0 0 .24"},
  {"Fireflies", SUN, GREEN, "c -.5 .35 .2 c .45 .55 .15 c .15 -.15 .24 c -.55 -.55 .14 c .65 -.5 .18"},
  {"Bubbles", SKY, PALE, "o -.3 -.45 .4 o .4 .05 .3 o -.2 .6 .22 C -.42 -.32 .08 C .32 .13 .07"},
  {"Plankton", GREEN, SKY, "c -.55 -.35 .12 C -.1 .1 .16 c .4 -.5 .14 C .55 .4 .12 c -.4 .6 .14 c .1 .75 .08"},
  {"Birds", DARK, PALE, "l -.9 .3 -.45 .55 l -.45 .55 -.1 .2 l -.1 .2 .25 .55 l .25 .55 .7 .3 l -.2 -.55 .1 -.35 l .1 -.35 .3 -.6 l .3 -.6 .5 -.35 l .5 -.35 .8 -.55"},
  {"Splash", BLUE, SKY, "l -.6 -.5 -.85 .3 l .6 -.5 .85 .3 L -.25 -.5 -.35 .65 L .25 -.5 .35 .65 c 0 .85 .14 l -.8 -.75 .8 -.75"},
  {"Cream drops", PALE, PINK, "c -.35 -.3 .32 t -.62 -.15 -.08 -.15 -.35 .5 C .45 .1 .26 T .24 .22 .66 .22 .45 .75"},
  {"Bats", DARK, RED, "t -.1 .1 -.95 .6 -.6 -.25 t .1 .1 .95 .6 .6 -.25 c 0 0 .3 t -.25 .15 -.05 .25 -.2 .6 t .25 .15 .05 .25 .2 .6 C -.1 .05 .07 C .1 .05 .07"},
  {"Shooting red fish", RED, PALE, "c .15 0 .5 t -.25 0 -.9 .45 -.9 -.45 C .35 .15 .13 L .3 -.75 .95 -.75"},
  {"Steam", PALE, GREY, "c -.35 -.4 .3 c .1 -.1 .4 C .35 .4 .3 C -.1 .65 .22"},
  {"Fireworks", RED, SUN, "l 0 .2 0 .95 L 0 -.2 0 -.95 l .2 0 .95 0 L -.2 0 -.95 0 L .15 .15 .65 .65 l -.15 -.15 -.65 -.65 l -.15 .15 -.65 .65 L .15 -.15 .65 -.65"},
  {"eye", DARK, PALE, "l -.95 0 -.4 .5 l -.4 .5 .4 .5 l .4 .5 .95 0 l .95 0 .4 -.5 l .4 -.5 -.4 -.5 l -.4 -.5 -.95 0 c 0 0 .3"},
  {"eye shut", DARK, PALE, "l -.95 0 -.4 .5 l -.4 .5 .4 .5 l .4 .5 .95 0 l .95 0 .4 -.5 l .4 -.5 -.4 -.5 l -.4 -.5 -.95 0 l -.8 -.85 .8 .85"},
  {"locked", DARK, PALE, "t -.65 .1 .65 .1 .65 -.85 t -.65 .1 .65 -.85 -.65 -.85 l -.38 .1 -.38 .6 l -.38 .6 0 .85 l 0 .85 .38 .6 l .38 .6 .38 .1"},
  {"unlocked", DARK, PALE, "t -.65 .1 .65 .1 .65 -.85 t -.65 .1 .65 -.85 -.65 -.85 l -.38 .35 -.38 .75 l -.38 .75 0 1 l 0 1 .38 .75 l .38 .75 .38 .1"},
};
/** The icons of the editor the game was made with, which are among its files: 64 by 64, by column and row. The one next to it is for when it is selected. Names in small letters are tags of the game's things. */
constexpr const char* ICONS_FILE = "enginedata/editor/icons/tagicons.tga";
struct Tag { const char* name; int x, y, on = 1; };
constexpr Tag TAGS[] = {
  {"frieze", 0, 0}, {"particle", 2, 0}, {"afx", 4, 0}, {"alpha", 6, 0}, {"amb", 8, 0}, {"rfx", 10, 0}, {"mus", 8, 1}, {"back_lgt_frieze", 0, 1}, {"back_lgt_resolver", 2, 1}, {"front_lgt_resolver", 4, 1}, {"backfront_lgt_resolver", 6, 1}, {"fog", 0, 2}, {"3d", 4, 2}, {"clearcolor", 0, 3}, {"dig", 4, 3}, {"trigger_autorayman", 6, 3}, {"trigger_automurphy", 8, 3},
  {"breakable", 0, 4}, {"checkpoint", 2, 4}, {"enemy", 4, 4}, {"friendly", 6, 4}, {"platform", 0, 5}, {"collectible", 4, 5}, {"trigger", 6, 5}, {"tween", 0, 6}, {"tween_mob", 2, 6}, {"ld_frieze", 4, 6}, {"logic", 6, 6}, {"fluid", 0, 7}, {"todo", 2, 7}, {"tween_editor", 6, 7}, {"actor", 0, 10}, {"relay", 6, 10, -1}, {"light", 0, 11}, {"cameramodifier", 2, 11}, {"film", 4, 11}, {"trajectory", 5, 12},
};
/** Drawings of kinds the game has an icon for. */
constexpr const char* SAME[][2] = {{"Dark Rayman", "enemy"}, {"Start", "checkpoint"}, {"Checkpoint", "checkpoint"}, {"Trigger, once", "trigger"}, {"Trigger, every time", "trigger"}, {"Trigger, on and off", "trigger"}, {"Trigger on hit", "trigger"}, {"Defeat trigger", "trigger"}, {"Relay", "relay"}, {"Pausing relay", "relay"}, {"Resuming relay", "relay"}, {"Camera zone", "cameramodifier"}, {"Camera shake", "cameramodifier"}, {"Music", "mus"}, {"Sound", "amb"}, {"Mover", "tween"}, {"Effect", "particle"}, {"Unseen", "actor"}};
const Tag* tagged(const std::string& name) { const char* n = name.c_str(); for (auto& s : SAME) if (name == s[0]) n = s[1]; for (auto& t : TAGS) if (!strcmp(t.name, n)) return &t; return nullptr; }
}

bool tagSign(const std::string& tag) { for (auto& t : TAGS) if (tag == t.name) return true; return false; }
bool ownSign(const std::string& name) { if (tagged(name)) return false; for (auto& q : SHAPES) if (name == q.name) return true; return false; }
std::string guessSign(const std::string& file) {
  std::string f = file; for (char& c : f) if (c >= 'A' && c <= 'Z') c = char(c + 32); const std::string last = f.substr(f.rfind('/') + 1); auto any = [&](std::initializer_list<const char*> all) { for (auto* s : all) if (last.find(s) != std::string::npos) return true; return false; };
  if (any({"clearcolor"})) return "clearcolor"; if (any({"cine", "sequence", "_boss_", "pursuit", "_ending", "final_part", "luchadore_round"})) return "film"; if (any({"cam_", "camfollower", "elevatorcam", "camdriver"})) return "cameramodifier"; if (any({"checkpoint"})) return "checkpoint";
  if (any({"spawner", "launcher"})) return "enemy"; if (any({"node", "_wp", "point", "trajectory", "follower"})) return "trajectory"; if (any({"light", "flicker", "shadow", "mask"})) return "light"; if (any({"fog"})) return "fog"; if (any({"twn_", "rot", "shake", "elevator", "translation", "float", "balancing", "spiky", "ballistic", "pendulum", "bounce", "laser", "fall", "gyro"})) return "tween";
  if (any({"wind_"})) return "Wind zone"; if (any({"water", "wave"})) return "fluid"; if (any({"digshape"})) return "dig"; if (any({"switch", "activ", "plate", "open", "replace_players"})) return "trigger"; if (any({"music", "rhythmic"})) return "mus"; if (any({"fx", "spark"})) return "particle"; return "actor";
}
std::string symbol(const std::string& name, const std::string& file) {
  for (auto& q : SHAPES) if (name == q.name) return name;
  std::string f = file; for (char& c : f) if (c >= 'A' && c <= 'Z') c = char(c + 32); auto has = [&](const char* s) { return f.find(s) != std::string::npos; };
  size_t slash = f.rfind('/'); const std::string last = slash == std::string::npos ? f : f.substr(slash + 1);
  if (has("automurphyactivation")) return "trigger_automurphy"; if (has("raymantomurphy_trigger_box_leavezone")) return "trigger_autorayman"; if (has("raymantomurphy_trigger_box_once.")) return "trigger"; if (has("/shooter/checkpoint/")) return "checkpoint"; if (has("shootercameramodifier")) return "cameramodifier"; if (has("shakecamera")) return "Camera shake"; if (has("cameramodifier") || has("cammod") || last.find("camera") != std::string::npos) return "Camera zone";
  if (f.rfind("sound/", 0) == 0 || last.rfind("music_", 0) == 0) return has("music_trees") || last.find("music") != std::string::npos ? "Music" : "Sound"; if (has("musictree")) return "Music";
  if (has("/relay")) return "Relay"; if (has("force/wind")) return "Wind zone"; if (has("tween")) return "Mover"; if (last.find("trigger") != std::string::npos) return "Trigger, once"; if (has("/fx/")) return "Effect";
  return "";
}
bool sign(Gfx& g, const std::string& name, Vec2 at, float half, float alpha, bool on) {
  if (const Tag* t = tagged(name)) if (const Texture& sheet = g.texture(ICONS_FILE); sheet.w > 0) { if (half < 2) return true; const float k = float(sheet.w) / 1024, h = half * 1.1f; g.image(sheet, {at.x - h, at.y - h, 2 * h, 2 * h}, {float(t->x + (on ? t->on : 0)) * 64 * k, float(t->y) * 64 * k, 64 * k, 64 * k}, (uint32_t(alpha * 255) << 24) | 0xffffff); return true; }
  const Shape* s = nullptr; for (auto& q : SHAPES) if (name == q.name) { s = &q; break; }
  if (!s) return false; if (half < 2) return true;
  auto see = [&](uint32_t c) { return (c & 0xffffff) | uint32_t(float(c >> 24) * alpha) << 24; };
  const float w = half * .2f; const uint32_t rim = see(0xc014233c);
  for (int pass = 0; pass < 2; pass++) for (const char* p = s->parts; *p;) { // the dark rim first, then the colours
    while (*p == ' ') p++; if (!*p) break; char k = *p++; float v[6] = {}; char low = char(k | 32); int n = low == 't' ? 6 : low == 'l' ? 4 : 3; for (int j = 0; j < n; j++) { char* e; v[j] = strtof(p, &e); p = e; }
    uint32_t c = pass ? see(k == low ? s->a : s->b) : rim; float more = pass ? 0 : std::max(1.f, half * .07f); auto pt = [&](int j) { return Vec2{at.x + v[j] * half, at.y - v[j + 1] * half}; };
    if (low == 'c') g.circle(pt(0), v[2] * half + more, c);
    else if (low == 'o') { constexpr int N = 28; float r = v[2] * half; for (int j = 0; j < N; j++) { float a = 6.2831853f * float(j) / N, b = 6.2831853f * (float(j) + 1.15f) / N; g.line(pt(0) + Vec2{std::cos(a), std::sin(a)} * r, pt(0) + Vec2{std::cos(b), std::sin(b)} * r, w * .75f + more * 2, c); } }
    else if (low == 'l') g.line(pt(0), pt(2), w + more * 2, c);
    else { Vec2 q[3] = {pt(0), pt(2), pt(4)}, m = (q[0] + q[1] + q[2]) * (1 / 3.f); if (!pass) for (auto& z : q) { Vec2 d = z - m; float l = d.length(); if (l > 0) z = z + d * (more * 1.8f / l); } g.triangle(q[0], q[1], q[2], c); }
  }
  return true;
}
const std::string& Catalog::mark(const Entry& e) {
  if (auto k = marks_.find(&e); k != marks_.end()) return k->second; std::string& out = marks_[&e]; if (e.kind != Entry::Object) return out = "frieze"; if (e.file.ends_with("/chesttrajectorynode.tpl")) return out = "trajectory"; if (Cook::intro(e.file)) return out = "film"; if (Cook::ritual(e.file)) return out = "friendly"; if (ownSign(e.name)) return out = e.name;
  Bytes b; const std::string file = "cache/itf_cooked/pc/" + e.file + ".ckd"; if (archive_.read(file, b) || always_.read(file, b)) {
    auto u = [&](size_t at) { return at + 4 <= b.size() ? uint32_t(b[at]) << 24 | uint32_t(b[at + 1]) << 16 | uint32_t(b[at + 2]) << 8 | uint32_t(b[at + 3]) : 0u; }; size_t at = 20;
    for (uint32_t n = u(8) == 0x1b857bce ? u(16) : 0, k = 0; k < n && k < 16; k++) { const uint32_t size = u(at); if (size > 60 || at + 4 + size > b.size()) break; const std::string tag(reinterpret_cast<const char*>(b.data()) + at + 4, size); if (tagSign(tag)) return out = tag; at += 4 + size; }
  }
  out = symbol(e.name, e.file); return out = out.empty() ? guessSign(e.file) : out;
}

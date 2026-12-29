#include "painting.h"
#include <algorithm>
#include <cmath>

namespace {
Outline traced(std::initializer_list<Vec2> p) { Outline o; for (Vec2 v : p) o.push_back({100 + v.x / 4, 130 + v.y / 4}); return o; } // measured on a 4 times larger copy that began at 100, 130
/** Murfy in the painting of the first jungle level. */
std::vector<Outline> murfy() {
  return {
    traced({{530, 100}, {540, 80}, {560, 72}, {594, 80}, {592, 94}, {560, 90}, {545, 108}, {535, 110}}), traced({{682, 80}, {715, 74}, {745, 88}, {768, 125}, {760, 132}, {740, 110}, {715, 92}, {684, 92}}),
    traced({{598, 299}, {575, 315}, {562, 345}, {562, 380}, {572, 415}, {592, 447}, {625, 474}, {658, 483}, {682, 474}, {696, 445}, {720, 400}, {640, 310}, {618, 300}}),
    traced({{660, 154}, {690, 148}, {718, 153}, {748, 170}, {785, 205}, {812, 245}, {832, 295}, {843, 345}, {844, 385}, {838, 425}, {822, 452}, {795, 467}, {770, 466}, {738, 450}, {700, 420}, {660, 360}, {634, 300}, {624, 250}, {625, 205}, {638, 172}}),
    // head, right arm and sleeve, with the open mouth
    traced({{416, 752}, {424, 705}, {440, 660}, {462, 618}, {490, 574}, {525, 540}, {565, 510}, {610, 487}, {660, 465}, {720, 445}, {845, 410}, {900, 418}, {960, 430}, {1040, 451}, {1085, 467}, {1102, 459}, {1125, 469}, {1186, 501}, {1206, 460}, {1228, 415}, {1252, 385}, {1267, 361}, {1321, 382}, {1292, 420}, {1262, 452}, {1246, 480}, {1254, 497}, {1272, 503}, {1310, 490}, {1366, 461}, {1385, 505}, {1310, 524}, {1262, 543}, {1210, 580}, {1160, 625}, {1185, 655}, {1200, 690}, {1208, 735}, {1100, 787}, {1000, 830}, {900, 885}, {860, 888}, {760, 901}, {680, 906}, {600, 901}, {530, 886}, {480, 870}, {444, 843}, {496, 764}, {478, 755}, {450, 742}}),
    traced({{72, 702}, {108, 652}, {180, 690}, {248, 727}, {275, 700}, {292, 645}, {330, 646}, {365, 660}, {322, 703}, {277, 743}, {271, 765}, {338, 782}, {348, 760}, {405, 768}, {472, 780}, {510, 800}, {505, 880}, {530, 886}, {445, 908}, {365, 928}, {350, 890}, {340, 840}, {338, 808}, {250, 799}, {185, 803}, {90, 840}, {80, 790}, {140, 780}, {185, 771}, {196, 740}, {120, 712}}),
    // robe and feet
    traced({{814, 880}, {870, 866}, {905, 893}, {980, 952}, {1060, 1002}, {1150, 1038}, {1230, 1055}, {1215, 1110}, {1170, 1190}, {1100, 1265}, {1040, 1312}, {990, 1344}, {960, 1290}, {930, 1230}, {890, 1140}, {860, 1060}, {835, 980}, {818, 920}}),
    traced({{1226, 1060}, {1275, 1040}, {1315, 1012}, {1385, 1048}, {1330, 1075}, {1295, 1096}, {1304, 1056}, {1230, 1078}}), traced({{1012, 1328}, {1028, 1312}, {1028, 1445}, {955, 1488}, {951, 1440}, {960, 1395}, {995, 1422}, {1006, 1380}}),
  };
}
std::vector<Outline> wing() { return {traced({{1090, 925}, {1096, 900}, {1115, 870}, {1180, 800}, {1230, 755}, {1280, 722}, {1330, 698}, {1370, 687}, {1405, 686}, {1424, 700}, {1431, 740}, {1431, 860}, {1420, 902}, {1395, 915}, {1300, 934}, {1180, 953}, {1135, 954}, {1105, 942}})}; }
std::vector<Outline> mouth() { return {traced({{434, 746}, {470, 724}, {530, 692}, {590, 660}, {640, 652}, {720, 638}, {800, 626}, {870, 612}, {960, 601}, {1042, 592}, {1080, 622}, {1046, 656}, {1000, 684}, {940, 699}, {880, 717}, {800, 739}, {720, 763}, {640, 777}, {575, 790}, {540, 783}, {500, 766}, {484, 756}})}; } // between the teeth, where the picture behind shows

/** Letters 100 high, cut like the wooden ones on the game's own title plates. Holes are listed after the outline they are in. */
struct Letter { float width; Outline shape; Outline hole; };
const Letter& letter(char c) {
  static const Letter L{66, {{4, 2}, {34, 0}, {31, 70}, {64, 66}, {66, 97}, {2, 100}}, {}}, E{68, {{3, 3}, {64, 0}, {66, 26}, {33, 28}, {33, 38}, {58, 36}, {59, 60}, {32, 62}, {32, 73}, {66, 70}, {68, 98}, {2, 100}}, {}},
    V{82, {{0, 2}, {30, 0}, {42, 52}, {54, 1}, {82, 3}, {56, 99}, {29, 100}}, {}}, D{80, {{3, 2}, {40, 0}, {62, 8}, {76, 28}, {79, 52}, {72, 77}, {56, 94}, {34, 100}, {2, 99}}, {{31, 27}, {41, 30}, {48, 42}, {49, 54}, {44, 67}, {31, 73}}},
    I{36, {{3, 1}, {34, 0}, {33, 99}, {2, 100}}, {}}, T{76, {{1, 3}, {75, 0}, {76, 28}, {53, 29}, {51, 99}, {23, 100}, {24, 30}, {0, 31}}, {}},
    O{84, {{42, 0}, {62, 5}, {77, 20}, {84, 46}, {80, 72}, {66, 92}, {42, 100}, {20, 94}, {5, 76}, {0, 50}, {5, 24}, {21, 6}}, {{42, 29}, {34, 33}, {29, 48}, {32, 64}, {42, 72}, {52, 66}, {56, 49}, {51, 34}}},
    R{78, {{3, 2}, {48, 0}, {66, 8}, {73, 26}, {69, 46}, {58, 57}, {78, 96}, {47, 100}, {34, 69}, {31, 70}, {32, 99}, {2, 100}}, {{31, 25}, {41, 24}, {46, 32}, {42, 42}, {31, 44}}};
  switch (c) { case 'L': return L; case 'E': return E; case 'V': return V; case 'D': return D; case 'I': return I; case 'T': return T; case 'O': return O; default: return R; }
}
Colour blend(Colour a, Colour b, float t) { t = std::clamp(t, 0.f, 1.f); return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t}; }

/** The two words on their plate. */
Canvas title(int w, int h, const Canvas& wood) {
  Canvas face(w, h); struct Line { const char* text; float size, y, bend; }; float light[2] = {0, 0}, dark[2] = {0, 0}; int row = 0;
  for (Line l : {Line{"LEVEL", 84, 24, -5}, Line{"EDITOR", 84, 116, 5}}) {
    float k = l.size / 100, gap = 5, wide = -gap; for (const char* c = l.text; *c; c++) wide += letter(*c).width * k + gap;
    float stretch = std::min(1.45f, (w - 74.f) / wide), x = (w - wide * stretch) / 2; int i = 0; light[row] = l.y; dark[row] = l.y + l.size;
    for (const char* c = l.text; *c; c++, i++) {
      const Letter& a = letter(*c); float t = (x + a.width * k * stretch / 2) / w * 2 - 1, turn = (i % 2 ? .045f : -.05f) + t * l.bend * .008f, up = (1 - t * t) * l.bend; Vec2 mid{x + a.width * k * stretch / 2, l.y + l.size / 2 + up};
      auto put = [&](const Outline& o) { Outline r; for (Vec2 p : o) r.push_back(mid + Vec2{(p.x - a.width / 2) * k * stretch, (p.y - 50) * k}.turned(turn)); return r; };
      Canvas one(w, h); float top = l.y, size = l.size;
      one.fill({put(a.shape)}, [&](Vec2 p) { float v = (p.y - top) / size; return blend(blend({1, .96f, .55f}, {1, .78f, .16f}, v * 1.7f), {.93f, .42f, .05f}, (v - .5f) * 1.8f); });
      if (!a.hole.empty()) { Canvas hole(w, h); hole.fill({put(a.hole)}, [](Vec2) { return Colour{1, 1, 1}; }); for (int y = 0; y < h; y++) for (int q = 0; q < w; q++) { float f = 1 - hole.at(q, y).a; Colour& c2 = one.at(q, y); c2 = {c2.r * f, c2.g * f, c2.b * f, c2.a * f}; } }
      face.over(one); x += a.width * k * stretch + gap * stretch;
    }
    row++;
  }
  // brush marks out of the frame's wood, and a lit upper edge
  Canvas was = face; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { Colour& c = face.at(x, y); if (c.a <= 0) continue; const Colour& g = wood.at((x * 2) % 150 + 90, 48 + y % 24); float n = g.a > .5f ? (g.r + g.g + g.b) / 3 : .5f, k = .86f + n * .28f, lit = y > 3 ? std::clamp(c.a - was.at(std::max(0, x - 1), y - 3).a, 0.f, 1.f) : 0, low = y + 4 < h ? std::clamp(c.a - was.at(x, y + 4).a, 0.f, 1.f) : 0;
    auto f = [&](float v, float t) { v *= k; v += (t * c.a - v) * lit * .75f; return std::min(c.a, v * (1 - low * .35f)); }; c = {f(c.r, 1), f(c.g, 1), f(c.b, .85f), c.a}; }
  Canvas out(w, h); out.over(face.grown(17, 2, {.16f, .07f, .03f})); Canvas plate = face.grown(13, 2, {.55f, .27f, .1f}); plate.recolour([&](Colour c, Vec2 p) { const Colour& g = wood.at(int(p.x) % 300 + 60, 40 + int(p.y) % 40); float n = g.a > .5f ? (g.r + g.g + g.b) / 3 : .55f, k = .55f + n * .8f - p.y / float(h) * .22f; return Colour{c.r * k, c.g * k, c.b * k, c.a}; }); out.over(plate);
  Canvas deep = face.grown(4, 2, {.2f, .07f, .03f}); out.over(deep, 0, 5); out.over(deep); out.over(face); return out;
}
}

bool paintSheet(const std::function<bool(const std::string&, Bytes&)>& read, Canvas& sheet) {
  auto load = [&](const std::string& path, Canvas& c) { Bytes b; return read(path + ".ckd", b) && c.read(b); }; const std::string HOME = "world/home/paintings_and_notifications/", GROUND = "world/jungle/enchanted/playground/ldground/";
  Canvas stock, first, jungle, runner, grass, stone, lums, coin, frame;
  if (!load(std::string(PUPPET) + "animation/painting_collectionofheroes_a1.tga", stock) || !load(HOME + "painting_levels/textures/jungle/ju_rl_1.tga", first) || !load(HOME + "painting_retro/animation/painting_retro_a1.tga", jungle) || !load(HOME + "painting_challengeendless/animation/painting_challengeendless_a1.tga", runner)
      || !load(GROUND + "groundsquare_2m.tga", grass) || !load(GROUND + "groundsquare_fill.tga", stone) || !load("world/common/friendly/lums/animation/lums_a1.tga", lums) || !load("world/common/friendly/skullcoin/animation/skullcoin_a1.tga", coin) || !load(HOME + "painting_levels/frames/frame_wood.tga", frame)) return false;
  auto is = [](const Canvas& c, int w, int h) { return c.width() == w && c.height() == h; };
  if (!is(stock, 1024, 1024) || !is(first, 512, 512) || !is(jungle, 1024, 512) || !is(runner, 1024, 1024) || !is(grass, 512, 2048) || !is(stone, 1024, 1024) || !is(lums, 512, 512) || !is(coin, 512, 256) || !is(frame, 1024, 512)) return false;
  sheet = Canvas(1024, 1024);

  // the shadow along the frame stays as it is
  sheet.draw(stock, {4, 278}, {215, 534}, {{109.5f, 406}});

  // backdrop
  Canvas back(222, 242); back.draw(jungle, {150, 20}, {530, 415}, {{111, 121}, {.62f, .62f}});
  back.recolour([](Colour c, Vec2 p) { float glow = std::exp(-(std::pow((p.x - 95) / 90, 2.f) + std::pow((p.y - 85) / 80, 2.f))); return Colour{std::min(1.f, c.r * 1.05f + glow * .30f), std::min(1.f, c.g * 1.02f + glow * .27f), std::min(1.f, c.b * .95f + glow * .12f), c.a}; });
  sheet.over(back, 37, 14);

  // behind the characters: the rings the game draws around its secrets
  Canvas rings(330, 356); Canvas gold = coin, lum = lums; lum.recolour([](Colour c, Vec2 p) { float far_ = 1e9f; for (Vec2 m : {Vec2{378, 95}, {227, 80}, {95, 203}}) far_ = std::min(far_, (p - m).length()); return Colour{c.r, c.g, c.b, c.a * std::clamp((64 - far_) / 16, 0.f, 1.f)}; }); gold.recolour([](Colour c, Vec2) { return Colour{1, .95f, .62f, std::min(1.f, c.a * 1.25f)}; });
  rings.draw(gold, {364, 88}, {511, 236}, {{162, 156}, {2.15f, 2.15f}, 0, .8f}); rings.draw(gold, {200, 116}, {312, 226}, {{162, 156}, {1.05f, 1.05f}, .3f, .7f});
  sheet.over(rings, 26, 558);

  // a piece of a level, Murfy who holds it up, and somebody who already plays it
  Canvas art(745, 695), island(745, 695), figure = first, him(745, 695);
  auto block = [&](Vec2 c, Vec2 k, float turn) {
    Outline in; for (Vec2 p : {Vec2{-190, -190}, {190, -190}, {196, -20}, {172, 95}, {120, 150}, {82, 250}, {30, 215}, {-14, 300}, {-70, 210}, {-128, 180}, {-172, 80}, {-196, -20}}) in.push_back(c + Vec2{p.x * k.x, p.y * k.y}.turned(turn)); Canvas body(745, 695); body.draw(stone, {100, 60}, {900, 860}, {c, {.52f, .52f}, turn}); body.cut({in}); body.recolour([&](Colour q, Vec2 p) { float s = 1.15f - (p.y - c.y + 80) / 230; return Colour{q.r * s, q.g * s, q.b * s, q.a}; }); island.over(body);
    island.draw(grass, {0, 1048}, {512, 1530}, {c + Vec2{0, -52 * k.y}.turned(turn), k, turn});
  };
  block({205, 300}, {.72f, .42f}, -.1f); island.recolour([](Colour c, Vec2) { return Colour{std::min(1.f, c.r * 1.55f + .05f), std::min(1.f, c.g * 1.4f + .04f), std::min(1.f, c.b * 1.2f), c.a}; });
  figure.fill(mouth(), [](Vec2 p) { return blend({.33f, .07f, .08f}, {.13f, .02f, .05f}, (std::fabs(p.x - 305) + std::fabs(p.y - 300)) / 90); }); figure.cut(murfy()); const Canvas& teeth = figure; Canvas flap = first; flap.cut(wing());
  Canvas::Place there{{455, 425}, {1.42f, 1.42f}, .03f}; Canvas both(512, 512); both.draw(flap, {360, 290}, {460, 380}, {{440, 330}, {1, 1}, -.05f}); both.draw(flap, {360, 290}, {460, 380}, {{428, 352}, {.8f, .8f}, .45f}); both.over(teeth); him.draw(both, {112, 140}, {500, 508}, there);
  Canvas hero(745, 695); hero.draw(runner, {505, 72}, {792, 346}, {{190, 122}, {.72f, .72f}, -.08f});
  Canvas bits(745, 695); struct Bit { Vec2 a, b, at; float k, turn; }; for (Bit b : {Bit{{310, 25}, {446, 165}, {372, 62}, .92f, .1f}, Bit{{160, 15}, {294, 145}, {478, 50}, .95f, -.15f}, Bit{{30, 140}, {160, 266}, {586, 66}, .95f, .2f}, Bit{{310, 25}, {446, 165}, {684, 122}, .85f, .35f}}) bits.draw(lum, b.a, b.b, {b.at, {b.k, b.k}, b.turn});
  auto stand = [&](const Canvas& c, float rim, float shade) { art.over(c.grown(rim, 14, {.03f, .07f, .05f, shade}), 3, 7); art.over(c.grown(1, 2, {.05f, .09f, .05f, .8f})); art.over(c); };
  stand(island, 2, .55f); stand(hero, 1, .5f); art.over(bits); stand(him, 2, .6f);
  sheet.over(art, 277, 5);

  sheet.over(title(589, 214, frame), 429, 805); return true;
}

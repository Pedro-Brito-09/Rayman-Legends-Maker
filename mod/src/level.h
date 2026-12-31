// A custom level as its author sees it. It names things in the player's own game files and never contains them.
#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include "geom.h"
#include "value.h"

/** One of the things a movement does, one after the other. Places are counted from where the thing stands in the editor. */
struct Stride {
  enum Kind { Move, Circle, Wait, Jump, Signal, Shake, Effect };
  int kind = Move;
  Vec2 to{};          // Move, Jump: where to. Circle: its middle. Shake: how far to each side, and along which way
  float seconds = 2;  // Jump, Signal and Effect take no time
  float turn = 0;     // degrees. Move: how far it turns meanwhile. Circle: how far round it goes. Shake: how often a second
  float size = 1;     // Move: how big it is at the end of it. Effect: which one (effects.h)
  float in = .5f, out = .5f; // 0 to 1, how softly it starts and stops. Effect: `in` is 1 if it ends there instead
  std::vector<Vec2> shape{}; // Move, Circle and Jump of ground: how far each of its points is from its usual place at the end of it. Empty: none
  bool quick() const { return kind == Jump || kind == Signal || kind == Effect; }
  bool placed() const { return kind == Move || kind == Circle || kind == Jump; }
  bool operator==(const Stride&) const = default;
};
/** How a thing moves by itself while playing. */
struct Motion {
  enum Kind { None, Line, Circle, Spin, Steps };
  enum After { Back, Again, Stay }; // what comes after the last step
  static constexpr size_t MOST = 50;
  int kind = None;
  Vec2 to{8, 0};      // Line: how far it goes. Circle: where the centre is, from the thing.
  float seconds = 3;  // one way for Line, one turn for Circle and Spin
  float offset = 0;   // 0 to 1, where in the cycle it starts
  bool whole = false; // its whole group goes along, round the middle of that
  bool waits = false; // only starts once something linked to it sets it off
  std::vector<Stride> steps; int after = Back; // Steps
  struct Pose { Vec2 at; float turn = 0, size = 1; std::vector<Vec2> shape; }; // from where it stands in the editor
  struct Leg { Stride s; Pose a, b; float time() const { return s.quick() ? 0 : s.seconds; } };
  std::vector<Leg> round() const;  // all it does until it starts over, with the way back
  float length() const;            // seconds of one round
  bool loops() const { return kind == Steps ? after != Stay : !(kind == Line && waits); }
  Pose pose(float t, bool bare = false) const; // after that many seconds; bare: without its head start
  static float eased(float t, float in, float out); // how much of a move is done at `t` of it (both 0 to 1), when it speeds up over `in` of it and slows down over `out`
  void unfold();                   // into steps
  static Vec2 end(const Stride& s, Vec2 from);
  static int shakes(const Stride& s); // how often it goes to and fro: as many times each way, so that it ends where it began
  bool resizes() const { if (kind == Steps) for (auto& s : steps) if (s.kind == Stride::Move && s.size != 1) return true; return false; }
  bool shapes() const { if (kind == Steps) for (auto& s : steps) if (!s.shape.empty()) return true; return false; }
  /** A place on the outline of ground: between two of its points. */
  struct Spot { size_t a, b; float part; Vec2 on(const std::vector<Vec2>& v) const { const Vec2 p = a < v.size() ? v[a] : Vec2{}, q = b < v.size() ? v[b] : Vec2{}; return p + (q - p) * part; } };
  static std::vector<Spot> spots(const std::vector<struct GroundPoint>& of, const std::vector<Vec2>& at, bool closed);
  /** Step `k` got another shape or size: the steps after it that had the same as it in `was` keep to it. */
  void follow(const Motion& was, int k);
  void refit(const std::vector<struct GroundPoint>& was, const std::vector<struct GroundPoint>& now, bool closed); // the ground got other points
  bool effects() const { if (kind == Steps) for (auto& s : steps) if (s.kind == Stride::Effect) return true; return false; }
  bool signals() const { if (kind == Steps) for (auto& s : steps) if (s.kind == Stride::Signal) return true; return false; }
  template <class F> void bend(F way, bool mirror = false) { to = way(to); for (auto& s : steps) { s.to = way(s.to); for (auto& v : s.shape) v = way(v); if (mirror) s.turn = -s.turn; } }
  bool operator==(const Motion&) const = default;
};
struct GroundPoint { Vec2 at; int edge = 0; bool operator==(const GroundPoint&) const = default; };

struct Item {
  int id = 0;
  bool ground = false;
  std::string ref;    // "scene path#place in it", an example of this thing in a stock level
  std::string name;
  Vec2 pos; float z = 0, angle = 0; Vec2 scale{1, 1}; bool flip = false;  // not used by ground, whose points are absolute
  std::vector<GroundPoint> points; bool closed = true;
  std::vector<std::pair<std::string, Value>> settings; // "component/field/field" -> value
  std::vector<int> links;
  Motion motion;
  int group = 0;
  int parent = 0;     // the thing it is attached to: while playing it goes and turns along with that
  bool leaves = false; // and is gone when that is gone
  bool locked = false;
  bool operator==(const Item&) const = default;

  Vec2 centre() const;
  void shift(Vec2 by);
  const Value* setting(const std::string& path) const { for (auto& [k, v] : settings) if (k == path) return &v; return nullptr; }
  void set(const std::string& path, Value v);
  /** How much thicker a line that runs along `way` gets when it is scaled. */
  static float girth(Vec2 way, Vec2 scale);
};

struct Mood {
  static constexpr uint32_t PLAIN = 0xff808080, NONE = 0xff000000;
  uint32_t sky = 0xff1b3565, light = PLAIN, back = NONE;                                  // the light of the background; grey is neutral
  uint32_t midLight = PLAIN, midBack = NONE, foreLight = PLAIN, foreBack = NONE;          // where the players are, and in the foreground
  static constexpr float MIDDLE = -.9f, FORE = .9f;                                        // the depths from which these two hold, so that "Behind" (-1) and "In front" (1) are outside the middle
  bool split() const { return midLight != foreLight || midBack != foreBack; }
  float glow = 0, saturation = 1, contrast = 0, brightness = 0, blur = 0;
  bool oldTv = false, noise = false, fisheye = false, negative = false, mosaic = false;
  bool operator==(const Mood&) const = default;
};

/** How many lums each cup of the score screen takes, and how many Teensies there are to free. The game's own counter knows 3 and 10; for others we show a number, and for 0 nothing. */
struct Goals {
  int bronze = 150, silver = 300, gold = 600, teensies = 10;
  bool murphy = true; // whether he is everywhere, as in levels from before there were triggers for him. New ones start without
  bool critters = false; // whether he plays with the small creatures too
  /** Keeps every cup above the one before it. */
  void tidy() { bronze = std::clamp(bronze, 1, 99997); silver = std::clamp(silver, bronze + 1, 99998); gold = std::clamp(gold, silver + 1, 99999); teensies = std::clamp(teensies, 0, 999); }
  bool framed() const { return teensies == 3 || teensies == 10; }
  bool cups() const { return bronze != 150 || silver != 300 || gold != 600; }
  bool operator==(const Goals&) const = default;
};

struct Level {
  std::string name = "My level", author, about, online; // online: its number in the level browser
  int hard = 0; // how many skulls its maker gives it, 1 to 5; 0 for not said
  Mood mood;
  Goals goals;
  bool remix = false;            // others may open it in their editor once it is shared
  std::string music;             // a song's id, or empty
  std::string recap;             // what is behind the score screen: an id of recaps.h, or empty for the dark one
  std::string hub, under;        // hub: this level is one, and this is its key; under: the key of the hub it belongs to
  std::string cleared;           // the fingerprint its author last finished it with, from the start
  float time = 0;                // how long that took, in seconds
  std::vector<Item> items;
  int nextId = 1;
  bool operator==(const Level&) const = default;

  /** Whether `id` hangs on `on`, straight or through others, or is it. */
  bool hangs(int id, int on) const { for (size_t k = 0; id && k <= items.size(); k++) { if (id == on) return true; const Item* i = find(id); id = i ? i->parent : 0; } return false; }
  /** Those that go along with the movement of `i`: all of its group when that moves as one, else only itself. */
  std::vector<int> crew(const Item& i) const { std::vector<int> r{i.id}; if (i.motion.whole && i.motion.kind && i.group) for (auto& o : items) if (o.group == i.group && o.id != i.id) r.push_back(o.id); return r; }
  /** The point a movement is counted from and turns around: the middle of the thing, or of its group. */
  Vec2 pivot(const Item& i) const;
  /** The one of a group whose movement takes all of it along, or null. */
  const Item* leader(int group) const { if (group) for (auto& i : items) if (i.group == group && i.motion.whole && i.motion.kind) return &i; return nullptr; }
  /** Whether its own movement waits because its whole group moves as one. */
  bool rests(const Item& i) const { const Item* l = i.group ? leader(i.group) : nullptr; return l && l != &i && l->id != i.id && crew(*l).size() > 1; }
  /** These things and all that is attached to them. */
  std::vector<int> family(std::vector<int> ids) const { bool more = std::any_of(items.begin(), items.end(), [](const Item& i) { return i.parent; }); while (more) { more = false; for (auto& i : items) if (i.parent && std::find(ids.begin(), ids.end(), i.parent) != ids.end() && std::find(ids.begin(), ids.end(), i.id) == ids.end()) { ids.push_back(i.id); more = true; } } return ids; }
  Item* find(int id) { for (auto& i : items) if (i.id == id) return &i; return nullptr; }
  const Item* find(int id) const { return const_cast<Level*>(this)->find(id); }
  Item& add(Item i) { i.id = nextId++; if (i.ground) i.pos = {}; items.push_back(std::move(i)); return items.back(); }

  static constexpr size_t MOST = 8u << 20; // bytes of a level file
  std::string save() const;
  /** Changes with anything that could make the level easier or harder. */
  std::string fingerprint() const;
  int lums = -1; bool all = false; // what was picked up in that run, and whether every Teensy was freed; only kept on this PC. -1: not known
  bool proven() const { return !cleared.empty() && cleared == fingerprint(); }
  /** Whether it may be shared: a hub needs no finish. */
  bool shareable() const { return !hub.empty() || proven(); }
  /** Rejects anything malformed or too large, so files from strangers are safe to open. */
  bool load(const std::string& text, std::string& error);
};

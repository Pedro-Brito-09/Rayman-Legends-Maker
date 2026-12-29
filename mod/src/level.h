// A custom level as its author sees it. It names things in the player's own game files and never contains them.
#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include "geom.h"
#include "value.h"

/** How a thing moves by itself while playing. */
struct Motion {
  enum Kind { None, Line, Circle, Spin };
  int kind = None;
  Vec2 to{8, 0};      // Line: how far it goes. Circle: where the centre is, from the thing.
  float seconds = 3;  // one way for Line, one turn for Circle and Spin
  float offset = 0;   // 0 to 1, where in the cycle it starts
  bool waits = false; // only starts once something linked to it sets it off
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
  bool locked = false;
  bool operator==(const Item&) const = default;

  Vec2 centre() const;
  void shift(Vec2 by);
  const Value* setting(const std::string& path) const { for (auto& [k, v] : settings) if (k == path) return &v; return nullptr; }
  void set(const std::string& path, Value v);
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
  bool murphy = true; // whether he comes to help when there is something he can work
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
  std::string cleared;           // the fingerprint its author last finished it with, from the start
  float time = 0;                // how long that took, in seconds
  std::vector<Item> items;
  int nextId = 1;
  bool operator==(const Level&) const = default;

  Item* find(int id) { for (auto& i : items) if (i.id == id) return &i; return nullptr; }
  const Item* find(int id) const { return const_cast<Level*>(this)->find(id); }
  Item& add(Item i) { i.id = nextId++; if (i.ground) i.pos = {}; items.push_back(std::move(i)); return items.back(); }

  static constexpr size_t MOST = 8u << 20; // bytes of a level file
  std::string save() const;
  /** Changes with anything that could make the level easier or harder. */
  std::string fingerprint() const;
  int lums = -1; bool all = false; // what was picked up in that run, and whether every Teensy was freed; only kept on this PC. -1: not known
  bool proven() const { return !cleared.empty() && cleared == fingerprint(); }
  /** Rejects anything malformed or too large, so files from strangers are safe to open. */
  bool load(const std::string& text, std::string& error);
};

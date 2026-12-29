// Everything that can be placed, and fresh copies of it out of the player's own archive.
#pragma once
#include <map>
#include <memory>
#include "archive.h"
#include "geom.h"
#include "scene.h"

struct Entry {
  enum Kind { Object, Ground, Line, Scenery } kind; // Line: ground that is normally not closed
  std::string group, name, ref, file; // group is empty for things outside the main palette
  int uses;                            // how often stock levels use it
  int pictures;                        // scenery: how many pictures the set has
  float size;                          // the usual scale
  /** The game draws a few things the same way round, whatever one asks for. */
  bool oneWay() const { return name == "Flying dragon" || name == "Moving spikes" || name == "Spiky shell" || name == "Giant moray" || dig(); }
  /** A block to dig through: always upright, and made of whole metres. */
  bool dig() const { return file.find("/components/digregion") != std::string::npos; }
  /** Its scale is its size in metres, around its middle. */
  bool metres() const { return name == "Camera zone" || dig(); }
  int first; float start;              // scenery: the picture (-1 = as in the stock level) and the scale it starts with
  bool sized = false; Vec2 lo{}, hi{}; // what shows of it at scale 1, seen from its own place
  bool tested() const { return !group.empty(); }
};

class Catalog {
public:
  /** `gameFolder` holds Bundle_PC.ipk. */
  bool open(const std::wstring& gameFolder);
  const std::vector<Entry>& entries() const { return entries_; }
  /** How many things the main palette has. */
  size_t tested() const { size_t n = 0; for (auto& e : entries_) n += e.tested(); return n; }
  const Entry* find(const std::string& ref) const;
  /** By its name in the main palette. */
  const Entry* named(const char* name) const;
  /** Whether the game has this file, by the name scenes call it. */
  bool has(const std::string& path) const { std::string p = "cache/itf_cooked/pc/" + path + ".ckd"; return archive_.entries().count(p) || always_.entries().count(p); }
  /** The stock example a ref names, or null. Kept in memory for the session. */
  const Value* example(const std::string& ref);
  /** Whether the game draws nothing for this thing: sounds, triggers, cameras, movers. Effects count too, as they come and go. */
  bool unseen(const Entry& e);
  /** A whole stock scene, or null. Good until the next few are asked for. */
  const Value* scene(const std::string& path);
  SceneCodec& codec() { return *codec_; }

private:
  Archive archive_, always_; // what the game keeps loaded has an archive of its own
  std::unique_ptr<SceneCodec> codec_;
  std::vector<Entry> entries_;
  std::map<std::string, size_t> byRef_;
  std::map<std::string, Value> examples_;
  std::map<std::string, bool> unseen_;
  std::map<std::string, Value> scenes_;
  std::vector<std::string> recent_;
};

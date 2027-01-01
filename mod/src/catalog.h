// Everything that can be placed, and fresh copies of it out of the player's own archive.
#pragma once
#include <deque>
#include <map>
#include <memory>
#include "archive.h"
#include "geom.h"
#include "pack.h"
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
  bool metres() const { return zone() || noise() || defeat() || dig(); }
  /** Something flat the game draws itself: ground, lines and scenery. */
  bool flat() const { return kind != Object; }
  /** Goes off when the enemies in its box are beaten. */
  bool defeat() const { return file.find("/multipleevent_trigger.tpl") != std::string::npos; }
  bool zone() const { return file.find("/cameramodifier") != std::string::npos; }
  /** A background noise that fades out around its box. */
  bool noise() const { return file.find("/triggerinterpolator_") != std::string::npos; }
  int first; float start;              // scenery: the picture (-1 = as in the stock level) and the scale it starts with
  bool stretch = false;                // scenery: it can be drawn between two points instead, as long as one likes
  std::string also;                    // names of the pictures it is made of
  bool sized = false; Vec2 lo{}, hi{}; // what shows of it at scale 1, seen from its own place
  bool area = false; Vec2 from{}, to{}; // a trigger: the box the players have to be in, at scale 1, seen from its own place
  /** Its size means nothing, neither to the game nor to the eye. */
  bool point() const;
  bool tested() const { return !group.empty(); }
  const char* family = nullptr;        // it is one of several kinds of the same thing (kinds.h)
  std::string pack;                    // it came with this asset pack (pack.h)
  bool gone = false;                   // which is no longer installed
  bool first_ = false;                 // the one of them the palette shows
  /** Whether the palette has it, and under which name. */
  bool offered() const { return (tested() || (!pack.empty() && !gone)) && (!family || first_); }
  std::string title() const { return family && first_ ? family : name; }
};

class Catalog {
public:
  /** `gameFolder` holds Bundle_PC.ipk. */
  bool open(const std::wstring& gameFolder);
  const std::deque<Entry>& entries() const { return entries_; } // a deque, as others keep pointers to entries while packs add more
  /** How many things the main palette has. */
  size_t tested() const { return tested_; }
  const Entry* find(const std::string& ref) const;
  /** By its name in the main palette. */
  const Entry* named(const char* name) const;
  /** The kind (kinds.h) whose template ends like this. */
  const Entry* kind(const char* file) const;
  /** Whether the game has this file, by the name scenes call it. */
  bool has(const std::string& path) const { std::string p = "cache/itf_cooked/pc/" + path + ".ckd"; return archive_.entries().count(p) || always_.entries().count(p); }
  /** Asset packs: puts what they bring into the list, and takes out what is gone. closePacks() lets go of their archive. */
  /** What went wrong the last time a file that is there could not be read. */
  const std::string& trouble() const { return trouble_; }
  void openPacks(const std::wstring& gameFolder); void closePacks() { mods_.close(); }
  const std::vector<Pack>& packs() const { return packs_; }
  /** The pack that brought this file, or null. */
  const Pack* pack(const std::string& file) const { for (auto& p : packs_) if (p.has(file)) return &p; return nullptr; }
  /** The pack with the sound a level calls "@...", or null. */
  const Pack* tone(const std::string& name) const { const std::string f = pack::soundFile(name); const Pack* p = f.empty() ? nullptr : pack(f); return p && p->loud() ? p : nullptr; }
  /** Whether the thing a ref names is there, in the game or in a pack. */
  bool knows(const std::string& ref) { return find(ref) || example(ref); }
  /** The stock example a ref names, or null. Kept in memory for the session. */
  const Value* example(const std::string& ref);
  /** What a thing is made after, as far as it can be read. Null for ground and for templates that say nothing to us. */
  struct Recipe { Bytes file; SceneCodec::Parts parts; };
  const Recipe* recipe(const std::string& ref);
  bool read(const std::string& path, Bytes& out) { const std::string file = "cache/itf_cooked/pc/" + path + ".ckd"; return archive_.read(file, out) || always_.read(file, out) || mods_.read(file, out); }
  /** What a setting is before anyone changes it: "class/field" of the thing, or with a ~ in front of its template. */
  const Value* stock(const std::string& ref, const std::string& where);
  /** Whether the game draws nothing for this thing: sounds, triggers, cameras, movers. Effects count too, as they come and go. */
  bool unseen(const Entry& e);
  /** The name of the icon (sign.h) for a thing: its own drawing, else by the tags in its file, else by what its file is called. */
  const std::string& mark(const Entry& e);
  /** A whole stock scene, or null. Good until the next few are asked for. */
  const Value* scene(const std::string& path); bool standIn(const std::string& path, Value& out);
  SceneCodec& codec() { return *codec_; }

private:
  std::vector<Pack> packs_;
  Archive archive_, always_, mods_; // what the game keeps loaded has an archive of its own
  std::unique_ptr<SceneCodec> codec_;
  std::deque<Entry> entries_; size_t tested_ = 0;
  std::map<std::string, size_t> byRef_;
  std::map<std::string, Value> examples_; std::map<std::string, std::unique_ptr<Recipe>> recipes_;
  std::map<std::string, bool> unseen_; std::map<const Entry*, std::string> marks_;
  std::map<std::string, Value> scenes_; std::map<std::string, unsigned long long> missed_; // scenes that are there but could not be read, and when they may be tried again
  std::string trouble_;
  std::vector<std::string> recent_;
};

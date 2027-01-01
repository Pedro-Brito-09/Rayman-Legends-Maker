// Opens scenes made with other tools, such as Ubi-Canvas, as levels for this editor.
#pragma once
#include <map>
#include <memory>
#include <mutex>
#include "cook.h"

struct ImportReport {
  int objects = 0, grounds = 0, moving = 0;
  int unknown = 0;     // of a kind this game does not have
  int still = 0;       // moved in a way the editor cannot do; they stand still
  int stepped = 0;     // of the moving ones, how many go in steps
  int simplified = 0;  // had details that did not fit
  int cut = 0;         // left out because a level holds 5,000 things
  std::map<std::string, int> missing, why; // why: what was in the way of the ones that stand still
  int checked = 0, astray = 0;             // ground whose place the game had noted down, and how much of it ended up elsewhere
  bool start = false, exit = false;
};
/** A place to read files from: an .ipk, a folder with a game's folders in it, or one scene. */
class ImportSource {
public:
  bool open(const std::wstring& path);
  /** `path` as the game writes it, without "cache/itf_cooked/pc/" and ".ckd". */
  bool read(const std::string& path, Bytes& out);
  const std::vector<std::string>& scenes() const { return scenes_; }
private:
  Archive archive_;
  bool packed_ = false;
  std::map<std::string, std::wstring> files_;
  std::vector<std::string> scenes_;
};
class Importer {
public:
  explicit Importer(Catalog& c) : catalog_(c), cook_(c) {}
  bool open(ImportSource& from, const std::string& scene, Level& out, std::string& error);
  bool convert(const Value& scene, ImportSource* from, Level& out);
  const ImportReport& report() const { return report_; }
private:
  struct Place { Vec2 at; float z = 0, angle = 0; Vec2 scale{1, 1}; bool flip = false; Vec2 point(Vec2 p) const; float turn(float a) const { return flip ? angle - a : angle + a; } };
  struct Tie { int kind = 0; Motion motion; const Value* kids = nullptr; }; // 0: not a mover, 1: one the editor can do, 2: another, 3: no mover but a thing
  struct Scope; struct Knot { int id; std::string to; Scope* scope; bool leaves; }; std::vector<Knot> knots_; // what is attached to things
  struct Scope { Scope* up = nullptr; std::map<std::string, std::vector<int>> things; std::map<std::string, Scope*> inside; std::map<std::string, const Value*> actors; };
  struct Wish { int from; const Value* path; Scope* scope; const Value* tags = nullptr; };
  void route(const Wish& w, const std::vector<int>& to);
  void walk(const Value& scene, const Place& p, Scope& s, const Motion* moved, int depth);
  void object(const Value& a, const Place& p, Scope& s, const Motion* moved);
  void frieze(const Value& f, const Place& p, Scope& s, const Motion* moved);
  void differences(Item& i, const Value& want);
  Tie tie(const Value& t, const Place& p, Scope& s, Vec2 at);
  const Entry* entry(const std::string& file);
  Scope* scope(Scope* up);
  Catalog& catalog_; Cook cook_; ImportSource* from_ = nullptr; Level level_; ImportReport report_;
  std::map<std::string, const Entry*> byFile_; std::vector<std::unique_ptr<Scope>> scopes_; std::vector<Wish> wishes_; std::vector<std::unique_ptr<Value>> loaded_; std::vector<std::pair<double, int>> starts_;
  struct Lamp { float z; bool ownFront, ownBack; uint32_t front, back; }; std::vector<Lamp> lamps_; // what starts the light anew at some depth
};

/** Looks for scenes, and opens one, on a thread of its own. */
class ImportJob {
public:
  struct Found { std::wstring file; std::string scene, from; bool added; }; // added: the game itself has no such scene
  struct State { std::mutex lock; bool busy = false, done = false, listed = false; std::vector<Found> found; Level level; ImportReport report; std::string error; };
  void look(const std::wstring& game);
  void open(const std::wstring& game, const Found& f);
  State& state() { return *s_; }
private:
  std::shared_ptr<State> s_ = std::make_shared<State>();
};

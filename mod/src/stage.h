// Keeps the running game in step with the level being edited: compares the two each frame and changes only what differs.
#pragma once
#include <map>
#include <memory>
#include <set>
#include "bridge.h"
#include "cook.h"
#include "film.h"
#include "race.h"

class Stage {
public:
  enum State { Off, Loading, Editing, Starting, Playing };
  Stage(Cook& cook, std::wstring gameFolder);
  State state() const { return state_; }
  /** Loads the level into the game, standing still, ready to edit. */
  /** While editing: stands the backdrop of a score screen in the level, in place of the one before; an empty name only takes that away. */
  bool backdrop(const std::string& scene, Vec2 at);
  bool edit(const Level& l);
  /** The same by way of an empty level, so that the game reads files anew that it has loaded already. */
  bool editAnew(const Level& l);
  /** While editing: shows effects and plays sounds (see Cook::demo) at a place of its own far from the level, where the camera has to be. Time runs meanwhile, which the level does not notice as nobody looks at it. */
  static constexpr Vec2 DEMO{0, 6000}; bool demo(const std::vector<int>& effects, const std::string& tone); void endDemo(); double demoLasts() const { return cook_.lasts; }
  /** Loads the level for playing. `from` moves the start. */
  bool play(const Level& l, const Vec2* from = nullptr, std::vector<int> exits = {}, bool watch = false, bool countdown = false);
  /** Whether the players are held at the start: from loading or restarting the level until the clock runs. Everybody begins standing still, so no run has a lead over another. */
  bool holding() const { return !watching_ && !menu_ && (state_ == Starting || (state_ == Playing && (again_ || wait_ != Wait::Over))); }
#ifdef EDITOR_TEST
  std::string waiting() const { char b[80]; snprintf(b, sizeof b, "step %d, calm %.2f, waited %.2f, menu %d", int(wait_), calm_, waited_, menu_); return b; }
#endif
  /** The seconds until they may go, while 3, 2, 1 is counted; otherwise 0. */
  static constexpr double COUNT = .25; // how long each of 3, 2, 1 and GO shows, in seconds
  /** How many of 3, 2, 1 are left, with the part of the one that shows. */
  double countdown() const { return state_ == Playing && !again_ && !menu_ && wait_ == Wait::Count ? left_ / COUNT : 0; }
  /** After play(): nobody plays, the runs in `race` are watched instead. The one who asked says each frame where they are. */
  void watchAt(double seconds) { watchAt_ = seconds; }
  /** Lets go of the game. Saving stays off: what was picked up in custom levels must not end up in the player's progress. */
  void leave();
  /** Call every frame. `extra` are shown as well, like the things about to be placed. `busy` puts off changes that need an object to be made anew, as while dragging. */
  void frame(const Level& l, const std::vector<const Item*>& extra, bool busy);
  /** True once after the player walked out of the level through the exit. */
  /** Ends the run as an exit does, that many seconds after its start. */
  void complete(double at) { reached_ = finished_ = true; reachedAt_ = std::max(at, .001); }
  /** Another number for each time the level begins anew. */
  unsigned run() const { return turn_ * 1000 + runs_; }
  /** Makes a thing anew although nothing about it changed, except for what it shows. */
  void renew(int id) { if (auto v = live_.find(id); v != live_.end()) { v->second.stale = true; v->second.since = 0; } }
  bool finished() { bool f = finished_; finished_ = false; return f; }
  /** Whether a player got to an exit, rather than leaving through the menu. */
  bool reachedExit() const { return reached_; }
  /** The space a thing takes up, from the game: its middle seen from the thing's own place, and half its size, before the thing is turned. False if it is not known yet. */
  bool measured(const Item& i) const; // as it looks now
  bool box(const Item& i, Vec2& mid, Vec2& half) const;
  /** True once the sky and light on the screen are `m`. */
  bool settled(const Mood& m) const { return moodNext_.empty() && mood_ == m; }
  const std::string& error() const { return error_; }
  /** Seconds since playing began, also after the exit was reached. */
  double clock() const { return playTime_; }
  /** What was picked up in this run until the level was left: the lums of everybody together, and whether every Teensy of the level was freed (never if it has none). */
  struct Haul { int lums = -1; bool all = false; };
  Haul haul() const { return {got_.lums, teensies_ > 0 && got_.freed >= teensies_}; }
  float playTime() const { return float( reached_ ? reachedAt_ : playTime_); }

  /** How far a thing that moves by itself, also while editing, is from its own place right now. */
  Vec2 drift(const Item& i) const;
  /** Whether the picture of a piece of ground covers `w`; see bridge::covers. */
  int covers(const Item& i, Vec2 w, float reach, bool (*solid)(const std::string&, Vec2)) const;
  std::set<int> hidden; // left out while editing
  bool reeling = false; // the timeline is moving things along: what would have to be made anew for that stays where it is
  Race race;            // records what is played, and shows ghosts

private:
  bool alive_ = false, counters_ = false; /* something is being shown, and the game's counters are hidden since */ std::vector<Vec2> rest_; /* where the players were before it */ std::map<std::string, Strip> films_, filmed_; Strip filmOf(const std::string& ref); void flip(const std::vector<bridge::Object>& all); // objects that show several pictures: by their scene, and by their name while playing
  struct Live { Item shown; std::string name, coming; bool failed = false, stale = false; Item comingItem; Vec2 drift; DWORD since = 0, born = 0; void* at = nullptr; void* piece = nullptr; std::vector<void*> parts; void* met = nullptr; Vec2 came; bool cameFlip = false; }; // met: which one `came` like this, its size and side then
  /** Removes everything that was added while editing and is no longer wanted. The game would keep it, even in the next level. */
  void sweep();
  /** Ghosts have to go before their level does. */
  void endRace();
  bool write(const char* name, const Bytes& b);
  bool load(const Level& l, bool play, const Vec2* from);
  bool writeTemplates();
  /** Tells the log once about a thing that the game does not show. */
  void absent(int id, const Item& i, const char* why); std::set<int> absent_;
  void respawn(Live& v, const Item& i);
  void drop(const std::string& name, void* at, void* piece, const std::vector<void*>& parts);
  void moved(Live& v, const Item& i);
  Cook& cook_;
  std::wstring game_, folder_; std::set<std::string> templates_; // written already
  State state_ = Off;
  std::map<int, Live> live_;
  /** What a thing takes up when it is not turned, stretched or flipped. The game only tells the upright box around it as it stands. `sure`: seen while it stood straight. */
  struct Shape { std::string ref; std::vector<std::pair<std::string, Value>> settings; Vec2 mid, half; bool sure = false; };
  void learn(const Item& i, const bridge::Object& o);
  std::map<int, Shape> shapes_;
  Mood mood_, moodComing_; std::string moodName_ = "level", moodNext_; DWORD moodSince_ = 0;
  std::map<void*, int> partOf_;
  std::set<std::string> gone_;             // names already removed
  unsigned runs_ = 0, loads_ = 0, serial_ = 0, turn_ = 0;
  std::string file_, error_, before1_, before2_; // before..: the names of the last two level files
  DWORD ready_ = 0, began_ = 0, last_ = 0;
 public:
  static inline bool failNext = false; static inline DWORD slowPc = 0; // ms more until a level counts as loaded, for tests
 private:
  std::unique_ptr<Level> next_; // what comes after the empty level
  int frames_ = 0;          // since `ready_`
  bool sawLoading_ = false; // the loading screen has been up since `began_`
  bool placed_ = false; // things were put back where they belong since the level opened
  struct Bent { Item own; std::vector<Vec2> base, now; std::vector<Motion::Spot> on; float sign = 1; void* at = nullptr; }; std::vector<Bent> bent_; void bend(const std::vector<bridge::Object>& all); // ground whose points move while playing. (bends.cpp)
  struct Job { Cook::Job what; int done = 0; }; std::vector<Job> jobs_; std::string helped_; void help(const std::vector<bridge::Object>& all); // Murphy goes to what is closest
  std::vector<std::pair<std::string, int>> ties_; void untie(const std::vector<bridge::Object>& all); // what disappears with what
  bool finished_ = false, reached_ = false, there_ = false, sure_ = false, again_ = false; // `again_`: the game restarts the level. `sure_`: the exits say themselves whether somebody went in
  std::vector<std::string> exits_;
  bridge::Haul got_, before_; int teensies_ = 0; // before_: what the game still had from an earlier run when this one began
  void count(bool running);
  bool look_ = false; // the level being loaded is only for watching
  DWORD restartAt_ = 0; // since when the level is being restarted
  bool watching_ = false; double watchAt_ = 0; Vec2 aside_; // aside_: where the players wait meanwhile
  /** Settle: until everybody has landed. */
  enum class Wait { Settle, Count, Over } wait_ = Wait::Over; bool counts_ = false, menu_ = false; unsigned menuSteps_ = 0; double left_ = 0, calm_ = 0, waited_ = 0; std::vector<Vec2> stood_;
  void settle() { wait_ = Wait::Settle; calm_ = waited_ = 0; stood_.clear(); }
  bool begin(double step);
  double playTime_ = 0, reachedAt_ = 0, exact_ = 0;
};

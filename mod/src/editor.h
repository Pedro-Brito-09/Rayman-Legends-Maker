// The level editor: what the mouse and keys do, and the panels around it.
#pragma once
#include <atomic>
#include <memory>
#include <optional>
#include "doors.h"
#include "gallery.h"
#include "online.h"
#include "photo.h"
#include "presence.h"
#include "pictures.h"
#include "stage.h"
#include "import.h"
#include "market.h"
#include "share.h"
#include "store.h"
#include "ui.h"

Motion motionOf(const Moving& w);
class Editor {
public:
  explicit Editor(const std::wstring& gameFolder);
  /** Presses "any button" on the title screen for the player, who has asked for the editor. */
  bool pressing() const { return pressing_; }
  /** Before a run begins the game hears nothing but the way into its pause menu. */
  /** The button of the suitcase, on the keyboard and on a gamepad. While somebody stands under the painting of a level it opens the page of that level instead. */
  static constexpr int SUITCASE = 'P'; static constexpr uint16_t SUITCASE_PAD = 0x8000;
  bool takesSuitcase() const { return atPainting_; }
  bool holding() const { return stage_ && !open() && stage_->holding(); }
  bool open() const { return open_ || watching_; } // the game hears no keys, mouse or gamepad meanwhile
  bool wantsKeys() const { return open(); }
  void frame(IDirect3DDevice9* dev, const Input& in, float clientW, float clientH);
  void lookForUpdate(bool asked = false);
  void deviceLost() { ui_.release(); gfx_.release(); pictures_.release(); photos_.release(); dropper_.release(); }

private:
  enum class Tool { Select, Draw, Place, Link, Attach };
  struct Run { std::string name; Replay run; };
  enum class Page { None, Levels, New, Mood, Help, Level, Confirm, Browse, Details, Hidden, Link, Account, Profile, Preset, Import, Pause, Settings, Rate, Hello, Changes, Recap, Assets, Needs, Share, Pick, COUNT };
  enum class Drag { None, Pan, Move, Box, Point, Turn, Size, Path, Chain, Rect, Resize, Orbit, Depth, Whole };
  /** Which handles the selection has. Usual: the small ones for turning and resizing on its frame. The others: big ones for one job, also for several objects at once and for ground. */
  enum class Grips { Usual, Move, Turn, Size };
  enum Grip { NoGrip, Across, Upward, Middle, Ring };
  struct Gizmo { Vec2 at; float z = 0, angle = 0, length = 0; const char* no = nullptr; /* why it has none */ Vec2 way(int grip) const { return (grip == Across ? Vec2{1, 0} : Vec2{0, 1}).turned(angle); } };
  bool gizmo(Gizmo& g) const;
  Grip gripAt(const Gizmo& g, Vec2 mouse) const;
  void pullWhole(Vec2 w), drawGizmo(), gripBar(), setGrips(Grips g);
  Vec2 middle() const; // of all that is selected
  Grips grips_ = Grips::Usual; int grip_ = NoGrip; float pulled_ = 0; Gizmo held3_;
  struct Bounds { Vec2 lo, hi; };

  // editor.cpp: the level and the view on it
  void step(IDirect3DDevice9* dev, const Input& in, float clientW, float clientH);
  bool ready();
  void toggle();
  void welcome(float dt);           // the ways in from the game itself
  void startEditing();
  void backToGame();
  /** Sees to it that the player's own save is in the game: before the editor opens, and again after it was left. */
  void mindSave(float dt);
  void settle(Item& i);
  Vec2 heart(const Item& i) const;                                  // from its place to the middle of what shows, for scenery whose picture stands beside its place
  template <class F> void steady(Item& i, F change) { Vec2 was = heart(i); change(); i.pos = i.pos + was - heart(i); } // turns, mirrors or resizes it around that middle
  bool floor(const Item& g) const;
  std::vector<float> floors(float x) const;
  void drop(); std::set<int> falling_;
  void findStart();
  void play(bool here, bool watch = false);
  static std::string clock(double seconds);  // like 1:02.345
  Level themed(int theme);                 // a short level in one of the looks
  void newLevel(int theme, const std::string& name);
  bool openLevel(const std::wstring& file, bool anyway = false); // anyway: also without the assets it needs
  void save(bool copy = false);
  void saveItself();
  void keepSaved(float dt);
  void say(const std::string& s, bool bad = false) { message_ = s; messageBad_ = bad; messageTime_ = 4; messageAge_ = 0; ui_.noise(bad ? Sound::Bad : Sound::Toast); if (bad) logf("! %s", s.c_str()); }
  void toast(float dt);
  /** Big letters across the screen, with the time counting up, and paper flying. */
  void cheer(const std::string& title, double time) { cheer_ = title; cheerTime_ = time; cheerAge_ = 0; }
  void drawCheer(float dt);
  bool countIn(float dt); void drawCount(); int counted_ = 0; float countAge_ = 9; // 3, 2, 1, and 0 for GO
  bool countTeensies(float dt);
  void teensyCount(int n, int of, float in, float hop);
  float teensyIn_ = 0, teensyHop_ = 0; int teensySeen_ = 0;
  void remember();
  void undo(bool redo);
  Vec2 world(float x, float y) const;
  Vec2 screen(Vec2 w) const { return screen(w, cam_.depth); }
  /** cam_ is the place the view turns around, at a depth of its own in the 3D view, and how far away from it the eye is. This is the eye itself.
      The "main plane" of the sums here stands at that depth, so in the normal view it is the one the players are on. */
  bridge::Camera eye() const;
  /** Turns the view to the side, or straight again. */
  void aside(bool on);
  /** Where the handle is that moves the selected thing nearer or further away; false when that cannot be seen from here. */
  bool depthHandle(Vec2& from, Vec2& to) const;
  // Things behind or before the main plane are drawn smaller or bigger, and closer to or further from the middle of the view.
  float deep(float z) const { float e = eye().z; return (e - cam_.depth) / std::max(1.f, e - z); }
  Vec2 onto(Vec2 p, float z) const { bridge::Camera e = eye(); Vec2 c{e.x, e.y}; return c + (p - c) * deep(z); }        // where something at depth z shows, on the main plane
  Vec2 under(Vec2 w, float z) const { bridge::Camera e = eye(); Vec2 c{e.x, e.y}; return c + (w - c) * (1 / deep(z)); }  // what is there at depth z, for a place on the main plane
  Vec2 screen(Vec2 p, float z) const;
  /** How far in front of the eye something is; less than nothing when it lies behind. */
  float ahead(Vec2 p, float z) const;
  /** A line at depth z, only the part that lies in front of the eye. */
  void edge(Vec2 a, Vec2 b, float z, float width, uint32_t c);
  float unit() const;                      // screen units per metre
  Vec2 snap(Vec2 w) const;
  /** The box around a thing, turned as it is. For ground, whose points are absolute, it stands upright. */
  struct Box { Vec2 at, half; float angle; Vec2 point(float x, float y) const { return at + Vec2{half.x * x, half.y * y}.turned(angle); } }; // point: -1 to 1 in both directions
  Box box(const Item& i) const; Box home(const Item& i) const;
  Bounds bounds(const Item& i) const; // upright, around that
  bool hits(const Item& i, Vec2 w, float& size) const;
  int pick(Vec2 w, bool next);
  // What is in the level (placed.cpp).
  int covers(const Item& i, Vec2 w, float reach) const;
  int shows(const Item& i, const Box& b, Vec2 w, float reach) const;
  static constexpr float LOOSE = 1e6f; // and more than this for the empty corners of a box, beside what is drawn
  static constexpr float VAST = 1e9f; // and more than this for what shows of something very large
  static constexpr float ROOM = 1e8f; // hits() says more than this for the empty inside of a zone
  bool faint(const Entry& e) const; float badge(const Item& i) const; int nameAt() const; bool roomy(int id, Vec2 w) const; void veil(const std::vector<int>& ids, bool away); void levelList(float x);
  mutable std::map<const Entry*, bool> faint_; std::vector<std::pair<Rect, int>> labels_; // labels_: the names that show in the level, and whose
  static bool finds(const std::string& a, const std::string& b); bool names_ = true, inLevel_ = false, fromList_ = false; int room_ = 0, follow_ = 0; float followFor_ = 0; std::vector<int> listSeen_; std::set<std::string> wide_; // inLevel_: the third tab. room_: selected if this click is no drag. follow_: the list scrolls to this one. wide_: the open parts of the list
  bool reaching() const { return ui_.in.reach && !ui_.typing(); } // X held: locked objects can be clicked too, and come first
  void keys();
  void mouse(), handle();
  void camera();
  void look(Bounds b, float z = 0);
  void overlay(), marks();
  void drawItem(const Item& i, bool selected, bool hovered);
  void arrow(Vec2 a, Vec2 b, uint32_t c, float width);
  void outline(const Item& i, uint32_t c, float width);
  Vec2 turner(const Box& b, float z) const; // the handle that turns it, on the screen
  bool selected(int id) const;
  void select(int id, bool add);
  Item* only();
  /** The one whose movement is worked on: the only chosen thing, or the one that leads the chosen group. */
  const Item* rider() const; Item* rider() { return const_cast<Item*>(std::as_const(*this).rider()); }
  int crowd() const; // the group that is chosen, all of it and nothing else, or 0
  void inspectCrowd(float x, float& y, float w);
  void eraseSelected();
  void copy();
  void paste();
  void duplicate(); bool called(const Entry& e, const std::string& q) const; bool sprinkle(Vec2 w); std::vector<int> twins_; Vec2 twinsOf_; std::optional<Vec2> sprinkled_;
  void group(bool on);
  void align(int how);
  /** Mirrors, turns or resizes all that is selected as if it were one thing. */
  void whole(bool mirror, float turn, float size);
  void alike(); float placedRow(float x, float y);
  std::vector<Store::Entry> older_; void goLevelPage(); void olderRows(float x, float y, float w); void usedNow(const Entry& e); std::vector<const Entry*> lately() const; void pickUp(); int picture(const Item& i); void flick(int by); static int layer(const Item& i); bool tucked(const Item& i) const; void hiding(); void drawHidden(); void drawGoing(const Item& i, bool sel); // view.cpp
  int veils_ = 0; std::set<int> veiled_, folded_; // folded: what hangs on these is not listed; hidden while editing: layers, one bit each, and single things

  // presets.cpp: groups of things placed with one click
  struct Preset { std::string name, tip; std::wstring file; std::vector<Item> items; };
  void readPresets();
  void askPreset();
  void presetPage(Rect r);
  void usePreset(const Preset& p);
  void moveStamp(Vec2 w);
  void numberStamp();
  void placeStamp();
  float presetRows(float x, float y, const std::string& find);

  void usePalette(const Entry& e);
  Item make(const Entry& e, Vec2 at);
  /** Its settings as they are on a thing just placed. */
  void freshen(Item& i, const Entry& e);
  void finishDrawing();
  void cancel();
  std::vector<std::string> problems();
  /** How many Teensies a player can free: placed ones, and those that come with a cage. */
  int teensies() { return int(teensyPlaces().size()); }
  /** The same as the game counts them: two with one place are one. */
  int teensiesToFree() { std::set<int> at; for (auto& [id, n] : teensyPlaces()) at.insert(n); return int(at.size()); }
  bool holdsTeensy(const Item& i);
  /** The place in the counter of each Teensy, by the object that is it or brings it. */
  std::map<int, int> teensyPlaces();
  void numberTeensies(const std::vector<int>& fresh); // gives new ones the places after the last
  void roomFor(int teensies);                         // changes the counter, and moves the places along
  void teensyRow(Item& i, float x, float& y, float w);
  struct Doubt { std::string text; int id; }; std::vector<Doubt> doubts_; std::vector<Doubt> doubts(); // likely mistakes, which stop nobody from sharing

  // panels.cpp
  void topBar();
  void palette();
  void inspector();
  std::vector<Vec2> tips(const Item& i); void unroll(Item& i); void pictureRow(Item& i, const Entry& e, float x, float& y, float w);
  void inspectGround(Item& i, float x, float& y, float w);
  void inspectObject(Item& i, float x, float& y, float w);
  void inspectMotion(Item& i, float x, float& y, float w), inspectSteps(Item& i, float x, float& y, float w), drawSteps(const Item& i, bool sel); int strideAt(const Item& i) const; int stride_ = 0, strideOf_ = 0;
  /** The timeline of the steps. (timeline.cpp) */
  struct Reel { enum class Grab { None, Head, Edge, In, Out, Order, Slide }; int of = 0; float at = 0, from = 0, span = 0, x = 0, was = 0; bool going = false, fit = true, moved = false, mine = false, start = true; /* the thing itself is chosen, no step */ Grab grab = Grab::None; } reel_;
  /** The thing at the end of a step takes the place of the thing itself for a moment. (posing.cpp) */
  std::optional<Item> stand_; std::vector<Item> stands_; /* the others of its group */ Vec2 standAt_; Vec2 pivotOf(const Item& i) const { return stand_ && stand_->id == i.id ? standAt_ : level_.pivot(i); } Item posed_; int poseOf_ = 0; Motion poseWas_; /* before the drag */ Drag poseDrag_{}; bool posing_ = true; bool poseIn(); void poseOut(bool keys = false), pickStep(int k); int poseStep() const; float stepEnd(const Item& i, int k) const; static Item standing(const Item& i, const Motion::Pose& p, Vec2 c, bool own = true); const Item& atRest(const Item& i) const { return stand_ && stand_->id == i.id ? *stand_ : i; }
  bool timed() const, previewed(Level& out) const; float timelineHeight() const; void timeline(), playReel(), addStep(Item& i, int kind), copyStep(Item& i), dropStep(Item& i), splitStep(Item& i); // steps.cpp; which step of the movement is open, and of which object
  void inspectLinks(Item& i, float x, float& y, float w);
  // attach.cpp: things that hang on others
  struct Stand { Vec2 pos; Motion motion; Vec2 scale; float z = 0, angle = 0; int parent = 0; std::vector<GroundPoint> points; }; std::map<int, Stand> rest_; std::set<int> carried_; // how attached things and their parents were before the change at hand
  void carry(); void attach(int to); void inspectHold(Item& i, float x, float& y, float w); bool rests(int id) const;
  /** The selected things with all that is attached to them, in the order of the level. */
  std::vector<Item> taken() const;
  void inspectSettings(Item& i, float x, float& y, float w);
  // friendly.cpp: rows with a name, a number and a way back to normal
  bool field(Item& i, const char* path, const char* name, const char* tip, float x, float& y, float w, float per, float lo, float hi, const char* format = "%.2f");
  int amount(const std::string& id, const std::string& name, const std::string& tip, float x, float& y, float w, float& v, float per, float lo, float hi, const char* format, bool changed = false); // 1: it changes, 2: back to normal
  bool undone(const std::string& id, float x, float y);
  int choose(const std::string& id, float x, float& y, float w, std::initializer_list<const char*> names, int now, const char* tip = nullptr); // the one just clicked, or -1
  void depthButtons(float& z, float x, float& y, float w);
  std::string placeOf(const Item& i, const std::string& path); // where this thing keeps a setting, or empty
  float valueOf(const Item& i, const std::string& path);
  static void unset(Item& i, const std::string& path) { std::erase_if(i.settings, [&](auto& s) { return s.first == path; }); }
  bool triggered(int id) const;            // something is linked to it
  void inspectBehaviour(Item& i, float x, float& y, float w);
  // chest.cpp: the route of a treasure chest
  static int wayOf(const Item& i); bool isStop(const Item& i) const, isChest(const Item& i) const, inspectRoute(Item& i, float x, float& y, float w); std::vector<int> stopsFrom(const Item& i) const; const Item* chestOf(int stop) const; void addStop(int after), mendRoutes(const std::vector<int>& gone);
  bool inspectRescue(Item& i, float x, float& y, float w); void addEntrance(int door), rescueDoubts(std::vector<Doubt>& out) const; // rescue.cpp
  bool inspectBumper(Item& i, float x, float& y, float w); // kinds.cpp; true when something came or went, and `i` is no longer there
  void inspectKind(Item& i, float x, float& y, float w), turnInto(Item& i, const char* file), settleTrigger(Item& i); // kinds.cpp
  int pickRow(const char* id, float x, float& y, float w, const std::vector<std::pair<int, const char*>>& rows, int now, const char* tip, const std::function<void(int)>& play = {}, int first = 1); std::string opened_, songGroup_; std::vector<const Pack*> tones(bool songs) const; bool pickTone(const char* id, float x, float& y, float w, std::string& now, const char* none, const char* tip), pickSong(const char* id, float x, float& y, float w, std::string& song, const char* none, const char* tip);
  void allSettings(Item& i, float x, float& y, float w);
  void effects(const Item& i);

  // dress.cpp: scenery along the top of a ground
  struct Rooting { int id; Vec2 at; float waited; };
  std::map<int, std::vector<int>> dressed_; std::vector<Rooting> rooting_;
  bool dresses(const Item& g) const, dressed(int ground) const; void dress(int ground), undress(int ground), root(float dt); enum class Foot { Unknown, Other, Down }; Foot foot(Item& i, float y); bool stands(const Item& i) const; std::set<int> rooted_;

  // trail.cpp: where players went in the last test
  struct Pace { Vec2 at; bool jump; int still; };
  std::map<std::string, std::vector<Pace>> steps_; std::vector<Vec2> ends_; std::set<std::string> mourned_; float stepTime_ = 0; bool following_ = false, showWay_ = true;
  void follow(float dt), drawTrail();
  void drawReach(); // reach.cpp: how far players jump from the mouse
  /** For another level: nothing of the last one can be undone or shown. */
  void forget() { undo_.clear(); redo_.clear(); steps_.clear(); ends_.clear(); dressed_.clear(); rooting_.clear(); veils_ = 0; veiled_.clear(); folded_.clear(); guest_ = false; rest_.clear(); unsaved_ = 0; itself_ = false; }

  // chain.cpp: the curve a root grows or a lum chain flies along
  /** `at`, `way`: the path's points and how it leaves them, seen from the thing. `line`: the path in the level. `need`: how long it has to be for the space between the lums. `lums`: none for a root. */
  struct Chain { std::vector<Vec2> at, way, line; int lums = 0, groups = 1; float space = 0, gap = 0, need = 0, length = 0; bool rope = false; int tied = 0; /* to this thing */ int handles() const { return tied ? 1 : int(at.size()) + (at.size() == 2 && !rope); } };
  bool chain(const Item& i, Chain& c);
  /** Makes a thing `by` times as big. One along a curve gets a bigger curve, for the game builds those without looking at their size. */
  void resize(Item& i, Vec2 by);
  bool curved(const Item& i);
  static Vec2 place(const Item& i, Vec2 p);
  static Vec2 unplace(const Item& i, Vec2 w);
  void setPath(Item& i, const Chain& c);
  void lengthen(Item& i, float length);
  /** Point `k` of the path. One past the last is the middle, which bends it. */
  Vec2 chainHandle(const Item& i, const Chain& c, int k) const;
  void pullChain(Item& i, const Item& before, int k, Vec2 w);
  bool addPathPoint(Item& i, Vec2 w, float reach);
  bool dropPathPoint(Item& i, int k);
  void drawChain(const Item& i, bool sel);
  void statusBar();
  void pages();
  void page(Rect r);
  bool importReport(Rect r);
  void importPage(Rect r), openImport(), levelsPage(Rect r);
  // assets.cpp
  std::vector<std::string> missing(const Level& l); void askPacks(const std::vector<std::string>& scenes, std::function<void()> go, bool optional), mindPacks(), openAssets(), assetsPage(Rect r), needsPage(Rect r), sharePage(Rect r), shareAsset(const std::wstring& file, const std::string& name, bool add = false), packPicture(const std::string& url, Rect r, Rect inside, char kind); std::string ownAssets(); bool hasOffer(const Offer& o) const, packProgress(float x, float y, float w);
  // pause.cpp
  void pauseMenu(), leaveEditor(), pausePage(Rect r), settingsPage(Rect r), changesPage(Rect r);
  int pauseAt_ = 0; float pauseX_ = 0, pauseY_ = 0;
  // browse.cpp
  enum class MenuTab { Online, Mine, Assets, Me }; bool menuTabs(Rect r, MenuTab on), menuClose(Rect r); void cards(const std::string& list, Rect area, const std::vector<Value>& all), renewed(const Value& v); // menu.cpp
  void browsePage(Rect r), onlineList(Rect r, float y), moreTools(Rect r); // onlineList: the shared levels from `y` down, and what is under them
  bool mineShown() const { return sort_ == 3; }         // the player's own shared levels, under "My levels"
  void goBrowse(), goLevels(bool shared), backToList(); // the first page; the player's levels, on this PC or shared; whichever of the two a shared level was opened from
  // Comments on a shared level (comments.cpp).
  bool commentsOn_ = false, sending_ = false; Value said_; std::string saidOf_, saidNote_, saidText_; int saidAsk_ = 0; std::vector<std::vector<std::string>> saidLines_; // commentsOn_: the server has comments. talk_: they are shown
  std::vector<std::string> wrapped(const std::string& s, float w, float size); void openTalk(), fetchTalk(), heard(const std::string& id, const Value& v), askTalk(const std::string& method, const std::string& rest, const std::string& body, const std::string& done, bool mine = false), comments(Rect r);
  void detailsPage(Rect r);                // one shared level: report it, hide it, and what moderators can do
  void hiddenPage(Rect r);
  void picture(const Value& l, Rect r, Rect inside); // a shared level, small; cut off at `inside`
  bool hiddenHere(const Value& l) const;   // this player does not want to see it
  void hide(const char* list, const std::string& key, const std::string& name);
  void judge(const std::string& act);
  void leaveFor(std::function<void()> go); // asks first when changes would be lost
  void connect();
  void fetchList();
  void fetchLevel(const std::string& id, bool playNow, std::vector<Run> look = {}, bool through = false);
  bool mineOnline(const std::string& id) const;
  static bool canEdit(const Value& l) { return l["mine"].truthy() || !l.find("remix") || l["remix"].truthy(); } // an older server does not say; then the level itself does
  void endVisit();
  bool editing() const;                    // a level of ours, or one we may change, is open
  void share();
  void send(const std::string& photo);
  // account.cpp
  void readAccount();
  void forgetAccount();
  bool needsAccount(int status);
  void startLink();
  bool offered_ = false; void helloPage(Rect r); // once per start, for somebody who has not linked Discord
  void openNews(); Page newsFrom_ = Page::Pause; // where Back on the What's new page leads
  void openLink(), openWeb(const std::string& url), openPath(const std::wstring& what, const std::wstring& with = L""), discordButton(Rect page);
  void watchLink();
  void learnTimes(const Value& v), forgetTime(const std::string& id, const Value& off);
  void syncTimes();
  struct Best { double time = 0; int rev = 0, vote = 0; }; // vote: how many skulls they gave it
  Best bestOf(const std::string& id) const; // this player's best time on a shared level, and on which version of it
  void keepBest(const std::string& id, Best b);
  void finishedOnline(const std::string& id, float seconds, int rev, const Replay& run = {}, Stage::Haul haul = {});
  // Beside the best time there are two more bests for each level: the fastest with every Teensy, and the most lums, where the time decides between equals.
  enum List { Fastest, AllTeensies, MostLums }; enum Better { NewTime = 1, NewAll = 2, NewLums = 4 };
  struct Special { double time = 0; int rev = 0, lums = 0; };
  Special specialOf(const std::string& id, List list) const;
  void keepSpecial(const std::string& id, List list, const Special& s);
  int noteSpecials(const std::string& id, double time, int rev, Stage::Haul haul); // which of the two got better
  void sendSpecials(const std::string& id, std::function<void()> done = {});
  void learnSpecials(const std::string& id, const Value& v);
  void fetchTimes(const std::string& id, int tell = 0);
  void openDetails(const Value& l);
  void leaderboard(Rect r);
  static constexpr int NEWEST_VERSION = -1, ALL_VERSIONS = -2; int version_ = NEWEST_VERSION; // the version of the level whose times the leaderboards show
  int newestVersion() const;
  int pickVersion(float x, float y); // the buttons to change it; gives the one to show, or ALL_VERSIONS
  // rival.cpp
  struct Rival { std::string who, name; List list = Fastest; bool operator==(const Rival& o) const { return who == o.who && list == o.list; } };
  struct Racing { std::string name; uint32_t ms; }; // name: empty for the player's own
  struct Upload { std::string query, bytes; }; static constexpr size_t MOST_SENT = 256 << 10; // the server takes no bigger ones
  std::vector<long long> bestTimes(const std::string& id) const;
  std::string runOf(const std::string& id, long long ms) const;
  void keepRuns(const std::string& id, const std::vector<long long>& before, const Replay& run);
  void sendRuns(const std::string& id, std::vector<Upload> all, std::function<void(bool sent)> done);
  std::wstring runFile(const std::string& name) const;
  bool keepRun(const std::string& name, const Replay& run);
  void owe(const std::string& id, int rev), sendRun(const std::string& id, std::function<void(int status)> done), sendUnsent();
  void raceNobody(), raceWith(Replay run, const std::string& name), sayRival();
  /** `done` hears an empty run and why, if there is none. Nobody hears anything once others were asked for. */
  void fetchRun(const std::string& id, const Rival& of, std::function<void(Replay run, const std::string& why)> done);
  void chooseRival(const std::string& id);
  int raceMode() const; // 0 nobody, 1 one's own best, 2 the fastest
  void raceButton(Rect r);
  std::string beaten(double seconds) const; // how a run went against the ghosts, to add to what is said about it
  std::vector<Rival> pick_, ticked_; std::string tickedOf_; std::vector<Racing> racing_; int raceAsk_ = 0; bool ghosts_ = false, categories_ = false, listRuns_ = false, sendingRuns_ = false; List list_ = Fastest; // pick_: whom to race the next time, in place of the usual. ticked_: chosen on the leaderboards of the level tickedOf_. racing_: whose runs are in the race, in its order. ghosts_: the server keeps runs. listRuns_: also those of the other two lists
  // watch.cpp
  void watch(const std::string& id, const std::vector<Rival>& picks), startWatching(std::vector<Run> runs), watchAgain(), stopWatching(), watchStep(float dt), watchBar(), watchTo(double s), nameGhosts(double s);
  double watchEnd() const;
  bool watching_ = false, watchPaused_ = false, watchOff_ = false, watchRuns_ = false; int watched_ = 0; float watchSpeed_ = 1, watchZoom_ = 22, watchIdle_ = 0, watchX_ = 0, watchY_ = 0; double watchAt_ = 0, watchWas_ = 0, watchReal_ = 0; Steady watchClock_; // watched_: whom the view goes along with. watchOff_: the time was moved, the level was not
  // update.cpp
  struct Update; std::shared_ptr<Update> update_; std::string updateTold_; // outlives us while a download is on its way
  void tellUpdate(); std::string updateState() const;
  // retake.cpp
  void readyPortraits(), fetchPortraits(const Level& l), showPortrait(const std::string& id, const std::string& key), portraitFrame(float dt), portraitRow(Item& i, float x, float& y, float w), notThrough(const std::string& why), goThrough(std::function<void()> go); bool restoreTrip(), endTrip(), portraitsReady(const Level& l) const, copyText(const std::string& t); static std::string portraitOf(const Item& i); // (portrait.cpp)
  struct Placed { size_t at; bool sub; }; std::vector<Placed> nested() const; static std::string newHubKey(); static void ownHub(Level& l); bool noTeensies(std::vector<int>& made); // (hub.cpp)
  void hubRow(float x, float& y, float w), sublevelRows(Item& i, float x, float& y, float w), fetchSubs(const std::string& id), subList(const Value& hub, Rect r), leaveHub(bool own); bool backToHub(); void mindReturn(); void nowhere(const std::string& why);
  std::wstring wallFile(const std::string& key) const; void readWall(), remakeWall(), keepWall(std::vector<Gallery::Work> all), takeDown(const std::string& id), hangUp(const Value& l, const std::string& file), fetchWall(const Value& l), wallButton(const Value& l, Rect r), wallFrame(float dt), backToWall(), drawWallTags(); bool onWall(const std::string& id) const, wallPage(), wallTags() const;
  void retake(const std::string& id), retakeHere(), endFraming(), framePicture(), sendPicture(const std::string& photo);
  Page framing_ = Page::None; bool frameShot_ = false, framePan_ = false; Vec2 frameAt_; float flash_ = 0; // framing_: the page to go back to while a view is chosen
  // status.cpp
  std::unique_ptr<Presence> presence_; bool presenceOn_ = true; long long presenceSince_ = 0;
  void tellDiscord();
  // skulls.cpp
  int skulls(const std::string& id, float x, float y, float size, int n);
  void skull(Rect r);
  /** A small picture of the game in place of a word, the number after it, and the word when the mouse is on it. Returns where the next one goes. */
  enum class Mark { Plays, Likes, Teensies, Objects, Time, Best, Bronze, Silver, Gold, Lums }; void mark(Mark m, Rect r);
  float fact(Mark m, const std::string& number, float x, float y, float size, uint32_t color, const std::string& tip);
  static std::string amount(int n, const char* one, const char* more) { return std::to_string(n) + " " + (n == 1 ? one : more); }
  float difficulty(const Value& l, float x, float y, float w);
  void rate(const std::string& act, int n, bool again = false), ratePage(Rect r);
  std::string skullOver_; bool skullsOn_ = false; int only_ = 0; // skullsOn_: the server knows difficulties. only_: the list shows only levels with that many
  void linkPage(Rect r);
  void accountPage(Rect r);
  // One player (profile.cpp).
  struct Step { Page page; Value about; };
  void follow();
  void goBack();
  void nameLink(const std::string& id, const std::string& who, const std::string& text, float x, float y, float w, float size, uint32_t colour, float align = 0);
  void openProfile(const std::string& who);
  void fetchProfile(const std::string& who);
  void showProfile(const Value& v);
  void face(const Value& p, float x, float y, float radius);
  void profilePage(Rect r);
  // studio.cpp
  void startPictures(IDirect3DDevice9* dev);
  void shootNext(IDirect3DDevice9* dev);
  void shootLook(IDirect3DDevice9* dev);
  std::wstring lookFile(int theme) const;
  const Texture* lookPicture(int theme);
  void recapPage(Rect r);
  void shootRecap(IDirect3DDevice9* dev);
  const Texture* recapPicture(int n);
  std::wstring recapFile(int n) const;
  bool recapsMissing();
  /** A choice with a picture, or a colour while there is none. True when it is clicked. */
  bool tile(const std::string& id, Rect q, const char* name, uint32_t colour, const Texture* picture, bool on);
  bool picturesMissing();                  // of the objects or of the looks
  void stopPictures(bool keep);
  void newPage(Rect r);
  void moodPage(Rect r);
  void helpPage(Rect r);
  void levelPage(Rect r);
#ifdef EDITOR_TEST
  void testCommands(IDirect3DDevice9* dev);
  void benchStart(const std::string& line); bool benchFrame(IDirect3DDevice9* dev); void measureStart(const std::string& line); bool measureFrame(IDirect3DDevice9* dev); /* bench_test.cpp */ void monkeyStart(const std::string& line); bool monkeyFrame(); // monkey_test.cpp
  void takeShot(IDirect3DDevice9* dev);
  std::string shot_; double cost_ = 0, costMost_ = 0; int costN_ = 0;
  Input fake_; bool faking_ = false; float cw_ = 1, ch_ = 1;
#endif

  std::wstring folder_;
  GameFiles files_;
  Gfx gfx_;
  Sounds sounds_;
  Ui ui_;
  Store store_;
  Catalog catalog_;
  std::unique_ptr<Cook> cook_;
  std::unique_ptr<Stage> stage_;
  bool open_ = false;
  Doors doors_;
  /** What is known about a level that paintings lead to. */
  struct Portrait { enum State { Asked, Shown, Gone, Failed } state = Asked; std::string name, by, key; int hard = 0; unsigned long again = 0; std::shared_ptr<std::atomic<int>> made; }; std::map<std::string, Portrait> portraits_; float portraitWait_ = 0;
  std::function<void()> later_, onward_; Level laterLevel_; float laterWait_ = 0; // later_: starts a level once its paintings are ready. onward_: goes to the level behind a painting once this one is finished
  double throughAt_ = 0; bool throughCounts_ = false; unsigned through_ = 0; // when somebody jumped into a painting whose level is on its way, and in which run
  struct Trip { Level level, kept; std::vector<Level> undo, redo; std::wstring file; bool dirty; }; std::unique_ptr<Trip> trip_; // the level being made, while one behind its paintings is played
  struct HubStop { Level level; int rev; bool own, guest; Vec2 at; }; std::vector<HubStop> hubs_; Vec2 throughSpot_; std::optional<Vec2> startAt_; bool cameBack_ = false, over_ = false; /* cameBack_: in a hub, begun in front of a painting. over_: a run has just ended, so the level it was in must not stay */ // the hubs whose paintings led here, the last one last. throughSpot_: in front of that painting. startAt_: where the next play() begins
  std::map<std::string, Value> subs_; std::set<std::string> shut_; int subsFor_ = 0; float hubOut_ = 0; bool newHub_ = false; std::string newUnder_, newUnderName_; // subs_: by hub, the shared levels under it; shut_: those on this PC that do not
  Gallery gallery_; Value wallShot_; std::string fromWall_, wallSeen_; bool wallCheck_ = false; // wallShot_: the level whose page is to be photographed; fromWall_: the level that is played out of a painting
  std::atomic<bool> atPainting_{false}; bool byPad_ = false; uint16_t padWas_ = 0;
  bool pressing_ = false, awaiting_ = false, continued_ = false, returning_ = false; float awaited_ = 0; // the editor opens once the save is there; saving goes on once the game is back
  std::string home_;                       // where the game was before the editor took over
  LARGE_INTEGER last_{};

  Level level_, kept_;                     // kept_: as of the last undo step
  std::vector<Level> undo_, redo_;
  std::vector<int> chosen_, keptChosen_;
  std::wstring file_; bool dirty_ = false; float sinceSave_ = 0, unsaved_ = 0; /* seconds with changes that are not in the file */ bool itself_ = false; // the file was last written by saveItself
  Value settings_;

  bridge::Camera cam_{0, 0, 30};
  Tool tool_ = Tool::Select;
  Page page_ = Page::Browse, asked_ = Page::Browse; // asked_: where a yes or no question came from
  Drag drag_ = Drag::None;
  Vec2 from_, last_w_; float fromX_ = 0, fromY_ = 0; bool moved_ = false, addPick_ = false; int handle_ = 0, clicked_ = 0; Level before_;
  int hover_ = 0, hoverPoint_ = -1, point_ = -1;
  std::optional<Item> ghost_;              // what is about to be placed or being drawn
  std::vector<Item> stamp_, saving_; std::string stampName_; std::vector<Preset> own_; // stamp_: the preset about to be placed. saving_: what goes into a new one.
  const Entry* brush_ = nullptr; bool restyle_ = false;
  bool snap_ = true, grid_ = true, gridList_ = false; int lit_ = 1; /* whose light the mood page shows */ float step_ = 1; // gridList_: the list under the Grid button is open
  void showGrid(bool on); void gridList();

  std::string group_ = "Ground", search_, settingSearch_, newName_; int theme_ = 0; bool advanced_ = false, showSettings_ = false;
  std::wstring confirmFile_; std::string confirmText_; std::function<void()> confirm_, other_; // other_: what "No" does when that is more than staying; there is a third button then
  std::string message_; bool messageBad_ = false; float messageTime_ = 0, messageAge_ = 0;
  std::string cheer_; double cheerTime_ = 0; float cheerAge_ = 0;
  std::vector<bridge::Camera> held_; size_t late_ = 1; // cameras given to the game, the newest last. Its picture is this many behind
  std::optional<bridge::Camera> glide_;    // where the view is going
  bool solid_ = false; float turnTo_ = 0, tiltTo_ = 0, grabTurn_ = 0, grabTilt_ = 0; // the view from the side, and where it turns to
  float zoomTo_ = 0; Vec2 zoomAt_; Rect wallAt_{};
  std::vector<int> marked_; float markAge_ = 9, grow_ = 0; // the selection's frame closes in on it
  Page shownPage_ = Page::None;
  std::vector<std::string> problems_; float checked_ = 0;
  std::vector<Store::Entry> levels_;
  Pictures pictures_; bool wantPictures_ = false, wantRecaps_ = false, shooting_ = false; Level studio_; std::vector<std::pair<int, std::string>> shots_; DWORD cameAt_ = 0; bridge::Camera camWas_; size_t shot_n_ = 0, shotsOnce_ = 0; DWORD shotAt_ = 0; int shotFrames_ = 0, shotStep_ = 0; bool shootObjects_ = false, wantLooks_ = true; int look_n_ = 0, looksThere_ = -1, recap_n_ = 0, recapsThere_ = -1; bool backdrop_ = false; DWORD lookSince_ = 0;
  Online online_;
  std::string server_, find_, listNote_; Value listed_, detail_, times_; std::string timesOf_, timesNote_; int timesAsk_ = 0; bool tools_ = false, talk_ = false; int visitRev_ = 0; Photos photos_; Dropper dropper_; bool sharing_ = false; bool moderator_ = false; int sort_ = 0, sortWas_ = 0, listPage_ = 0, listAsk_ = 0; float listWait_ = -1;
  std::string who_, accountOf_, maker_; bool accounts_ = false, synced_ = false; // the linked Discord name, for the server in `accountOf_`; whether that server has accounts
  Value profile_; std::string profileNote_, me_; float profileAt_ = -9; int profileAsk_ = 0; bool profiles_ = false, backwards_ = false; std::vector<Step> trail_; // me_: what others know this player by; profiles_: whether the server has them; trail_: pages to go back to
  Market market_{folder_}; std::vector<Offer> getting_; bool packsOpen_ = false, again_ = false, anew_ = false; /* the game has to read its files again */ int assetTab_ = 0, assetKind_ = 0; std::string assetFind_, dropAsk_; std::vector<std::wstring> mine_; std::wstring shareFrom_; std::string shareName_, shareAbout_; std::shared_ptr<share::Job> shareJob_; struct Folder; std::shared_ptr<Folder> pickList_; std::shared_ptr<share::Job> pickJob_; void pickFolder(); std::wstring pickIn_; bool pickShare_ = false; /* the chosen file goes to the marketplace, not only into the editor */ std::string pickFind_; std::vector<std::pair<std::string, std::wstring>> pickPlaces_; void openPick(const std::wstring& to = L""); void pickFile(const std::wstring& name); void pickPage(Rect r); bool shareAdd_ = false; char shareKind_ = 'S'; struct Drawn; std::shared_ptr<Drawn> shareLook_; std::string shareLookKey_; std::vector<std::pair<int, int>> shareBox_; bool shareOwn_ = false, shareHits_ = false; int sharePull_ = -1; void hitboxArea(Rect area, bool busy); // shareOwn_: the hitbox is drawn by hand; shareHits_: its page is open; sharePull_: the corner that is dragged; shareAdd_: only asks what a picture should become, and puts it in
  /** Shows effects and plays sounds in a small box beside the page or panel (preview.cpp). The editor behind it stays as it was. */
  struct Demo { std::vector<int> effects; std::string tone, name; float left = 0; int seen = 0, tail = 0; bool asked = false, going = false, looks = false; bridge::Camera was; } demo_;
  void preview(int effect, int sound = 0), previewTone(const std::string& tone, const std::string& name), ask(Demo d), demoStep(float dt), demoBox();
  void inspectDeed(Item& i, float x, float& y, float w), deedRows(const std::string& id, float x, float& y, float w, Deed& d), deedArea(Rect area, bool stopped); Deed shareDeed_; bool shareDeeds_ = false; // what happens when players hit or touch it
  struct Sheet; std::shared_ptr<Sheet> shareSheet_; bool shareEdges_ = false, edgeWait_ = false; int pickEdge_ = -1; Edge shareEdge_; uint64_t sheetSeen_ = 0, sheetTime_ = 0; std::wstring sheetOf_; const Value& edgesSaid(); void keepEdges(const Value& v), pickEdge(const std::wstring& file), leaveEdgePick(), edgesArea(Rect area, bool stopped); std::wstring edgeSheet() const; bool hasEdges(), readEdges(Edge& edge, std::string& bad); // the edges of ground (edges.cpp). pickEdge_: the one a picture is chosen for
  bool shareMoves_ = false; bool shareWait_ = false; Strip shareFilm_; Moving shareWay_; void filmArea(Rect area, bool stopped), readShared(), keepShared(); std::shared_ptr<Strip> pickFilm_; bool pickMany_ = false; std::set<std::wstring> picked_; void pickSheet(std::vector<std::wstring> names); // how the picture that is shared is animated and moves; the files chosen for one sheet
  bool shareShown_ = false; // shareShown_: its folder and the form on GitHub were opened
  std::vector<std::string> needs_; std::function<void()> needGo_; bool needOptional_ = false, needShut_ = false, needBusy_ = false; Page needFrom_ = Page::Browse; // what a level needs, and what goes on once it is there
  ImportJob import_; std::string importFind_; bool importing_ = false; // importing_: one scene was chosen, and its report is shown
  std::string link_, linkCode_; DWORD linkNext_ = 0; int linkAsk_ = 0; Page linkFrom_ = Page::Browse;
  bool fromHere_ = false;                  // playing from the cursor, not from the start
  bool guest_ = false;                     // the open level is one that its maker does not let others change
  bool visiting_ = false;                  // playing someone's level from the browser
};

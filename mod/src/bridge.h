// The only code that knows addresses inside the game. Everything else asks this.
// The game runs on one thread; call all of this from it (drawing a frame and window messages both do).
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "gfx.h"
#include "replay.h"

namespace bridge {
/** True when the running exe is the version these addresses belong to. */
bool supported();
/** False in the first seconds, before the game has its main object. */
bool started();
/** Installs the game hooks. Call once, before any level loads. */
bool install();

/** turn: how far it looks to the side, so that the eye stands to the right; tilt: how far down. In radians; the game's own never does either. */
struct Camera { float x = 0, y = 0, z = 20, turn = 0, tilt = 0, depth = 0; }; // depth: only for the editor's own sums
/** Where the game's camera is now, and its shape: half the height it sees at distance 1, and width over height. */
Camera camera();
float viewSlope();
float viewAspect();
/** How many views the game draws. There is one more while a loading screen shows. */
int activeViews();
/** Holds the camera at a place until freed. */
void holdCamera(const Camera& c);
void freeCamera();

/** Lets time stand still. The game keeps updating, so things that are moved or added show at once. */
void still(bool on);
/** Keeps the game from opening its pause menu, as it does when the player switches to another program: nothing in the editor would close it. */
void noPauseMenu(bool on);
/** The clock of the run, in seconds, which everything that goes by the game's beat takes its place from: set it, and they are where they are at that moment. Goes on by itself with the game's own steps if it `runs`. */
void runClock(double seconds, bool runs);
/** Back to the game's own beat. */
void endRunClock();
double runClock();
/** Lets time run at another speed, 1 as usual. still(false) ends it. */
void pace(float speed);
extern float slowest;
/** Leaves the current level and loads this one, such as "world/editor_test/tiny.isc". Takes effect on the next frame. */
void loadLevel(const std::string& path);
/** Lets the game look for files in RL_Maker.ipk too, as it does in its own archives, and tells it the picture outlines of these packs. Again after that file was swapped. False while the game is not that far yet. */
bool openPacks(const std::vector<std::string>& outlines);
/** Off: the game forgets files as soon as nothing uses them, so that changed ones are read again. */
void keepFiles(bool on);
/** The file to open when the game asks for this one: ours, if it is looking for the archive of the packs. */
bool wantsPacks(const char* file);
/** While set, the game's own requests for other levels are not carried out; leftLevel() tells once that one came. Empty to end. */
void stayIn(const std::string& path);
bool leftLevel();
/** The lums each cup takes and how many Teensies there are, while the game is kept in a level of ours; -1 leaves those to the game. For other numbers than 3 and 10 its own counter stays away. Levels of ours never give a lucky ticket. */
void goals(int bronze, int silver, int gold, int teensies);
/** The scene to show behind the score screen, by its file in world/scorerecap/level/, while the game is kept in a level of ours. Null: the plain dark one. Keep the text alive. */
void recap(const char* scene);
/** How many Teensies are free, and whether the game would show its counter now if that did not stay away. */
struct Teensies { int freed = 0; bool show = false; };
Teensies teensies();
/** What everybody playing picked up so far: their lums together, as the score screen counts them, and the Teensies they freed. */
struct Haul { int lums = 0, freed = 0; };
Haul haul();
/** What the exits of the level say: none is there, nobody went in yet, or somebody did and the ending began. */
enum class Exit { None, Waiting, Entered };
Exit exits();
/** Whether the player chose "Back To Home" in the pause menu, since the level was opened. */
bool gaveUp();
/** The game plays only from the set that was loaded last. With these it changes to the right set before each song. None: leaves everything as it is. */
void songs(std::vector<SongSpot> all);
/** True when the player turned music off in the game's options. */
bool musicMuted();
/** How loud the player set sound effects in the game's options, 0 to 1. */
float effectsVolume();
/** Asked for every file the game opens, by its path in the archives; gives the path of another to open instead, or nothing. May be asked from any thread. */
void swapFiles(std::string (*other)(const std::string& path));
/** Asked when a button of the pause menu was pressed, by its name as a number. True: it is ours, and the menu closes. */
void onPause(bool (*ours)(uint32_t name));
/** Told when somebody jumps into a painting of the gallery, by the name of its trigger: when the jump begins, and when the game would go inside. There can be several who are told. */
void onPainting(void (*went)(const char* name, bool inside));
/** Tells the trigger of a painting which picture to open and close when somebody stands under it; false while either is not there yet. */
bool givePicture(const char* trigger, const char* picture);
/** The pause menu is showing. */
bool paused();
/** Goes up with every step the game makes while the pause menu is there. */
unsigned pauseSteps();
/** Whether the game is putting everyone back to the very start of the level, as its pause menu offers: from fading out until they can move again. Not for checkpoints. */
bool restarting();
void doings();
/** The run begins: until players reach a checkpoint, dying restarts the whole level. */
/** Whether dying before a checkpoint tells lost() rather than restarting the level: the players came back to a place that may kill them every time. */
void mayBeLost(bool may);
/** True once after that happened. */
bool lost();
void startsHere();
/** Where the player characters are. */
std::vector<Vec2> players();
/** Where those are who play right now, without Murphy. players() also has the heroes nobody plays, which the game keeps at 0, 0. */
std::vector<Vec2> joined();
/** Sends Murphy away once a trigger said he is not needed any more. The game itself only does that with the next level. To be asked each frame of play. */
bool gifts(); /* whether a movement can give lums */ bool cheers(); /* whether the chest cutscene can give another number of lums */ void murphyLeaves(); void minds(); // minds: keeps what the players were at the last checkpoint
#ifdef EDITOR_TEST
void tellForms(); void tryForm(int n);
#endif
/** The same with their names, and what shows where one just died (`death_fx...`). */
std::vector<std::pair<std::string, Vec2>> cast();
/** How the people playing look right now. `who` stays the same for one person. */
struct Runner { int who; uint32_t costume; std::vector<Knob> knobs; Pose60 pose; };
std::vector<Runner> runners();
/** Shows recorded characters with the game's own ghosts, up to four. The game makes a character for each, without controls. */
#ifdef EDITOR_TEST
void logPhantoms(), logHushed();
#endif
struct Phantoms {
  /** Forgets any others and gets ready. False if the game cannot. */
  static bool begin();
  /** Hands over a track; it appears within moments. They are numbered from 0 in this order. */
  static bool add(const Track& t);
  /** Shows a track as it was at `at`, counted in poses from its start. Call every frame; after its end it goes away. */
  static void show(int number, const Track& t, double at);
  /** Whether the game uses its ghosts for Dark Rayman, or did a moment ago. They are his then. */
  static bool shadowed();
  /** Takes them out of the level. Call before the level goes. False: not yet, ask again next frame. */
  static bool end();
  /** Whether the game runs them. It may stop them by itself: its own start signal turns ghosts off that already run. */
  static bool playing();
};
/** Takes the sounds of ghosts, and of the people playing, away or gives them back. Call every frame: they get new bodies now and then. */
void hush(bool ghosts, bool players);
/** Holds everybody who plays at a place, out of the way of the level. Call every frame. */
void park(Vec2 at);
/** Turns writing of the player's save on or off. */
void allowSaving(bool on);
/** Whether the player's own progress is in the game. On the title screen it is not: the game then holds an empty one. */
bool saveLoaded();
/** Reads the player's save again, so that nothing done in custom levels stays. False if there is none to go back to. */
bool reloadSave();
/** The title screen. Busy: it cannot be used yet. Choice: it waits for Continue. NoSave: there is nothing to continue. */
enum class Title { No, Busy, Press, Choice, NoSave };
Title title();
/** What Continue on the title screen does. */
void pressContinue();
/** Goes up by one each time a level is asked for, by us or by the game. */
unsigned loads();
/** The level last asked for. */
const std::string& level();

enum class Kind { Ground = 2, Actor = 4 };
/** One live thing in the level. `at` is good until the next frame. */
struct Object { void* at; Kind kind; std::string name; Vec2 pos; float z, angle; Vec2 scale; bool flip; Vec2 lo, hi; void* piece; bool on; }; // on: false once it was picked up, broken or beaten
/** Everything in the level, including what sits in sub-levels. `piece` is the spawned piece it came in, if any. */
std::vector<Object> objects();
/** The same in every world there is, menus too: for levels of the game, which have no name of ours in them. */
std::vector<Object> everything();
/** The scenes we spawned whose names begin like this, wherever the game still keeps them, also in a level that waits behind the one that is played. */
std::vector<void*> spawned(const std::string& begin);
/** Of the zones of Murphy that somebody is in, he goes to the one with the highest `rank`. Returns how often he has done what there is to do there, -1 if this is no such zone. */
int rankZone(void* object, unsigned rank);
void move(void* object, Vec2 pos, float z, float angle);
/** Shows another picture of the sheet an object has. False: it has no such picture, or is not ready. */
bool setPicture(void* object, unsigned which);
/** Takes an attached thing far out of the level, or back to where it hangs. */
void banish(void* object, bool away);
void setScale(void* object, Vec2 scale);
void setFlip(void* object, bool flip);
void remove(void* object);
/** Loads a scene file into the running level. Its contents keep their own positions. */
void* spawn(const std::string& scenePath);

/** One live ground piece. `at` stays valid until the piece disappears from grounds(). */
struct Ground { void* at; bool loop; Vec2 origin; std::vector<Vec2> points; };
std::vector<Ground> grounds();
/** Moves points of a live piece and rebuilds its picture and collision at once. */
bool setPoints(void* ground, const std::vector<Vec2>& points);
/** Gives a live piece a new outline in level coordinates, with as many points as it has. A closed one is given without the repeated end. */
bool reshape(void* ground, std::vector<Vec2> outline, bool closed);
/** Whether the picture of a live piece covers `w`: 1 it does, 0 it does not, -1 when it is not there to look at. `solid` tells whether a texture shows at a spot of it. */
int covers(void* ground, Vec2 w, float reach, bool (*solid)(const std::string& texture, Vec2 uv));
#ifdef EDITOR_TEST
void tellMesh(void* ground);
#endif
void moveDepth(void* object, float z);
#ifdef EDITOR_TEST
void speed(float s);
void watchMusic(), musicAgain(), musicState(), musicVolume(float v);
void nodes();
void whose(const std::string& file);
void logCast();
std::string worlds(), views();
/** Address of any object, menus included. */
void* anything(const char* name);
#endif
}
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));

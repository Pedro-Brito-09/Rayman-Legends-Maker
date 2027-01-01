// Turns a level into scene files the game can load.
#pragma once
#include <set>
#include "catalog.h"
#include "film.h"
#include "level.h"

class Cook {
public:
  explicit Cook(Catalog& c) : catalog_(c) {}
  const Pack* pack(const std::string& scene) const { return catalog_.pack(scene); }
  /** Name the game knows a thing by. */
  /** Which place in the counter a Teensy has. Cages keep it too, for the one that comes with them. */
  static constexpr const char *PLACE = "2fba13a8/prisonerIndexType", *LOOK = "2fba13a8/prisonerVisualType", *CLOTHES = "teensy/clothes"; // 1 to 5: yellow, orange, green, blue, purple
  static constexpr const char* FREE = "teensy/none"; // of a post: nobody is tied to it. Levels from before 1.9.16 do not say so, and there somebody is
  static bool post(const std::string& file) { return file.find("/post.tpl") != std::string::npos; }
  /** The plants that players pull things out of. One with a Teensy has it in a cage of its own, as in the game's levels. */
  static constexpr const char* IN_PLANT = "teensy/inside";
  static bool plant(const std::string& file) { return file.find("/leafscrew.tpl") != std::string::npos; }
  /** A painting that leads to another level: which one, and whether going there finishes this one. */
  static constexpr const char *PAINTING = "world/home/paintings_and_notifications/painting_levels/painting_deadland.isc#7", *LEADS = "painting/level", *COMPLETES = "painting/completes"; static constexpr float WIDE = 6.2f, TALL = 4.9f, ABOVE = 3.87f; // its frame, and how high its middle hangs over the ground
  static bool painting(const Item& i) { return !i.ground && i.ref == PAINTING; }
  struct Portrait { std::string key; int hard = 0; }; std::map<std::string, Portrait> portraits; std::string blank; // by level: the picture (a texture in the mod's folder) and the skulls; blank: the picture until those are known
  static constexpr const char *SONG = "music/song", *TONE = "sound/own"; // SONG: of a music trigger, the id of one in songs.h. Both can be the sound of an asset, "@..." (pack.h). TONE: of a sound zone what it plays, of a trigger or relay what is heard when it goes off, of a mover its effect OWN
  /** Every sound of an asset that a level uses. */
  static std::vector<std::string> tones(const Level& l);
  /** The music set of one song, as a file of the game: it plays over and over. `tune` is the name it is asked for by. */
  static Bytes songSet(const std::string& sound, double seconds, unsigned tune);
  static constexpr int lastPlace(int room) { return room == 3 || room == 10 ? 9 : 998; } // the game's own counter has ten
  /** The places of all Teensies: those chosen, and for the others (-1) the first free ones from left to right. Counters for 3 use the last three places. */
  static std::vector<int> places(int room, const std::vector<std::pair<float, int>>& all);
  static int firstPlace(int room) { return room == 3 ? 7 : 0; }
  /** Makes a Teensy one of the seven kinds: plain, baby, jester, princess, prince, queen, king. */ void dress(Value& teensy, const Item& i) const;
  static constexpr float CLOCK = .1f; // metres a second
  static std::string liveName(int id) { return "le_" + std::to_string(id); }
  /** The number in such a name, or 0. */
  static int idOf(const std::string& name);
  /** The whole level; its sky and light are called `mood`_sky and so on. For playing, moving things move and links work; for editing, everything stays put. Play begins at `from`, if given. */
  /** Whether a level played from another place still shows its start where the maker put it. */
  bool keepStart = false;
  bool level(const Level& l, bool play, const Vec2* from, Bytes& out, const std::string& mood = "level");
  /** A scene with only this thing in it, for adding it to the running level. */
  /** The backdrop of a score screen, without the rest of it. Only for the editor's own pictures: no level can have one. */
  bool backdrop(const std::string& scene, const std::string& name, Vec2 at, Bytes& out);
  bool piece(const Item& i, const std::string& name, Bytes& out);
  /** A scene with sky, light and picture effects, called name_sky and so on. */
  bool mood(const Mood& m, const std::string& name, Bytes& out);
  /** What the thing looks like in a scene file; null if the game has no such thing. */
  Value thing(const Item& i);
  /** The value at "component/field/field" of a stock thing, or null. A path starting with "/" means the thing itself. */
  /** The setting that holds the curve of a root or lum chain: "x,y,tangent x,tangent y" for each point, with ";" between them, seen from the thing. */
  static constexpr const char* PATH = "760b164e/path"; static constexpr size_t PATH_MOST = 11; // as text it has to stay below the 300 characters the server takes
  /** Whether a thing stays where it was made until it is made again, like the lums of a chain. */
  /** Whether the game shows a thing right after it is moved, turned or resized in place: 0 yes, 1 nobody checked, 2 no, its picture stays behind and it has to be made anew. */
  int stays(const Item& i);
  /** The points the game gets for ground: where they are, and as they stand in the file, counted from the first and turned around if `sign` is -1. */
  void outline(const Item& i, std::vector<Vec2>& at, std::vector<Vec2>& local, float& sign);
  bool rooted(const Item& i) { if (const Entry* q = catalog_.find(i.ref); q && rope(q->file)) return true; const Value* e = catalog_.example(i.ref); if (e && !i.ground) for (auto& c : (*e)["COMPONENTS"].items()) if (c["$class"].str() == "7a3f8663") return true; return false; }
  /** Things that wait to be set off: 0 if a player has to touch them, else how close one has to come when nothing is linked to them. -1 for all others. */
  static float wakes(const std::string& file);
  /** The area where that happens. */
  bool wakeArea(const Item& i, Vec2& at, Vec2& size, const Level* in = nullptr);
  /** What a thing does without links, in words; with a "!" in front when it needs one. Null for most. */
  static const char* alone(const std::string& file);
  /** Ropes that are tied to something at their other end. Alone, they are tied to a point of the air. */
  /** True for things only Murphy can work. */
  static bool forMurphy(const std::string& file);
  /** Whether Murphy is ever in this level: a trigger brings him, or it is from before there were such triggers. */
  bool murphy(const Level& l) const;
  static bool calls(const std::string& file), shapes(const std::string& file), flies(const std::string& file), mounts(const std::string& file), paces(const std::string& file); void pace(const Item& i, Value& t) const; static constexpr const char *LEAVES = "dark/leaves", *FORM = "form/mode", *FLY_X = "fly/x", *FLY_Y = "fly/y", *FLY_BACK = "fly/zoom"; static constexpr float FLIGHT = 6, FLY_FAR = 18; // a trigger for Murphy, one for the form of the players and which form
  void tells(const Item& i, Value& t);
  /** True for the wheel he turns, along with what is linked to it. */
  static bool wheel(const std::string& file);
  /** Whether this throws players, and so can throw them to what it is linked to, at any depth. */
  bool bumps(const Item& i) const; void throws(const Item& i, const Level& l, Value& t);
  /** True for a small creature in the scenery that does something when he touches it. */
  static bool critter(const Value& example);
  bool digs(const std::string& ref) const { const Entry* q = catalog_.find(ref); return q && q->dig(); }
  static Vec2 digs(const Item& i);
  /** A treasure chest, and a stop of its route. */
  static bool chest(const std::string& file) { return file.ends_with("/friendly/chest/components/chest.tpl"); }
  static bool stop(const std::string& file) { return file.ends_with("/chesttrajectorynode.tpl"); }
  /** Rescue rooms (rescue.cpp): the ritual that brings players back, the doors that lead there, and where one can arrive. */
  struct Way { int entrance = 0, checkpoint = 0, waits = 0; }; struct Rescue { int ritual, teensy, door; };
  static bool ritual(const std::string& file) { return file.ends_with("/palritual.tpl"); }
  /** The cutscene of the old chest levels, where everybody cheers once the chest is open. It gives lums, and can be followed by the end of the level. */
  static bool cheer(const std::string& file) { return file == "cinematic_retro/chest/chest_destroyed.tpl"; }
  /** The cutscene before a chase: the chest sleeps, wakes up and runs off. The thing in the level marks where the players stand meanwhile. */
  static bool intro(const std::string& file) { return file.ends_with("chest_chase.tpl"); }
  /** The chest it is about, or null: the one it is linked to, or one that is set off together with it, as in levels of the game. */
  const Item* wakesUp(const Item& intro, const Level& l) const;
  /** How far before the chest the players stand in the levels of the game. */
  static constexpr float BEFORE_CHEST = 5, CHEST_SIZE = 2.5f; // the cutscene always draws a chest of this size
  static constexpr const char *CHEER_LUMS = "cheer/lums", *CHEER_ENDS = "cheer/ends"; static constexpr int CHEER_STOCK = 25, CHEER_MOST = 200;
  bool cheers = true; // whether this build of the game can be told another number of lums
  /** A scene that shows these effects at once and plays this sound, by itself: numbers of effects.h, and a sound as voice() takes it. Either may be missing. */
  bool demo(const std::vector<int>& effects, const std::string& tone, const std::string& name, Vec2 at, Bytes& out);
  double lasts = 0; // how long the sound of the last demo is, or 0
  const Pack* voice(const std::string& tone); std::string recording(const struct Song& s); double seconds(const std::string& file);
  void celebrate(Value& t, const Item& i, bool ends, bool others);
  /** What players can do to an object made of pictures, as film.h writes it (Deed). For playing, each becomes a trigger for hits or touches and a movement that it sets off. */
  static constexpr const char* DEED = "picture/deed"; static Deed deed(const Item& i);
  bool gifts = true; // whether this build of the game lets a movement give lums
  /** Whether this ends the level: not the ritual of a rescue room. */
  static bool ending(const std::string& file) { return file.find("exitritual") != std::string::npos && !ritual(file); }
  bool rescueDoor(const Item& i) const, arrival(const Item& i) const, holdsTeensy(const Item& i, const Level& l) const, hasPart(const Item& i, const char* type) const;
  Way wayOf(const Item& door, const Level& l) const; std::vector<Rescue> rescues(const Level& l) const;
  static bool rope(const std::string& file) { return file.find("chainrope_attach") != std::string::npos || file.find("/splitrope_drc_cut") != std::string::npos; }
  /** Where that end is, seen from the thing: its own setting, or as such ropes usually hang. */
  /** The enemies a defeat trigger waits for: all that stand in its box. */
  std::vector<int> foes(const Item& by, const Level& l) const;
  static Vec2 ropeEnd(const Item& i, const std::string& file) { std::vector<Vec2> at, way; if (const Value* s = i.setting(PATH); s && readPath(s->str(), at, way)) return at.back(); return file.find("zipline") != std::string::npos ? Vec2{10, -2} : Vec2{0, -6}; }
  static bool readPath(const std::string& text, std::vector<Vec2>& at, std::vector<Vec2>& way);
  /** The curve a stock thing has. */
  static void pathOf(const Value& thing, std::vector<Vec2>& at, std::vector<Vec2>& way);
  /** The biggest number a setting may be given where the stock thing has `stock`. Levels come from strangers, and the game believes whatever it is told. */
  static double most(double stock);
  static const Value* peek(const Value& thing, const std::string& where);
  /** Templates of our own that the last levels use, by the name of their file in the mod's folder (Stage::DIR). They have to be there before the level loads. */
  const std::map<std::string, Bytes>& files() const { return files_; }
  static constexpr const char* DIR = "world/leveleditor/";
  /** How long a trigger or relay waits before it sets off what it is linked to, in seconds. */
  static constexpr const char* DELAY = "trigger/delay";
  static bool delays(const Entry& e);
  const std::string& error() const { return error_; }
  /** Where songs start in the last level, for bridge::songs. Empty when nothing but its own music plays. */
  const std::vector<SongSpot>& songs() const { return songs_; }
  /** The things left out of the last level because the game files do not have them. */
  const std::vector<int>& missing() const { return missing_; }
  /** How many Teensies there are to free in the level last made for playing. */
  int teensies() const { return teensies_; }
  int clothes(const Item& i) const;
  /** What Murphy can do in the level: the zone he comes to, and the names of the two ends of what he does there. `once`: there is nothing left to do after it. */
  struct Job { std::string owner, zone, from, to; bool once; };
  const std::vector<Job>& jobs() const { return jobs_; }
  /** How far `p` is from the line between `a` and `b`. */
  static float apart(Vec2 p, Vec2 a, Vec2 b);
  /** The closest gets the highest number, and 1 is the lowest. The one he is `at` stays first until another is clearly closer. */
  struct Reach { float away; bool at; };
  static std::vector<unsigned> rank(const std::vector<Reach>& all);

private:
  Value actor(const char* ref, const std::string& name, Vec2 at, float z = 0);
  Value mover(const Item& i, Vec2 at);
  void equip(Value& m, const Motion& q, const std::string& tone); // gives a mover the effects it sets off
  void retune(Value& t, const Item& i);  // settings of its template: it gets a template of its own
  void delay(const Item& i, float by, std::vector<Value>& actors); // what this trigger or relay sets off waits so many seconds
  bool source(const Value& t, Bytes& b); // the template of `t`, also one of our own
  bool point(Value& t, const Bytes& b);  // makes `t` use this template
  std::map<std::string, Bytes> files_; std::map<std::string, std::string> kits_;
  bool enact(const Level& l, Level& out); std::map<int, int> gives_, tough_; std::set<int> again_; bool acted_ = false; // by object: the lums it gives once, the hits it takes before its movement begins, and whether that can begin again
  Value steps(const Item& i, Value m); std::set<int> signalled_; // set off by a step of a movement
  bool introduce(const Level& l, Level& out); bool led_ = false; // whether the chests wait for their intros already
  bool heard_ = false; // the sounds of triggers are in the level as things already
  std::vector<std::pair<Vec2, Value>> portrait(const Item& i, bool play); // what belongs to a painting besides its frame, and where
  Value ropePoint(Value& t, const Item& i, const std::string& name);
  static Value bareScene(); void rescueRooms(const Level& l, std::vector<Value>& actors);
  static int countTeensies(const Level& l, std::vector<Value>& actors);
  bool addMood(const Mood& m, const std::string& name, std::vector<Value>& actors);
  bool finish(const Value& scene, Bytes& out);
  Catalog& catalog_;
  int teensies_ = 0; std::vector<Job> jobs_;
  std::vector<SongSpot> songs_;
  std::string error_, point_;
  std::vector<int> missing_;
};

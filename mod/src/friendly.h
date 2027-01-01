// The game settings a level maker meets first, in plain words. The rest are in the list "All game settings".
// A setting is only named here when the game's code, its own data or the levels it comes with show what it does.
#pragma once
#include <initializer_list>

struct Friendly {
  enum Kind { Switch, Amount, Choice };
  /** How the stored number is shown. Turned: the other way round, so that left of something counts up too. Beat: radians a second as seconds per round. Degrees: radians as degrees. Half: the game counts from the middle, people count the whole. Percent: a part of one as percent. */
  enum Show { Plain, Whole, Turned, Beat, Degrees, Half, Percent };
  struct Option { int value; const char *name, *tip; const char* only = nullptr; }; // only: the tested objects that can do it
  const char *path, *name, *tip;
  Kind kind = Switch;
  float per = 0, lo = 0, hi = 0; const char* format = "";   // Amount, as shown
  Show show = Plain;
  const char* none = nullptr; float off = 0;                // Amount: what `off` and anything below it is called, when that is a special value
  const char* needs = nullptr; int is = 0;                              // only does something while this other setting is above zero, or exactly `is`
  const char* only = nullptr;                               // the tested objects it works for; others keep it in the full list
  std::initializer_list<Option> options = {};
  std::initializer_list<const char*> with = {};             // changes along with it; after a "1:" as one divided by it
};

#define FOE "8ddacc87/"
#define SHOT "b782c5cd/timedSpawnerData/"
#define MINE "15da355c/"
#define GROW "760b164e/branch/components/0/"
#define DARK "44c66e5e/"
#define CAM "6c8dd66e/CM/"
inline const Friendly FRIENDLY[] = {
  // Dark Rayman, whose zone sends these along with its call.
  {.path = "~ed9d88d/onEnterEvent/activateDelaySec", .name = "Comes after", .tip = "How long after you came in here he appears. He then does what you did that long ago, so less is harder", .kind = Friendly::Amount, .per = .01f, .lo = .3f, .hi = 10, .format = "%.2f s", .only = "Dark Rayman"},
  {.path = "~ed9d88d/onEnterEvent/attackOwner", .name = "Hurts who he copies", .tip = "Off: he goes through the player he follows", .only = "Dark Rayman"},
  {.path = "~ed9d88d/onEnterEvent/attackOthers", .name = "Hurts the others", .tip = "Off: he goes through the other players", .only = "Dark Rayman"},
  // Enemies. The red fish has the same settings under another number, see Editor::placeOf.
  {.path = FOE "useTrigger", .name = "Hidden until triggered", .tip = "It is not there until a trigger linked to it goes off"},
  {.path = FOE "appearType", .name = "Arrives", .tip = "", .kind = Friendly::Choice, .only = "Lividstone|Toad|Shooting toad|Toad in armour|Toad with shield|Big red toad|Ogre|Ogre with weapon|Skeleton|Skeleton with guitar|Skeleton with trumpet", .options = {
    {3, "It is just there", "Nothing special. With \"Hidden until triggered\" it pops up"},
    {0, "Out of the ground", "It leaps out of the ground when its trigger goes off", "Lividstone|Shooting toad|Toad in armour|Toad with shield"},
    {1, "By parachute", "It floats down when its trigger goes off", "Lividstone|Toad|Shooting toad|Toad in armour"},
    {2, "Jumps in", "It leaps in from the background and lands here when its trigger goes off. Give it a depth above 1 to come from the front", "Lividstone|Toad|Shooting toad|Toad in armour|Big red toad"},
    {4, "Rolls in", "It leaps in rolled up like a ball and lands here when its trigger goes off. Give it a depth above 1 to come from the front", "Lividstone|Toad|Shooting toad|Toad in armour"},
    {6, "Falls from the sky", "It crashes down", "Ogre|Ogre with weapon"},
    {8, "Drops in from above", "It comes down from above when players get near", "Skeleton|Skeleton with guitar|Skeleton with trumpet"}}},
  {.path = FOE "useChargeDirect", .name = "Runs at the players", .tip = "It charges as soon as it is there", .only = "Lividstone|Toad|Ogre|Minotaur"},
  {.path = FOE "useRoaming", .name = "Walks about", .tip = "Otherwise it waits where it stands", .only = "Toad|Shooting toad|Lividstone|Lividstone with shield|Minotaur|Skeleton|Skeleton with guitar|Underwater toad|Toad in armour|Toad with shield|Cleaning minotaur|Skeleton with trumpet|Red dark one"},
  {.path = FOE "limitLeft", .name = "Left at most", .tip = "How far to the left of its place it walks. The two lines in the level show it", .kind = Friendly::Amount, .per = .05f, .lo = 0, .hi = 50, .format = "%.1f m", .show = Friendly::Turned, .none = "no limit", .needs = FOE "useRoaming"},
  {.path = FOE "limitRight", .name = "Right at most", .tip = "How far to the right of its place it walks. The two lines in the level show it", .kind = Friendly::Amount, .per = .05f, .lo = 0, .hi = 50, .format = "%.1f m", .none = "no limit", .needs = FOE "useRoaming"},
  {.path = FOE "distRoamingUnderWater", .name = "Swims about within", .tip = "How far it goes from its place", .kind = Friendly::Amount, .per = .05f, .lo = .1f, .hi = 50, .format = "%.1f m", .needs = FOE "useRoaming", .only = "Underwater toad"},
  {.path = FOE "useRangedAttack", .name = "Shoots", .tip = "It shoots by itself, over and over", .only = "Shooting toad|Lividstone|Minotaur|Shooting minotaur|Underwater toad"},
  {.path = FOE "RA_countBulletBySequence", .name = "Shots in a row", .tip = "How many before it takes a longer break", .kind = Friendly::Amount, .per = .05f, .lo = 1, .hi = 20, .format = "%.0f", .show = Friendly::Whole, .needs = FOE "useRangedAttack"},
  {.path = FOE "RA_timeBetweenBullet", .name = "Time between them", .tip = "From one shot to the next in the same row", .kind = Friendly::Amount, .per = .02f, .lo = 0, .hi = 30, .format = "%.1f s", .needs = FOE "useRangedAttack"},
  {.path = FOE "RA_timeBetweenSequence", .name = "Break after the row", .tip = "How long it waits before the next row of shots", .kind = Friendly::Amount, .per = .02f, .lo = 0, .hi = 60, .format = "%.1f s", .needs = FOE "useRangedAttack"},
  {.path = FOE "RA_useAim", .name = "Aims at the players", .tip = "Otherwise it shoots straight ahead", .needs = FOE "useRangedAttack"},
  {.path = FOE "sleep", .name = "Asleep at first", .tip = "It sleeps when the players get there", .only = "Lividstone|Dark one|Red dark one"},
  // Kept in its template, see Cook::retune.
  {.path = "~f3259b14/lifePoints", .name = "Hits it takes", .tip = "How often players have to hit it until it is beaten", .kind = Friendly::Amount, .per = .05f, .lo = 1, .hi = 100, .format = "%.0f", .show = Friendly::Whole},
  {.path = "~f3259b14/hitReward", .name = "Lums when hit", .tip = "How many lums each hit gives", .kind = Friendly::Amount, .per = .05f, .lo = 0, .hi = 100, .format = "%.0f", .show = Friendly::Whole},
  {.path = "~f3259b14/rehitReward", .name = "Lums for more hits", .tip = "How many lums it gives when it is hit again while it flies", .kind = Friendly::Amount, .per = .05f, .lo = 0, .hi = 100, .format = "%.0f", .show = Friendly::Whole},
  {.path = "~f3259b14/deathReward", .name = "Lums when beaten", .tip = "How many more lums the last hit gives", .kind = Friendly::Amount, .per = .05f, .lo = 0, .hi = 100, .format = "%.0f", .show = Friendly::Whole},
  {.path = "~f3259b14/heartReward", .name = "Gives a heart", .tip = "Players get a heart when they beat it"},
  {.path = "~f3259b14/immuneToPlayerHits", .name = "Cannot be hit", .tip = "Hits of the players do nothing to it"},
  {.path = "~715c8c35/LumRewardNb", .name = "Lums it gives", .tip = "How many lums jumping on it gives", .kind = Friendly::Amount, .per = .05f, .lo = 0, .hi = 100, .format = "%.0f", .show = Friendly::Whole},
  {.path = "~a7e2fa94/lumsToGive", .name = "Lums it gives", .tip = "How many lums it gives when Murphy touches it", .kind = Friendly::Amount, .per = .05f, .lo = 0, .hi = 100, .format = "%.0f", .show = Friendly::Whole},
  // The treasure chest. Stops of its route can have speeds of their own, see chest.cpp
  {.path = "~4751ff08/genericBehavior/lumsToGiveMax", .name = "Lums it gives", .tip = "How many lums come out when it breaks open", .kind = Friendly::Amount, .per = .05f, .lo = 0, .hi = 200, .format = "%.0f", .show = Friendly::Whole, .only = "Treasure chest"},
  {.path = "~4751ff08/genericBehavior/minSpeed", .name = "Speed, players far", .tip = "How fast it is while the players are far behind. A stop can have a speed of its own", .kind = Friendly::Amount, .per = .05f, .lo = .1f, .hi = 100, .format = "%.1f m/s", .only = "Treasure chest"},
  {.path = "~4751ff08/genericBehavior/maxSpeed", .name = "Speed, players close", .tip = "How fast it is with a player right behind it", .kind = Friendly::Amount, .per = .05f, .lo = .1f, .hi = 100, .format = "%.1f m/s", .only = "Treasure chest"},
  {.path = "~4751ff08/genericBehavior/swimMinSpeed", .name = "Swims, players far", .tip = "The same in water", .kind = Friendly::Amount, .per = .05f, .lo = .1f, .hi = 100, .format = "%.1f m/s", .only = "Treasure chest"},
  {.path = "~4751ff08/genericBehavior/swimMaxSpeed", .name = "Swims, players close", .tip = "The same in water", .kind = Friendly::Amount, .per = .05f, .lo = .1f, .hi = 100, .format = "%.1f m/s", .only = "Treasure chest"},
  {.path = "~4751ff08/genericBehavior/safeDistance", .name = "Close is within", .tip = "From this distance on it gets faster the closer a player is", .kind = Friendly::Amount, .per = .05f, .lo = .1f, .hi = 100, .format = "%.1f m", .only = "Treasure chest"},
  {.path = "~4751ff08/genericBehavior/reducedScale", .name = "Size when small", .tip = "For stops with Changes size on the way", .kind = Friendly::Amount, .per = .01f, .lo = .1f, .hi = 20, .format = "x %.2f", .only = "Treasure chest"},
  {.path = "~4751ff08/genericBehavior/forceBreakable", .name = "Can always be hit", .tip = "Players can break it open anywhere on its route, not only at the last stop", .only = "Treasure chest"},
  // Things that move by themselves
  {.path = "b5a9e174/autoStart", .name = "Moves from the start", .tip = "Off: it waits for a trigger linked to it", .only = "Moving bean|Da Vinci platform|Glowing fish|Anglerfish|Fakir with long beard|Spiky fish|Swinging pan|Swinging spiked gear|Circling janod|Jellyfish|Press|Blowfish|Turning pepper mill|Fakir with plate|Red fish"},
  {.path = "b5a9e174/syncOffset", .name = "Starts at", .tip = "How far along its round it begins. Give several of them different numbers and they take turns", .kind = Friendly::Amount, .per = .5f, .lo = 0, .hi = 99, .format = "%.0f%%", .show = Friendly::Percent, .only = "Moving bean|Da Vinci platform|Glowing fish|Anglerfish|Fakir with long beard|Spiky fish|Swinging pan|Swinging spiked gear|Circling janod|Jellyfish|Press|Blowfish|Turning pepper mill|Fakir with plate|Red fish|Moving saw|Saw going round"},
  // Roots
  {.path = GROW "startCursor", .name = "Out from the start", .tip = "Off: it grows out when a trigger linked to it goes off. On: a trigger pulls it back in", .only = "Thorn root|Green thorn root|Friendly root|Lava root|Root on a trigger|Waterfall"},
  {.path = GROW "growSpeed", .name = "How fast it grows", .tip = "The game uses 2 to 30, mostly 10", .kind = Friendly::Amount, .per = .1f, .lo = .5f, .hi = 60, .format = "%.1f m/s", .only = "Thorn root|Green thorn root|Friendly root|Lava root|Root on a trigger|Waterfall"},
  {.path = GROW "retractSpeed", .name = "How fast it goes back", .tip = "The game uses 2 to 30, mostly 10", .kind = Friendly::Amount, .per = .1f, .lo = .5f, .hi = 60, .format = "%.1f m/s", .only = "Thorn root|Green thorn root|Friendly root|Lava root|Root on a trigger|Waterfall"},
  // From the game's code: it takes the first half, the second half or all of an S curve, mirrored on the way back.
  {.path = GROW "easeMode", .name = "Easing", .tip = "", .kind = Friendly::Choice, .only = "Thorn root|Green thorn root|Friendly root|Lava root|Root on a trigger|Waterfall", .options = {
    {0, "None", "It grows and goes back at the same speed all the way"},
    {1, "In", "It starts slowly and gets faster, both growing and going back"},
    {2, "Out", "It starts fast and slows down at the end, both growing and going back"},
    {3, "In and out", "It starts slowly and slows down again at the end, both growing and going back"}}},
  // Triggers
  {.path = "5e302a40/mode", .name = "Goes off", .tip = "", .kind = Friendly::Choice, .only = "Trigger, once|Trigger, every time|Trigger, on and off|Trigger on hit|Trigger, turns on|Trigger, turns off|Camera trigger|Music trigger", .options = {
    {1, "Once", "Only the first time. It stays used up when players restart from a checkpoint"}, {2, "Once, for good", "Only the first time. When players restart from a checkpoint it goes off again by itself"},
    {3, "Once per try", "Once, and once more each time players restart from a checkpoint"}, {4, "Every time", "Each time it is touched"}}},
  {.path = "2abcd46d/mode", .name = "Goes off", .tip = "", .kind = Friendly::Choice, .options = {
    {1, "Once", "Only the first time. It stays used up when players restart from a checkpoint"}, {2, "Once, for good", "Only the first time. When players restart from a checkpoint it goes off again by itself"},
    {3, "Once per try", "Once, and once more each time players restart from a checkpoint"}, {4, "Every time", "Each time everyone is in it"}}},
  {.path = "2abcd46d/timeBeforeActivation", .name = "Waits at most", .tip = "It goes off after this time, even when not everyone is there", .kind = Friendly::Amount, .per = .05f, .lo = 0, .hi = 60, .format = "%.1f s"},
  // Hazards
  {.path = "d6ae6b90/LaserSendPafAlone", .name = "Hurts the players", .tip = "Off: it only changes colour when they touch it", .only = "Laser"},
  {.path = "d6ae6b90/Length", .name = "Length", .tip = "How long the beam is", .kind = Friendly::Amount, .per = .02f, .lo = .5f, .hi = 40, .format = "%.1f m", .show = Friendly::Half, .with = {"c3701255/laserLength", "1:c3701255/textureRatio"}},
  {.path = "b782c5cd/startActive", .name = "Starts by itself", .tip = "Off: it waits for a trigger linked to it"},
  {.path = SHOT "spawnDelay", .name = "First shot after", .tip = "How long it waits before the first shot. Lets several launchers take turns", .kind = Friendly::Amount, .per = .02f, .lo = 0, .hi = 60, .format = "%.1f s"},
  {.path = SHOT "spawnRate", .name = "Time between shots", .tip = "Shorter is harder", .kind = Friendly::Amount, .per = .02f, .lo = .1f, .hi = 60, .format = "%.1f s"},
  {.path = SHOT "burstElementsCount", .name = "Takes a break after", .tip = "How many shots come before a longer break", .kind = Friendly::Amount, .per = .05f, .lo = -1, .hi = 50, .format = "%.0f shots", .show = Friendly::Whole, .none = "no break", .off = -1},
  {.path = SHOT "burstDelay", .name = "Length of the break", .tip = "How long it waits before it shoots again", .kind = Friendly::Amount, .per = .02f, .lo = 0, .hi = 60, .format = "%.1f s", .needs = SHOT "burstElementsCount"},
  {.path = MINE "HorizontalAmplitude", .name = "Sways sideways", .tip = "How far it drifts to each side of its place", .kind = Friendly::Amount, .per = .01f, .lo = 0, .hi = 20, .format = "%.2f m", .none = "no"},
  {.path = MINE "HorizontalFreq", .name = "Time for one sway", .tip = "There and back, sideways", .kind = Friendly::Amount, .per = .02f, .lo = .3f, .hi = 60, .format = "%.1f s", .show = Friendly::Beat, .needs = MINE "HorizontalAmplitude"},
  {.path = MINE "VerticalAmplitude", .name = "Bobs up and down", .tip = "How far it goes above and below its place", .kind = Friendly::Amount, .per = .01f, .lo = 0, .hi = 20, .format = "%.2f m", .none = "no"},
  {.path = MINE "VerticalFreq", .name = "Time for one bob", .tip = "Up and down again", .kind = Friendly::Amount, .per = .02f, .lo = .3f, .hi = 60, .format = "%.1f s", .show = Friendly::Beat, .needs = MINE "VerticalAmplitude"},
  // Platforms
  {.path = "5941deb5/keepOrientation", .name = "Stays upright", .tip = "It does not turn along when it moves or hangs on something that turns"},
  {.path = "4890020d/startOpen", .name = "Blows from the start", .tip = "Off: it waits for a trigger linked to it", .only = "Geyser"},
  {.path = "4890020d/platformHeight", .name = "How high it carries", .tip = "Up to where it lifts the players", .kind = Friendly::Amount, .per = .05f, .lo = 1, .hi = 40, .format = "%.1f m", .only = "Geyser"},
  {.path = "394ed704/move/maxPosLimit", .name = "How far it goes", .tip = "As far as Murphy can push it", .kind = Friendly::Amount, .per = .05f, .lo = .5f, .hi = 60, .format = "%.1f m", .only = "Sliding platform|Rising platform"},
  {.path = "fff2ff90/move/maxPosLimit", .name = "How far it goes", .tip = "As far as Murphy can push it", .kind = Friendly::Amount, .per = .05f, .lo = .5f, .hi = 60, .format = "%.1f m", .only = "Wagon"},
  {.path = "9b9ee530/angleMax", .name = "Turns left up to", .tip = "How far Murphy can turn it to the left", .kind = Friendly::Amount, .per = .5f, .lo = 0, .hi = 360, .format = "%.0f deg", .only = "Murphy's wheel"},
  {.path = "9b9ee530/angleMin", .name = "Turns right up to", .tip = "How far Murphy can turn it to the right", .kind = Friendly::Amount, .per = .5f, .lo = 0, .hi = 360, .format = "%.0f deg", .show = Friendly::Turned, .only = "Murphy's wheel"},
  {.path = "cf8eb8a6/moveList/0/dir/1", .name = "How high it flies", .tip = "It goes up this far when a player lands on it", .kind = Friendly::Amount, .per = .05f, .lo = 1, .hi = 60, .format = "%.1f m", .only = "Rocket platform"},
  {.path = "cf8eb8a6/moveList/0/period", .name = "Flight time", .tip = "How long the way up takes. Less is faster", .kind = Friendly::Amount, .per = .02f, .lo = .3f, .hi = 20, .format = "%.1f s", .only = "Rocket platform"},
  {.path = "ea979020/initLenth", .name = "Length", .tip = "How long it is. Play the level to see it change", .kind = Friendly::Amount, .per = .05f, .lo = 1, .hi = 40, .format = "%.1f m", .only = "Cut plant"},
  // Things to dig through
  {.path = "c4bd15d/Brush_Radius", .name = "Size of the holes", .tip = "How much one bite takes away", .kind = Friendly::Amount, .per = .01f, .lo = .3f, .hi = 5, .format = "%.1f m"},
  {.path = "c4bd15d/Regeneration_Speed", .name = "Grows back", .tip = "How fast holes close again. Zero: never", .kind = Friendly::Amount, .per = .02f, .lo = 0, .hi = 10, .format = "%.1f", .none = "never"},
  {.path = "c4bd15d/Regeneration_StartDelay", .name = "Waits before that", .tip = "How long a hole stays open before it starts to close", .kind = Friendly::Amount, .per = .02f, .lo = 0, .hi = 60, .format = "%.1f s", .needs = "c4bd15d/Regeneration_Speed"},
  // Collectibles
  {.path = "7a3f8663/spawnMode", .name = "Appear", .tip = "", .kind = Friendly::Choice, .only = "Lum chain", .options = {
    {1, "From the start", "They are there when players come"}, {0, "On a trigger", "They come out one after the other when a trigger linked to them goes off"}, {4, "On a trigger, with a spark", "A spark flies ahead, then they come out one after the other"}}},
  {.path = "7a3f8663/chainOrder", .name = "The purple one", .tip = "", .kind = Friendly::Choice, .only = "Lum chain", .options = {{1, "At the start", "The end it is placed by"}, {0, "At the far end", "The other end of the path"}}},
  {.path = "7a3f8663/nbLumsInPattern", .name = "Lums", .tip = "How many come out", .kind = Friendly::Amount, .per = .05f, .lo = 1, .hi = 50, .format = "%.0f", .show = Friendly::Whole, .only = "Lum chain"},
  {.path = "7a3f8663/distanceBetweenFinalPositions", .name = "Space between them", .tip = "The path gets longer or shorter with it", .kind = Friendly::Amount, .per = .02f, .lo = .3f, .hi = 20, .format = "%.1f m", .only = "Lum chain"},
  {.path = "7a3f8663/moveSpeed", .name = "How fast they fly", .tip = "Metres a second along the path. The game's usual is 8", .kind = Friendly::Amount, .per = .05f, .lo = .5f, .hi = 60, .format = "%.1f m/s", .only = "Lum chain"},
  {.path = "f2dc9ca7/lumsGiven", .name = "Lums inside", .tip = "How many lums it gives", .kind = Friendly::Amount, .per = .05f, .lo = 0, .hi = 50, .format = "%.0f", .show = Friendly::Whole},
  {.path = "7764263/numColumn", .name = "Rows of fish", .tip = "How many next to each other. The game uses 2 to 10", .kind = Friendly::Amount, .per = .05f, .lo = 1, .hi = 14, .format = "%.0f", .show = Friendly::Whole},
  {.path = "7764263/numFishPerColumn", .name = "Fish in a row", .tip = "The game uses 2 to 8", .kind = Friendly::Amount, .per = .05f, .lo = 1, .hi = 14, .format = "%.0f", .show = Friendly::Whole},
  // Dark creatures
  {.path = DARK "MaxCreatures", .name = "How many", .tip = "At most this many at once. Stock levels use 30 to 250", .kind = Friendly::Amount, .per = .5f, .lo = 1, .hi = 250, .format = "%.0f", .show = Friendly::Whole},
  {.path = DARK "AllAtStart", .name = "All there at once", .tip = "Otherwise they come out one after the other"},
  {.path = DARK "DarkCreatureSimulation/DetectionDistance", .name = "Notice players from", .tip = "How close players have to come", .kind = Friendly::Amount, .per = .1f, .lo = 1, .hi = 100, .format = "%.0f m"},
  {.path = DARK "DarkCreatureSimulation/AttackDistance", .name = "Attack from", .tip = "How close players have to come before they jump at them", .kind = Friendly::Amount, .per = .1f, .lo = 1, .hi = 100, .format = "%.0f m"},
};

/** What the parts of a thing are, for the full list. */
/** The parts of templates, by what they do. Those left out only hold pictures, sounds and names of animations. */
inline const char* const KNOWN[][2] = {{"f3259b14", "Enemy"}, {"5e4bcf60", "Enemy"}, {"397de58b", "Behaviour"}, {"52fec833", "Behaviour"}, {"db7d11dd", "Behaviour"}, {"a8df0d8f", "When hit"}, {"7dd767e3", "When hit"}, {"745f2ed5", "When hit"}, {"28550806", "Walking"}, {"e85b6a29", "Body"}, {"866d16a7", "Shape"}, {"684ef200", "Where it is hit"}, {"3a92d482", "Where players set it off"}, {"752cd0be", "Where the camera sets it off"}, {"ed9d88d", "Being set off"}, {"82597ef2", "Being set off"}, {"aac45215", "Own movement"}, {"542a5d77", "Bounce"}, {"e338fab2", "Spikes"}, {"715c8c35", "Bumper"}, {"4ab4165e", "Breaking"}, {"4751ff08", "Breaking"}, {"93bdc7b", "Breaking"}, {"7698e7b6", "Breaking"}, {"9a581842", "Slide"}, {"600c4010", "Slide"}, {"d7767023", "Reacting"}, {"47c0af3e", "Standing on it"}, {"cab78f1e", "Launcher"}, {"60b7dc1", "Relay"}, {"a7e2fa94", "Murphy's touch"}, {"be62ea71", "Murphy's touch"}, {"c253aa58", "Murphy's touch"}, {"cb67a691", "Wind"}, {"56987861", "Behaviours"}, {"f941d2a2", "Spikes"}, {"ac5b8709", "Health"}, {"23d04434", "Branch"}};
inline const char* const PARTS[][2] = {{"8ddacc87", "Enemy"}, {"42014318", "Enemy"}, {"5e302a40", "Trigger"}, {"44376f1b", "Links"}, {"6c8dd66e", "Camera zone"}, {"b5a9e174", "Own movement"}, {"b782c5cd", "Launcher"}, {"ea979020", "Rope"}, {"7a3f8663", "Lum chain"},
  {"4890020d", "Geyser"}, {"c4bd15d", "Digging"}, {"44c66e5e", "Dark creatures"}, {"15da355c", "Mine"}, {"d6ae6b90", "Beam"}, {"c3701255", "Picture of the beam"}, {"5941deb5", "Swing ring"}, {"2fba13a8", "Teensy"}};

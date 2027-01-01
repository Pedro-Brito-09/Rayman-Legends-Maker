// The route of a treasure chest: from stop to stop, each with what the chest does on the way there. (chest.cpp)
#pragma once
/** Numbers are kept in levels: append only. `tag` is what the game calls it. */
struct Way { const char *tag, *name, *tip; };
constexpr Way WAYS[] = {
  {"walk", "Run", "It runs here along the ground, and falls where there is none"},
  {"jump", "Jump", "It jumps here in a curve"},
  {"toFly", "Take off", "It gets into the air on the way here. Use it once, before Fly"},
  {"fly", "Fly", "It flies here in a straight line"},
  {"land", "Land", "It comes down from flying on the way here"},
  {"swim", "Swim", "It swims here"},
  {"dive", "Dive", "It jumps into water on the way here. Use it once, before Swim"},
  {"toCeiling", "Jump to the ceiling", "It jumps up here and goes on upside down, along the ceiling"},
  {"toFloor", "Drop to the floor", "It lets go of the ceiling and lands here on its feet"},
  {"skidAndWait", "Run, then wait", "It brakes on the way here and waits at this stop until a player is close, then goes on"},
  {"skidAndTaunt", "Run, then tease", "It brakes on the way here and teases the players at this stop until a trigger linked to the chest goes off again, then goes on"},
};
constexpr int WAY_COUNT = int(sizeof WAYS / sizeof *WAYS);
/** Numbers a stop can have: the setting, and the game's tag. */
struct Pace { const char* key; unsigned tag; };
constexpr Pace PACES[] = {{"chest/slow", 0x83afe6ca}, {"chest/fast", 0x4c65cd85}, {"chest/reach", 0x1868cdd1}};
/** What can change on the way to a stop: the setting with the number it has then, and the game's tag. */
struct Turn { const char* key; int is; unsigned tag; };
constexpr Turn TURNS[] = {{"chest/open", 1, 0x8cebdd28}, {"chest/open", 2, 0xc96a4fcf}, {"chest/camera", 1, 0xfb2c253e}, {"chest/camera", 2, 0x8938aad6}, {"chest/small", 1, 0xbcb30edd}};
constexpr unsigned WAY_TAG = 0xa7fb4eda;
constexpr const char *WAY = "chest/do", *AT_FIRST = "chest/first"; // AT_FIRST, on the chest: it begins at its first stop, wherever it stands itself
constexpr float SAME_PLACE = .5f; // a first stop this close to the chest is where it begins

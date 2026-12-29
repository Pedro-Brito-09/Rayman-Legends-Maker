// The game's own menu sounds, read from the player's archives and played beside the game's sound.
#pragma once
#include "archive.h"

enum class Sound { Hover, Click, Go, Back, Tick, PageIn, PageOut, Swipe, Ask, Open, Close, Type, Select, Place, Link, Erase, Toast, Bad, Count, Land, Confetti, Yeah, Cheers, Like, Sent, Three, Two, One, Start, COUNT };

class Sounds {
public:
  /** Reads the files. The rest happens on a thread of its own. Without a sound card or a file it stays quiet. */
  void load(GameFiles& files);
  /** `pitch` 1 is as recorded. The same sound twice within a moment plays once. */
  void play(Sound s, float pitch = 1, float volume = 1);
  float volume = 1;              // 0 to 1, for all of them
private:
  struct Player; Player* p_ = nullptr;   // never freed: its thread lives as long as the game
  unsigned long last_[int(Sound::COUNT)] = {};
};

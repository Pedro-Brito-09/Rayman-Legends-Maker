// Records the run being played, and shows earlier ones next to it.
#pragma once
#include "bridge.h"

class Race {
public:
  /** What to run against next time; an empty one for nobody. May also come while playing already. */
  void against(Replay r) { rival_ = std::move(r); added_ = -1; }
  const Replay& rival() const { return rival_; }
  /** Call every frame with the seconds since playing began. */
  void frame(double seconds);
  /** Call when playing is over, before the level goes, and until it says true. */
  bool stop();
  /** The run just played, up to `seconds`; empty if it could not be recorded whole. */
  Replay taken(double seconds) const;

private:
  struct Line { int who; Track track; Pose60 was; double at; }; // was: how they looked in the last picture, and when that was
  void record(double seconds);
  void show(double seconds);
  std::vector<Line> lines_; size_t poses_ = 0; bool running_ = false, lost_ = false; double last_ = 0, even_ = 0, pace_ = 0;
  Replay rival_; std::vector<int> number_; int added_ = -1; // -1: the game does not know them yet
};

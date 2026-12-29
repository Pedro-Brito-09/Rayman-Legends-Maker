// Records the run being played, and shows earlier ones next to it.
#pragma once
#include "bridge.h"

/** Evens out the times at which pictures are drawn. The game steps evenly, but we are called a little early or late. */
struct Steady {
  double last = 0, even = 0, pace = 1. / Replay::RATE;
  void begin(double s) { last = even = s; pace = 1. / Replay::RATE; }
  double next(double s);
};

class Race {
public:
  /** Nobody to run against. */
  void alone() { rivals_.clear(); number_.clear(); added_ = -1; }
  bool ran_ = false; // the game was seen running the ghosts since they were added
  /** One more run to run against, or to watch. May also come while playing already. False if there is no room for all its characters: the game has four places for ghosts. */
  bool against(Replay r);
  const std::vector<Replay>& rivals() const { return rivals_; }
  /** Call every frame before playing begins: the runs stand at their start already. */
  void ready();
  /** Call every frame with the seconds since playing began. */
  void frame(double seconds);
  /** In place of frame(), for looking on: shows the runs as they were at `seconds`, heard as well, and records nothing. The time may go any way; a run that is over stands still at its end. */
  void look(double seconds);
  /** Call when playing is over, before the level goes, and until it says true. */
  bool stop();
  /** The run just played, up to `seconds`; empty if it could not be recorded whole. */
  Replay taken(double seconds) const;

private:
  struct Line { int who; Track track; Pose60 was; double at; }; // was: how they looked in the last picture, and when that was
  void record(double seconds);
  void show(double seconds, bool stay);
  std::vector<Line> lines_; size_t poses_ = 0; bool running_ = false, waiting_ = false, lost_ = false; Steady clock_;
  std::vector<Replay> rivals_; std::vector<int> number_; int added_ = -1; // number_: for the characters of all runs, one after the other. added_: how many the game has; -1: it is not ready for them yet
};

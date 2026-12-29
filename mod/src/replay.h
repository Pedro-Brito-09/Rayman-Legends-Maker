// Recordings of a run ("ghosts"): what they hold and how they become a small file. Knows nothing about the game's addresses.
// Called replays in the code, as "ghost" already is the thing about to be placed in the editor.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

/** One value that steers a character's animation. The game keeps whole numbers and real ones apart. */
struct Knob { uint32_t id; bool whole; bool operator==(const Knob&) const = default; };
/** How one character looks at one moment. `knobs` are the bits of the values, in the order of Track::knobs. */
struct Pose60 { float x = 0, y = 0, z = 0, angle = 0, sx = 1, sy = 1; bool flip = false; uint32_t action = 0; std::vector<uint32_t> knobs; };
/** One character's run: a pose for every 60th of a second from `start` on. */
struct Track { uint32_t costume = 0, start = 0; std::vector<Knob> knobs; std::vector<Pose60> poses; };
struct Replay {
  static constexpr int RATE = 60;
  static constexpr size_t LONGEST = 60 * 60 * 30, MOST = 4; // half an hour of all characters together, so that a file from a stranger cannot fill the memory; and four characters
  static constexpr float FINE = 128; // places are kept to 1/128 of a unit, less than half a pixel
  uint32_t ms = 0; // the time it took
  std::vector<Track> tracks;
  bool empty() const { return tracks.empty(); }

  /** The file: "RG", a version, the time in ms, then everything squeezed. */
  std::string pack() const;
  /** False if it is damaged. Safe to call with anything: these files come from other players. */
  static bool unpack(const std::string& file, Replay& out);
  /** Rounds everything the way pack() does, so that it can be compared with what comes back. */
  Replay rounded() const;
};

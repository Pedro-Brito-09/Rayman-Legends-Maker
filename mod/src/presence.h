// Tells Discord on this PC what the player is doing, for the status under their name. Never makes the game wait, and works just as well without Discord.
#pragma once
#include <memory>
#include <string>

class Presence {
public:
  /** `app`: the number of our Discord app. `pipe`: where Discord listens, without the digit at the end. */
  explicit Presence(const std::string& app, const std::wstring& pipe = L"\\\\.\\pipe\\discord-ipc-");
  ~Presence();
  /** Call it as often as you like; only news are sent, and not too often. `since`: in seconds since 1970, for "elapsed". */
  void show(const std::string& details, const std::string& state, long long since);
  void hide();

private:
  struct Box;
  std::shared_ptr<Box> box_; // outlives us while its thread ends
};

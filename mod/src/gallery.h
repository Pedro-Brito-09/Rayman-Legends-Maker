// Paintings of shared levels in the game's gallery. It gets one more room length for each, before its right end.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "canvas.h"
#include "geom.h"

class Gallery {
public:
  struct Work { std::string id, name, by, key; int hard = 0; }; // key: names its files, see keyOf; hard: how many skulls its frame has
  static constexpr size_t MOST = 12;
  static constexpr const char* LEVEL = "world/home/level/home.isc";
  /** Another picture of the same level, or another number of skulls, is another key: the game keeps files it has loaded. */
  static std::string keyOf(const std::string& id, const std::string& picture, int hard = 0);
  void install(const std::wstring& gameFolder);
  const std::wstring& game() const { return game_; }
  /** What should hang there, from left to right. */
  void want(std::vector<Work> all) { works_ = std::move(all); due_ = 0; }
  const std::vector<Work>& works() const { return works_; }
  /** Whether the files of a painting are there. */
  bool made(const std::string& key) const;
  /** Makes them from a picture of the level, without making the game wait. */
  void make(const std::string& key, Canvas picture, int hard = 0) const;
  /** Deletes files of paintings that are no longer wanted. */
  void sweep() const;
  /** Once per frame while the player is in the game itself. */
  void frame(float dt);
  /** Once per frame while something else than the gallery may be shown. The game keeps the gallery behind a level, and would show in there what we hung up: it is put out of sight when the level begins to load, and taken out once it is there. */
  void away(bool loading);
  /** The level whose painting somebody jumped into, once. */
  std::string entered();
  /** Puts the players in front of the painting of this level when the gallery shows again. */
  void comeBackTo(const std::string& id) { back_ = id; hold_ = still_ = 0; }
  /** The level whose painting a player stands under. */
  std::string standing() const { return under_; }
  struct Tag { Vec2 at; std::string id, name, by; float near_; }; // near_: 0 to 1, how much somebody stands under it
  /** Where the names go, in the gallery's own coordinates. */
  const std::vector<Tag>& tags() const { return tags_; }

  /** The picture as it hangs there. */
  static Canvas paint(const Canvas& picture);
  /** The scene of one painting, with a piece of the gallery to stand in. Its middle is at 0, AWAY, out of sight until it is moved to its place. */
  static constexpr float AWAY = -3000;
  static bool scene(struct Shop& shop, const std::string& key, int hard = 0);

private:
  struct Hung { std::string key; void* piece; bool opens; };
  void letGo();
  bool arrange(); // true if nothing was left to do
  std::wstring game_; std::vector<Work> works_; std::vector<Hung> hung_; std::vector<Tag> tags_; std::map<std::string, float> glow_;
  std::string back_, under_, last_; float eyeY_ = 0, eyeZ_ = 0; // last_: the painting somebody jumped into; the height and distance the camera has in the gallery
  unsigned seen_ = 0; int wait_ = 0, due_ = 0, hold_ = 0, still_ = 0, inside_ = 0; bool view_ = false; float camera_ = 0, base_ = 0, end_ = 0, height_ = 0, left_ = 0, perLength_ = 0; bool found_ = false; unsigned cleared_ = 0, tidied_ = 0; bool hidden_ = false; // left_: where the zone of the camera starts, perLength_: its scale for each metre
};

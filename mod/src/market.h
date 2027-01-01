// The asset marketplace: a list and files on GitHub, made by assets/tool/issue.mjs. Fetching and making the archive happen on threads of their own.
#pragma once
#include <string>
/** File names as UTF-8, and back. */
std::string plainName(const std::wstring& name); std::wstring wideName(const std::string& name);
/** A name without accents, which the game's letters do not have. */
std::string plainLetters(const std::wstring& name);
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "film.h"
#include "pack.h"

struct Offer { std::string id, name, author, about, sha256, url, picture, scene; char kind = 'O'; int version = 1; double size = 0; };

class Market {
public:
  explicit Market(std::wstring game) : game_(std::move(game)), s_(std::make_shared<State>()) {}
  struct State {
    std::mutex lock;
    bool looking = false, known = false; std::string bad; std::vector<Offer> offers; unsigned long long when = 0;  // the list
    bool working = false, made = false; float part = 0; std::vector<std::string> doing; std::string failed; PackReport report; // assets on their way, by id. made: the new archive waits to be put in place
    std::vector<std::pair<std::string, std::string>> pictures;                                                     // address and file
  };
  State& state() { return *s_; }
  /** Asks for the list, unless it is younger than `age` in milliseconds. */
  void look(unsigned long long age);
  /** Each makes the archive anew; one at a time. */
  void get(const std::vector<Offer>& all);
  /** `kind`: what a picture becomes, one of picture::KINDS. `hitbox`: as picture::corners() reads it, or nothing for the shape of the picture. */
  void add(const std::wstring& file, const std::string& id, const std::string& name, char kind = 'S', const std::string& hitbox = "", const Strip& film = {}, const Moving& moves = {}, const Deed& does = {}, const Edge& edge = {});
  void drop(const std::string& id);
  void picture(const std::string& url);
  /** What to ask picture() for to get a small picture of a file on this PC, 1.75 times as wide as high. */
  static std::string thumb(const std::wstring& file) { return "file:" + plainName(file); }
  /** The packs the player put into LevelEditor\my assets: files and names. */
  std::vector<std::wstring> mine() const;
  /** Whether one of them is a folder. */
  bool isFolder(const std::wstring& name) const;
  std::wstring folder() const { return game_ + L"\\LevelEditor\\my assets"; }
  static std::string ownId(const std::wstring& file);
  /** Reads the list. False if it makes no sense; single packs that make none are left out. */
  static bool parse(const std::string& text, std::vector<Offer>& out);
private:
  bool begin(const std::vector<std::string>& doing);
  std::wstring game_; std::shared_ptr<State> s_;
};

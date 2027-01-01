// The asset marketplace: a list and files on GitHub, made by assets/tool/issue.mjs. Fetching and making the archive happen on threads of their own.
#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <vector>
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
  void add(const std::wstring& file, const std::string& id, const std::string& name);
  void drop(const std::string& id);
  void picture(const std::string& url);
  /** The packs the player put into LevelEditor\my assets: files and names. */
  std::vector<std::wstring> mine() const;
  std::wstring folder() const { return game_ + L"\\LevelEditor\\my assets"; }
  static std::string ownId(const std::wstring& file);
  /** Reads the list. False if it makes no sense; single packs that make none are left out. */
  static bool parse(const std::string& text, std::vector<Offer>& out);
private:
  bool begin(const std::vector<std::string>& doing);
  std::wstring game_; std::shared_ptr<State> s_;
};

// The player's levels on disk: one file each, in LevelEditor\levels.
#pragma once
#include <string>
#include <vector>
#include "level.h"

class Store {
public:
  struct Entry { std::wstring file; std::string name; uint64_t time; std::string hub, under, online; }; // the last three: see Level
  explicit Store(const std::wstring& gameFolder);
  /** Newest first. */
  std::vector<Entry> list(bool presets = false) const;
  bool open(const std::wstring& file, Level& out, std::string& error) const;
  /** Writes a new file first and then swaps it in, so a crash cannot damage a level. Fills in `file` for a new level. */
  /** `aside`: keep what was there before as an older version. */
  bool save(const Level& l, std::wstring& file, bool preset = false, bool aside = true) const;
  /** What a level was before it was saved over, newest first. Kept in LevelEditor\older, a few for each level. */
  std::vector<Entry> older(const std::wstring& file) const;
  void autosave(const Level& l) const;
  bool hasAutosave() const;
  bool openAutosave(Level& out) const;
  void clearAutosave() const;
  /** To the recycle bin. */
  bool remove(const std::wstring& file) const;
  /** A small note kept between sessions, such as the author's name. */
  /** `keep`: what is read here will be saved again. Saving waits for that. */
  Value settings(bool keep = true) const;
  void saveSettings(const Value& v) const;
  mutable bool known_ = false; // the settings were read, or there are none
  std::wstring folder() const { return folder_; }
  /** For recorded runs. */
  std::wstring runs() const { return own_ + L"ghosts\\"; }

  static bool write(const std::wstring& file, const std::string& text);
  static bool read(const std::wstring& file, std::string& text);

private:
  void keepOlder(const std::wstring& file, const std::string& fresh) const;
  std::wstring folder_, own_, presets_;
};

// Read-only access to the player's own UbiArt .ipk archives.
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

using Bytes = std::vector<uint8_t>;

/** Unpacks zlib or raw deflate data. Returns false if the data is damaged or not exactly `size` bytes long. */
bool inflate(const uint8_t* data, size_t length, size_t size, Bytes& out);

class Archive {
public:
  struct Entry { uint32_t size, packed; uint64_t offset; };
#ifdef READ_TEST
  static inline bool broken = false; // as if the disk gave nothing
#endif
  bool open(const std::wstring& file);
  Archive() = default;
  Archive(Archive&& o) noexcept : f_(o.f_), base_(o.base_), entries_(std::move(o.entries_)) { o.f_ = nullptr; }
  ~Archive() { if (f_) fclose(f_); }
  bool read(const std::string& path, Bytes& out);
  /** As it is stored, still packed if it was. */
  bool raw(const Entry& e, Bytes& out);
  void close() { if (f_) fclose(f_); f_ = nullptr; entries_.clear(); }
  const std::unordered_map<std::string, Entry>& entries() const { return entries_; }

private:
  FILE* f_ = nullptr;
  uint32_t base_ = 0;
  std::unordered_map<std::string, Entry> entries_;
};

/** Every archive of the game, searched in the order the game would. Paths leave out "cache/itf_cooked/pc/". */
class GameFiles {
public:
  void open(const std::wstring& gameFolder);
  bool read(const std::string& path, Bytes& out);
  std::vector<Archive>& archives() { return archives_; }
  static constexpr const char* COOKED = "cache/itf_cooked/pc/";

private:
  std::vector<Archive> archives_;
};

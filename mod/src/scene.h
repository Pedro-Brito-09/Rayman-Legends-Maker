// Reads and writes the game's cooked scenes and actors. C++ twin of src/scene/codec.mjs; both follow the same layout file.
#pragma once
#include <map>
#include <memory>
#include "archive.h"
#include "value.h"

uint32_t stringId(const std::string& text);

class SceneCodec {
public:
  /** `layout` is the text of schema.json. */
  explicit SceneCodec(const std::string& layout);
  ~SceneCodec();
  /** Kinds: "scene" and "actor". On failure returns false and explains in error(). */
  bool read(const Bytes& data, const char* kind, Value& out);
  bool write(const Value& v, const char* kind, Bytes& out);
  const std::string& error() const { return error_; }

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  std::string error_;
};

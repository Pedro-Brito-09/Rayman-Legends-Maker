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
  /** A template: {"$size", "actor"}, where each object says in "$size" how much memory it takes. */
  bool readTemplate(const Bytes& data, Value& out);
  bool writeTemplate(const Value& v, Bytes& out);
  /** The same, but components that cannot be read are kept as they are, in "$raw". */
  bool readAll(const Bytes& data, Value& out);
  /** The text form of a file, by what its name ends with (".tpl", ".act", ".isc" and so on, without ".ckd"). Empty if it cannot be read. */
  std::string text(const Bytes& data, const std::string& ending);
  /** Makes the file from its text form. Settings that are not there get the value most of the game's own files have. */
  bool cook(const std::string& text, const std::string& ending, Bytes& out);
  /** Whether files that end like this have a text form. */
  static bool hasText(const std::string& ending);
  /** A number in a template: where it stands in the file, and as what. Paths begin with the class of the part. */
  struct Mark { enum As : uint8_t { Byte, Whole, Signed, Short, Float } as; size_t at; };
  struct Parts { std::map<std::string, Value> of; std::map<std::string, Mark> marks; };
  /** The parts of a template that can be read, also when the file as a whole cannot. The first of each class. */
  Parts parts(const Bytes& data);
  const std::string& error() const { return error_; }

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  std::string error_;
};

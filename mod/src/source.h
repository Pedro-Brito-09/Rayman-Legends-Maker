// The text form of the game's files, like the one their makers wrote: tables of names and values. Only the writing down of tables is here, what belongs where is up to SceneCodec.
#pragma once
#include <string>
#include "value.h"

namespace source {
/** Reads `params = { ... }` or only the table. A table without names becomes an array. Says what is wrong and in which line, or nothing. */
std::string parse(const std::string& text, Value& out);
std::string quoted(const std::string& s);
/** The shortest way to write a number down that gives the same one again. */
std::string number(double n, bool real);
}

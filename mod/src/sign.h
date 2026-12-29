#pragma once
#include "gfx.h"
#include <string>

/** Draws the symbol of a thing that cannot be seen until played, `half` pixels to each side. False if `name` has none. */
bool sign(Gfx& g, const std::string& name, Vec2 at, float half, float alpha = 1);
/** The name of the symbol that fits a thing: its own, or one for its kind, by its file. Empty if only its file cannot tell. */
std::string symbol(const std::string& name, const std::string& file);

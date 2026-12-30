#pragma once
#include "gfx.h"
#include <string>

/** Draws the symbol of a thing that cannot be seen until played, `half` pixels to each side. False if `name` has none. */
bool sign(Gfx& g, const std::string& name, Vec2 at, float half, float alpha = 1, bool on = false);
/** Whether the mod has a drawing of its own for this very thing, because the game has no icon that says as much. */
bool ownSign(const std::string& name);
/** Whether the game has an icon for a tag. */
bool tagSign(const std::string& tag);
/** The icon that fits best, by the name of the file alone. */
std::string guessSign(const std::string& file);
/** The name of the symbol that fits a thing: its own, or one for its kind, by its file. Empty if only its file cannot tell. */
std::string symbol(const std::string& name, const std::string& file);

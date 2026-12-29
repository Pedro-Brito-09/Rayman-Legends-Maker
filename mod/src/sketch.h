// Draws the small picture of a shared level out of the few numbers the server keeps for it (relay/look.mjs).
#pragma once
#include "pictures.h"
#include "level.h"

/** `r` in pixels, 16 by 9. Uses the palette's pictures; without them it shows ground and coloured dots. */
/** Things as they are in the level being made, as large as fits into `r`. */
void sketchItems(Gfx& g, Pictures& pictures, const std::vector<Item>& items, Rect r);
void drawSketch(Gfx& g, Pictures& pictures, const Value& look, uint32_t sky, Rect r);

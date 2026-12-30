// The picture on a painting that leads to another level: that level's own picture, and skulls for how hard it is.
#pragma once
#include <string>
#include "canvas.h"

/** 512 by 512, as the game's own level paintings are. `photo` may be empty; `hard`: 0 to 5, 0 if nobody knows. Everything that matters stays away from the edge, which the frame may cover. */
Canvas paintPoster(const Canvas& photo, const Canvas& skull, int hard);
/** A canvas out of pixels as Direct3D has them, blue first. */
Canvas fromPixels(const std::vector<uint32_t>& p, int w, int h);

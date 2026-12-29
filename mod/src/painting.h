// The picture of the gallery painting, put together from textures of the player's own game.
#pragma once
#include "canvas.h"

/** The sheet for the "Heroes" puppet: backdrop, characters, what stands behind them, title and shadow, each where that puppet looks for it. */
bool paintSheet(const std::function<bool(const std::string&, Bytes&)>& read, Canvas& sheet);
constexpr const char* PUPPET = "world/home/paintings_and_notifications/painting_collectionofheroes/";

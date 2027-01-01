// A player's own music and sounds: from an .mp3, .wav, .flac or whatever Windows can read to a sound of the game's kind. assets/tool/sounds.mjs does the same for the marketplace.
#pragma once
#include <string>
#include "archive.h"

namespace tune {
/** Whether a file is called like one of these. */
bool audio(const std::wstring& file);
/** The game's kind of it. Says what went wrong, or nothing. Takes a few seconds: not for the thread that draws. */
std::string convert(const std::wstring& file, Bytes& out);
/** Saves it as an .mp3 to send it, when the file is too large. Says what went wrong, or nothing. */
std::string shrink(const std::wstring& file, const std::wstring& to);
/** The same from samples: `n` pairs of left and right, 48000 a second. */
std::string cook(const float* s, size_t n, Bytes& out);
}

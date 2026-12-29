#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
/** Recognises the game by its code, so that an exe patched by other mods is fine as long as nothing has moved. */
namespace known {
struct Look { size_t places = 0, touched = 0; std::vector<uint32_t> lost; bool same() const { return places && lost.empty(); } };
/** Looks at a loaded exe. `lost` are the places (as in the exe file) around which nothing is as it was: another version of the game. */
Look at(const uint8_t* image);
/** The same code linked anew, as in the Ubisoft Connect version: `places` has where each address of ours is there. `lost` could not be found for sure. */
struct Found { std::vector<std::pair<uint32_t, uint32_t>> places; std::vector<uint32_t> lost; /** For the log: what the clues said about each lost one, and lines that mod/where.mjs finds the lost ones with. */ std::string votes; std::vector<std::string> look; };
/** `lose`: places to act as if their clues did not fit, for the tests. */
Found find(const uint8_t* image, const std::vector<uint32_t>& lose = {});
}

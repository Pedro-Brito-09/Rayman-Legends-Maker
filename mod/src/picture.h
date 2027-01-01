// A player's own .png as a piece of scenery. assets/tool/pictures.mjs does the same for the marketplace.
#pragma once
#include <string>
#include <vector>
#include "film.h"
#include "geom.h"
#include "pack.h"

class Canvas;
namespace picture {
/** Whether a file is called like one. */
bool image(const std::wstring& file);
/** Whether a file is a picture that save() can turn into one. */
bool known(const std::wstring& file);
/** Saves a picture of any kind Windows can read as .png. Says what went wrong, or nothing. */
std::string save(const std::wstring& from, const std::wstring& to);
/** A small picture of it as a .dds, to be shown 1.75 times as wide as high. Empty if it cannot be read. */
Bytes thumb(const std::wstring& file);
/** What a picture can become: scenery, ground that repeats it, or an object of its shape, which is solid, can be jumped onto from below, hurts or bounces. */
struct Kind { char key; const char *name, *tip; };
inline constexpr Kind KINDS[] = {{'S', "Scenery", "Only to look at. Nobody can touch it"}, {'G', "Ground", "Solid ground of any shape, with the picture repeated inside. Best with a picture whose sides fit together"}, {'O', "Solid", "An object to stand on, in the shape of the picture"}, {'P', "Platform", "An object to stand on. Players can jump up through it"}, {'D', "Deadly", "An object that hurts players who touch it"}, {'B', "Bouncy", "An object that players bounce on"}};
/** The corners of what can be seen of it, clockwise, from -0.5 to 0.5. */
std::vector<Vec2> shape(const Canvas& shot);
/** A corner of a hitbox drawn by hand, in thousandths of the picture from its top left. */
using Corner = std::pair<int, int>;
constexpr size_t CORNERS = 40; // the most one can have
/** As it is written down: "0,0 1000,0 500,1000". Empty if it is not. */
std::vector<Corner> corners(const std::string& text);
std::string written(const std::vector<Corner>& p);
/** Why this can be no hitbox, or nothing. */
std::string wrong(const std::vector<Corner>& p);
/** Which corners of a shape are its top, from the left end to the right one. */
std::vector<size_t> topOf(const std::vector<Vec2>& p);
std::vector<Vec2> placed(const std::vector<Corner>& p);
/** Reads a .png. Says what went wrong, or nothing. */
std::string read(const std::wstring& file, Canvas& out);
/** A .png as the game keeps pictures. Says what went wrong, or nothing. */
std::string texture(const std::wstring& file, Bytes& out);
/** The files of the asset `id` that shows it. Says what went wrong, or nothing. Takes a few seconds: not for the thread that draws. */
std::string convert(const std::wstring& file, const std::string& id, std::vector<pack::Blob>& out, char kind = 'S', const std::string& hitbox = "", const Strip& film = {}, bool moves = false, const Edge& edge = {});
/** The same from a picture that is read already. `moves`: scenery becomes an object, which can move; with several pictures it is one too. */
void make(const Canvas& shot, const std::string& id, std::vector<pack::Blob>& out, char kind = 'S', const std::string& hitbox = "", const Strip& film = {}, bool moves = false, const Edge& edge = {});
/** The pictures ground with edges is made of. All but the top may be empty: the sides then look like the top, and the bottom like the sides. In all of them outside is up. */
struct Edges { std::wstring fill, top, side, bottom; float tall = 1.5f; int feet = 50; };
/** Puts them on one sheet with corners bent out of the strips, and saves that as a .png. */
std::string ground(const Edges& from, const std::wstring& to, Edge& edge);
/** One of the pictures on a sheet. */
Canvas part(const Canvas& sheet, const Strip& film, int which);
/** Puts several files, or the pictures of an animated .gif, on one sheet and saves that as a .png. */
std::string sheet(const std::vector<std::wstring>& files, const std::wstring& to, Strip& film);
}

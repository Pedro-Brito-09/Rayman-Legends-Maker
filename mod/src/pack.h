// Asset packs: files other players made for the game. All that are installed are in one archive of ours, RL_Maker.ipk, next to the game's own.
#pragma once
#include <string>
#include <vector>
#include "archive.h"
#include "value.h"

/** Something of a pack that can be placed in a level. `kind` is as in catalog.tsv: O, G, L or S. M and N are music and sounds: they are chosen where sounds are, not placed. */
struct PackThing { std::string ref, name, file; char kind = 'O'; int pictures = 0; float size = 1; };
struct Pack {
  std::string id, name, author, about, sha256; // sha256: of the download it came from
  bool own = false;                            // from a file on this PC, not from the marketplace
  double bytes = 0;
  std::string film, moves, does;                     // how an object made of pictures looks and moves (film.h)
  std::vector<PackThing> things;
  std::vector<std::string> files; // by the names scenes call them
  bool has(const std::string& file) const;
  bool loud() const { return things.size() == 1 && (things[0].kind == 'M' || things[0].kind == 'N'); }
};
/** An asset to put in: its .ipk, and what is known about it. */
struct PackSource { std::wstring from; Pack info; };
struct PackReport { int replaced = 0, left = 0, files = 0; }; // replaced: files the game has too, which a pack may not change; left: files of other kinds

namespace pack {
constexpr const wchar_t* FILE_NAME = L"RL_Maker.ipk";
constexpr size_t MOST_FILES = 4000, MOST_BYTES = 512u << 20, MOST_THINGS = 500; // of one pack
/** Whether a pack may be called this. */
bool goodId(const std::string& id);
/** Levels name a sound of an asset by "@" and the asset's id. This is its file, or nothing if it is no such name. */
inline std::string soundFile(const std::string& name) { return name.size() > 1 && name[0] == '@' ? "world/sounds/" + name.substr(1) + ".wav" : ""; }
/** Whether this is a sound of the game's kind as tune.cpp and sounds.mjs make them, and how many channels it has. 0 if not. */
int channels(const Bytes& b);
/** Whether a pack may bring a file of this name, as scenes call it. */
bool goodFile(const std::string& name);
/** The packs that are in the archive. */
std::vector<Pack> read(const std::wstring& game);
inline size_t mostEach = 1; // an asset is one object, no bundle of them. Tests read whole mods
/** Makes the archive anew beside the old one: with what is in `add`, and without the one called `drop`. Says what went wrong, or nothing. Takes a while: not for the thread that draws. */
std::string make(const std::wstring& game, std::vector<PackSource> add, const std::string& drop, PackReport& report);
/** Puts what make() made in place of the old one. The mod must not have that open, the game may. */
std::string swap(const std::wstring& game);
/** Deletes what swap() had to leave. */
void tidy(const std::wstring& game);
/** Where the list of picture outlines of a pack is, by the name the game asks for. */
inline std::string outlines(const std::string& id) { return "rl_maker/" + id + "/atlascontainer"; }
/** Of a list of picture outlines those of the pictures in `files`. Empty if there are none, or it is damaged. */
Bytes someOutlines(const Bytes& list, const std::vector<std::string>& files);
struct Blob { std::string path; uint32_t size, packed; Archive* from; Archive::Entry at; Bytes own; };
bool write(const std::wstring& file, std::vector<Blob>& all);
}

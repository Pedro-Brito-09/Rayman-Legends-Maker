// Gets what a player made ready for the asset marketplace: the one file to drop into the form on GitHub.
#pragma once
#include <mutex>
#include <map>
#include <string>
#include "archive.h"

namespace share {
constexpr size_t MOST = 25u << 20, MOST_PICTURE = 10u << 20; // of a file, and of a picture, that GitHub takes
/** What an asset of this name is called in the marketplace. The same as shortName() in issue.mjs. */
std::string shortName(const std::string& name);
/** Makes the file in `folder` from a file or folder of the player: a picture or sound GitHub takes as it is, or else a .zip. Says what went wrong, or nothing. Takes a few seconds: not for the thread that draws. */
std::string make(const std::wstring& from, const std::string& id, const std::wstring& folder, std::wstring& file);
/** The cooked files in a folder, by the names archives have for them. */
/** Files in text form (source.h), pictures and sounds inside of world are made into cooked ones. `from`: where those came from, by the name without .ckd. */
std::string cooked(const std::wstring& folder, std::vector<std::pair<std::string, Bytes>>& out, std::map<std::string, std::wstring>* from = nullptr);
/** Whether there are cooked files of an asset in a folder: it is the one around cache or world, or inside of it. Looks at a few thousand names, no more. */
bool hasCooked(const std::wstring& folder);
/** Brings the cooked files of `folder` into a new folder in `to`, in the order the game has them. `name` is what it is called then. */
std::string bring(const std::wstring& folder, const std::wstring& to, std::wstring& name);
struct Job { std::mutex lock; bool busy = true; std::string bad; std::wstring file; };
}
class Catalog;
namespace share {
/** Puts the files of a thing of the game into a new folder in `to` as text, as the start of an object of one's own. `folder` is what it is called then. Says what went wrong, or nothing. */
std::string asText(Catalog& catalog, const std::string& ref, const std::wstring& to, std::wstring& folder);
}

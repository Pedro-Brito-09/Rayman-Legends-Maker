// Repairs what people often get wrong in an asset, as assets/tool/fix.mjs does on GitHub. Both must give the same files.
#pragma once
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "scene.h"

namespace mend {
/** The name a file should have: the one it is found under in the game, in small letters, without signs the game's own names do not have. Empty if it is not a cooked file of an asset. */
std::string goodName(const std::wstring& path);
/** The name as it was, without the folders around it, in small letters. */
std::string wasName(const std::wstring& path);
/** The same file with the new names of other files in it. `names`: old name in small letters -> new name. */
Bytes renamed(const Bytes& b, const std::map<std::string, std::string>& names, const std::set<std::string>& mine);
struct Scene { std::string name, from; Bytes data; };
/** Scenes for an asset without an object in any: one for each file that stands for an object and that no other file uses. `get` reads one of `mine`, `taken` says which names the game has. */
std::vector<Scene> scenes(SceneCodec& codec, const std::set<std::string>& mine, const std::function<bool(const std::string&, Bytes&)>& get, const std::function<bool(const std::string&)>& taken, std::vector<std::string>& failed);
}

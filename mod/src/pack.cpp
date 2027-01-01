#include "pack.h"
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <map>
#include <set>
#include "catalog.h"
#include "film.h"
#include "mend.h"

namespace {
const std::string COOKED = "cache/itf_cooked/pc/", LIST = "rl_maker/packs.json";
std::wstring beside(const std::wstring& game, const wchar_t* end) { return game + L"\\" + pack::FILE_NAME + end; }
void put(Bytes& b, uint32_t v) { for (int k = 24; k >= 0; k -= 8) b.push_back(uint8_t(v >> k)); }
void put(Bytes& b, const std::string& s) { put(b, uint32_t(s.size())); b.insert(b.end(), s.begin(), s.end()); }
Value toValue(const Pack& p) {
  Value v = Value::object({{"id", p.id}, {"name", p.name}, {"author", p.author}, {"about", p.about}, {"sha256", p.sha256}, {"own", p.own}, {"bytes", p.bytes}}); if (!p.film.empty()) v.at("film") = p.film; if (!p.moves.empty()) v.at("moves") = p.moves; if (!p.does.empty()) v.at("does") = p.does; Value &t = v.at("things") = Value::array(), &f = v.at("files") = Value::array();
  for (auto& x : p.things) t.items().push_back(Value::object({{"ref", x.ref}, {"name", x.name}, {"file", x.file}, {"kind", std::string(1, x.kind)}, {"pictures", x.pictures}, {"size", x.size}})); for (auto& x : p.files) f.items().push_back(x); return v;
}
Pack fromValue(const Value& v) {
  Pack p; p.id = v["id"].str(); p.name = v["name"].str(); p.author = v["author"].str(); p.about = v["about"].str(); p.sha256 = v["sha256"].str(); p.own = v["own"].truthy(); p.bytes = v["bytes"].num(); p.film = Strip::of(v["film"].str()).text(); p.moves = Moving::of(v["moves"].str()).text(); p.does = Deed::of(v["does"].str()).text();
  for (auto& x : v["things"].items()) { const std::string& k = x["kind"].str(); p.things.push_back({x["ref"].str(), x["name"].str(), x["file"].str(), k.empty() ? 'O' : k[0], x["pictures"].i(), x["size"].f(1)}); } for (auto& x : v["files"].items()) p.files.push_back(x.str()); return p;
}
std::vector<Pack> listOf(Archive& a) { Bytes b; Value v; std::vector<Pack> all; if (a.read(LIST, b) && Value::parse(std::string(b.begin(), b.end()), v)) for (auto& p : v["packs"].items()) all.push_back(fromValue(p)); return all; }
/** The files of the pack that a thing names itself, not counting the things inside it. */
void named(const Value& v, const std::set<std::string>& mine, std::set<std::string>& out, int depth = 0) {
  if (depth > 40) return; if (v.isArray()) { for (auto& x : v.items()) named(x, mine, out, depth + 1); return; } if (!v.isObject()) return;
  if (const Value *d = v.find("dir"), *f = v.find("file"); d && f && d->isString() && f->isString()) { const std::string p = d->str() + f->str(); if (mine.count(p)) out.insert(p); return; }
  for (auto& [k, x] : v.members()) if (k != "SCENE") named(x, mine, out, depth + 1);
}
std::string words(std::string s) { for (char& c : s) if (c == '_') c = ' '; while (!s.empty() && s.back() == ' ') s.pop_back(); s = s.substr(0, 40); if (!s.empty()) s[0] = char(toupper(uint8_t(s[0]))); return s; }
void things(const Value& scene, const std::string& at, const std::set<std::string>& mine, const Catalog& game, std::set<std::string>& seen, Pack& p, int depth) {
  auto add = [&](const Value& v, const std::string& ref, const std::string& file, char kind, int pictures, float size) {
    if (p.things.size() >= pack::MOST_THINGS || file.empty() || !(mine.count(file) || game.has(file))) return; std::set<std::string> uses; named(v, mine, uses); if (uses.empty()) return;
    std::string key = file; for (auto& u : uses) key += "|" + u; if (kind == 'S') key += "#" + std::to_string(v["AtlasIndex"].i()); if (!seen.insert(key).second) return;
    std::string name = words(v["USERFRIENDLY"].str()); if (name.empty()) name = "Object"; const std::string plain = name; for (int n = 2; std::any_of(p.things.begin(), p.things.end(), [&](auto& t) { return t.name == name; }); n++) name = plain + " " + std::to_string(n);
    p.things.push_back({ref, name, file, kind, pictures, size});
  };
  auto path = [](const Value& v) { return v["dir"].str() + v["file"].str(); }; auto sane = [](float s) { s = std::fabs(s); return s > .01f && s < 100 ? s : 1.f; };
  const auto& actors = scene["ACTORS"].items(); for (size_t k = 0; k < actors.size(); k++) {
    const Value& a = actors[k]; const std::string ref = at + std::to_string(k); add(a, ref, path(a["LUA"]), 'O', 0, sane(a["SCALE"][1].f(1)));
    if (a["SCENE"].isObject() && depth < 4) things(a["SCENE"], ref + "/", mine, game, seen, p, depth + 1);
  }
  const auto& fr = scene["FRISE"].items(); for (size_t k = 0; k < fr.size(); k++) {
    const Value &f = fr[k], &l = f["PointsList"]; const size_t n = l["LocalPoints"].size(); if (n < 2) continue; std::string file; for (auto& [key, x] : f.members()) if (x.isObject() && x["file"].str().ends_with(".fcg")) { file = path(x); break; }
    const char kind = l["Loop"].truthy() ? 'G' : n > 2 ? 'L' : 'S'; add(f, at + "f" + std::to_string(k), file, kind, kind == 'S' ? f["AtlasIndex"].i() + 1 : 0, sane(f["SCALE"][1].f(1)));
  }
}
bool load(const std::wstring& file, const char* what, Bytes& out) { Archive a; return a.open(file) && a.read(what, out); }
}

bool Pack::has(const std::string& f) const { return std::binary_search(files.begin(), files.end(), f); }
bool pack::goodId(const std::string& id) { return id.size() >= 3 && id.size() <= 32 && id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == std::string::npos && id[0] != '-'; }
bool pack::goodFile(const std::string& n) {
  if (n.size() < 8 || n.size() > 200 || n.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-./ ") != std::string::npos || n.find("..") != std::string::npos || n.find("//") != std::string::npos) return false;
  if (!(n.starts_with("world/") || n.starts_with("sound/")) || n.starts_with("world/leveleditor/") || n.starts_with("world/sounds/") || n.ends_with("/painting_deadland.isc") || n.ends_with("/dlcadventure.isc") || ((n.ends_with(".isc") || n.ends_with(".tsc")) && n.find(' ') != std::string::npos)) return false; // the server knows no scenes with a space, and two scenes are made up by Catalog::standIn
  static const char* const KINDS[] = {"tga", "png", "tpl", "wav", "isc", "tsc", "act", "anm", "skl", "pbk", "fcg", "a3d", "gmt", "msh", "m3d", "s3d", "asc", "isg", "sgs", "tfn"}; const size_t dot = n.rfind('.'); if (dot == std::string::npos) return false;
  return std::any_of(std::begin(KINDS), std::end(KINDS), [&](const char* k) { return n.compare(dot + 1, std::string::npos, k) == 0; });
}
int pack::channels(const Bytes& b) {
  auto u = [&](size_t o) { return uint32_t(b[o] | b[o + 1] << 8 | b[o + 2] << 16) | uint32_t(b[o + 3]) << 24; }; if (b.size() <= 0x4c || memcmp(&b[4], "RAKI", 4) || memcmp(&b[12], "Win pcm ", 8) || u(0x1c) != 2 || u(0x28) != 0x3c || u(0x34) != 0x4c || u(0x38) != b.size() - 0x4c || u(0x40) != 48000) return 0; const uint32_t f = u(0x3c), ch = f >> 16; return (f & 0xffff) == 1 && (ch == 1 || ch == 2) && u(0x48) == (16u << 16 | 2 * ch) && u(0x38) % (2 * ch) == 0 ? int(ch) : 0;
}
std::vector<Pack> pack::read(const std::wstring& game) { Archive a; if (!a.open(beside(game, L""))) return {}; return listOf(a); }

Bytes pack::someOutlines(const Bytes& b, const std::vector<std::string>& files) {
  std::set<uint32_t> mine; for (auto& f : files) mine.insert(stringId(f)); size_t p = 0; bool ok = true; Bytes out; uint32_t kept = 0;
  auto u = [&]() -> uint32_t { if (b.size() - p < 4) { ok = false; return 0; } p += 4; return uint32_t(b[p - 4]) << 24 | uint32_t(b[p - 3]) << 16 | uint32_t(b[p - 2]) << 8 | b[p - 1]; }; auto skip = [&](uint64_t n) { if (n > b.size() - p) ok = false; else p += size_t(n); };
  u(); const uint32_t n = u(); put(out, 0); put(out, 0); for (uint32_t i = 0; i < n && ok; i++) {
    const size_t from = p; const uint32_t key = u(); if (u() != 12) return {}; for (uint32_t k = u(); k && ok; k--) { u(); skip(8ull * u()); } for (uint32_t k = u(); k && ok; k--) { u(); skip(4); skip(u()); const uint32_t c = u(); skip(8ull * c); const uint32_t t = u(); if (ok && uint64_t(t) * 12 <= b.size() - p) for (uint32_t q = 0; q < t * 3; q++) { if (u() >= c && mine.count(key)) return {}; } else ok = false; }
    if (ok && mine.count(key)) { out.insert(out.end(), b.begin() + long(from), b.begin() + long(p)); kept++; }
  }
  if (!ok || p != b.size() || !kept) return {}; for (int k = 0; k < 4; k++) out[size_t(4 + k)] = uint8_t(kept >> (24 - 8 * k)); return out;
}

bool pack::write(const std::wstring& file, std::vector<Blob>& all) {
  std::sort(all.begin(), all.end(), [](auto& a, auto& b) { return a.path < b.path; }); Bytes t; uint64_t at = 0; for (uint32_t v : {0x50ec12bau, 5u, 0u, 0u, uint32_t(all.size()), 0u, 1u, 1u, 0u, 0x4bfc7c03u, 0u, uint32_t(all.size())}) put(t, v);
  for (auto& b : all) { put(t, 1); put(t, b.size); put(t, b.packed); put(t, 0x01da2064); put(t, 0x1c21e9fa); put(t, uint32_t(at >> 32)); put(t, uint32_t(at)); const size_t cut = b.path.rfind('/') + 1; put(t, b.path.substr(0, cut)); put(t, b.path.substr(cut)); put(t, stringId(b.path)); put(t, 2); at += b.packed ? b.packed : b.size; }
  for (int k = 0; k < 4; k++) t[size_t(12 + k)] = uint8_t(t.size() >> (24 - 8 * k));
  FILE* f = _wfopen(file.c_str(), L"wb"); if (!f) return false; bool ok = fwrite(t.data(), 1, t.size(), f) == t.size(); Bytes raw;
  for (auto& b : all) { if (!ok) break; if (b.from) ok = b.from->raw(b.at, raw); const Bytes& d = b.from ? raw : b.own; ok = ok && d.size() == (b.packed ? b.packed : b.size) && fwrite(d.data(), 1, d.size(), f) == d.size(); }
  ok &= fflush(f) == 0; ok &= fclose(f) == 0; if (!ok) DeleteFileW(file.c_str()); return ok;
}

std::string pack::make(const std::wstring& game, std::vector<PackSource> add, const std::string& drop, PackReport& report) {
  report = {}; Catalog stock; if (!stock.open(game)) return "The game's own files cannot be read"; Archive old; std::vector<Archive> in(add.size()); std::vector<Blob> all; std::vector<Pack> packs; std::map<std::string, std::pair<std::string, size_t>> taken; // taken: whose a file is, and where in `all`
  for (size_t k = 0; k < add.size(); k++) if (!in[k].open(add[k].from)) return "This is not an .ipk file of Rayman Legends for PC";
  if (old.open(beside(game, L""))) for (auto& p : listOf(old)) {
    if (p.id == drop) continue; bool replaced = false; for (size_t k = 0; k < add.size(); k++) replaced |= p.id == add[k].info.id || (p.own && !add[k].info.own && std::any_of(p.files.begin(), p.files.end(), [&](auto& f) { return in[k].entries().count(COOKED + f + ".ckd"); })); if (replaced) continue;
    bool whole = true; auto keep = [&](const std::string& path) { auto e = old.entries().find(path); if (e == old.entries().end()) return false; all.push_back({path, e->second.size, e->second.packed, &old, e->second, {}}); return true; };
    for (auto& f : p.files) { if ((!goodFile(f) && f != soundFile("@" + p.id)) || taken.count(f)) continue; taken[f] = {p.name, all.size()}; if (!keep(COOKED + f + ".ckd")) whole = false; } keep(COOKED + outlines(p.id) + ".ckd"); if (!whole) return "RL_Maker.ipk is damaged. Delete it from the game's folder and add your assets again"; packs.push_back(p);
  }
  for (size_t k = 0; k < add.size(); k++) {
    Archive& from = in[k]; Pack& info = add[k].info; if (!goodId(info.id)) return "The asset has no proper name"; if (from.entries().size() > MOST_FILES) return "It holds more than " + std::to_string(MOST_FILES) + " files";
    std::set<std::string> mine; uint64_t size = 0; Bytes outline, b, other; info.files.clear(); info.things.clear(); { Value said; Bytes t; if (from.read("pack.json", t) && t.size() < 65536 && Value::parse(std::string(t.begin(), t.end()), said)) { info.film = Strip::of(said["film"].str()).text(); info.moves = Moving::of(said["moves"].str()).text(); info.does = Deed::of(said["does"].str()).text(); } }
    for (auto& [path, e] : from.entries()) {
      if (path == "pack.json") continue; if (path == COOKED + "atlascontainer.ckd") { if (!from.read(path, outline)) return "A file in it is damaged: atlascontainer"; continue; }
      const std::string name = path.starts_with(COOKED) && path.ends_with(".ckd") ? path.substr(COOKED.size(), path.size() - COOKED.size() - 4) : ""; const bool tone = name == soundFile("@" + info.id); if (!tone && !goodFile(name)) { report.left++; continue; } if (stock.has(name)) { report.replaced++; continue; }
      if ((size += e.size) > MOST_BYTES) return "It holds more than " + std::to_string(MOST_BYTES >> 20) + " MB"; if (!from.read(path, b) || b.size() != e.size || b.empty()) return "A file in it is damaged: " + name; // the game would trust the sizes
      if (auto t = taken.find(name); t != taken.end()) { Blob& was = all[t->second.second]; if (name.ends_with(".isc") || name.ends_with(".tsc") || was.size != e.size || !was.from || !was.from->read(path, other) || other != b) return "\"" + t->second.first + "\" already has a file by the same name: " + name; } // assets of one maker may share a picture
      else { taken[name] = {info.name, all.size()}; all.push_back({path, e.size, e.packed, &from, e, {}}); }
      mine.insert(name); if (tone) { const int ch = channels(b); if (!ch) return "The sound in it is damaged"; info.things.push_back({name, info.name, name, ch == 2 ? 'M' : 'N'}); }
    }
    if (mine.empty()) return report.replaced ? "Everything in it replaces files of the game. An asset can only add new ones" : "There is nothing in it that an asset can bring"; report.files += int(mine.size()); info.files.assign(mine.begin(), mine.end()); info.bytes = double(size);
    if (Bytes o = someOutlines(outline, info.files); !o.empty()) all.push_back({COOKED + outlines(info.id) + ".ckd", uint32_t(o.size()), 0, nullptr, {}, o}); std::set<std::string> seen;
    for (auto& f : info.files) if (f.ends_with(".isc") || f.ends_with(".tsc")) { Value scene; if (from.read(COOKED + f + ".ckd", b) && stock.codec().read(b, "scene", scene)) things(scene, f + "#", mine, stock, seen, info, 0); }
    if (info.things.empty()) { // no scene, or none with an object: make one, as the check on GitHub does
      std::vector<std::string> failed; for (auto& s : mend::scenes(stock.codec(), mine, [&](const std::string& f, Bytes& d) { return from.read(COOKED + f + ".ckd", d); }, [&](const std::string& f) { return stock.has(f); }, failed)) { Value scene; if (!stock.codec().read(s.data, "scene", scene)) continue; if (auto t = taken.find(s.name); t != taken.end()) return "\"" + t->second.first + "\" already has a file by the same name: " + s.name; taken[s.name] = {info.name, all.size()}; mine.insert(s.name); info.bytes += double(s.data.size()); things(scene, s.name + "#", mine, stock, seen, info, 0); const uint32_t n = uint32_t(s.data.size()); all.push_back({COOKED + s.name + ".ckd", n, 0, nullptr, {}, std::move(s.data)}); }
      if (info.things.empty()) return "There is no object in it to place, and none can be made from its files" + (failed.empty() ? "" : ": " + failed[0]) + ". Put the object into a scene (.isc) of the asset"; info.files.assign(mine.begin(), mine.end());
    } if (info.things.size() > mostEach) return "It holds " + std::to_string(info.things.size()) + " objects. An asset is one object: make an .ipk for each"; if (mostEach == 1) info.things[0].name = info.name; packs.push_back(info);
  }
  Value list = Value::object({{"packs", Value::array()}}); for (auto& p : packs) list.at("packs").items().push_back(toValue(p)); const std::string text = list.dump(); all.push_back({LIST, uint32_t(text.size()), 0, nullptr, {}, Bytes(text.begin(), text.end())});
  if (!write(beside(game, L".new"), all)) return "Cannot write into the game's folder. Is the disk full?"; Bytes back; if (!load(beside(game, L".new"), LIST.c_str(), back) || back.size() != text.size()) { DeleteFileW(beside(game, L".new").c_str()); return "Cannot write into the game's folder. Is the disk full?"; } return "";
}
std::string pack::swap(const std::wstring& game) {
  const std::wstring to = beside(game, L""), fresh = beside(game, L".new"), old = beside(game, L".old"); if (GetFileAttributesW(fresh.c_str()) == INVALID_FILE_ATTRIBUTES) return "The new archive is gone";
  std::wstring aside = old; for (int k = 2; !DeleteFileW(aside.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND && k < 50; k++) aside = old + std::to_wstring(k); const bool had = GetFileAttributesW(to.c_str()) != INVALID_FILE_ATTRIBUTES;
  if (had && !MoveFileExW(to.c_str(), aside.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(fresh.c_str()); return "RL_Maker.ipk is in use. Restart the game and try again"; } if (!MoveFileExW(fresh.c_str(), to.c_str(), 0)) { if (had) MoveFileExW(aside.c_str(), to.c_str(), 0); DeleteFileW(fresh.c_str()); return "Cannot write into the game's folder"; }
  tidy(game); return "";
}
void pack::tidy(const std::wstring& game) { WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW(beside(game, L".old*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return; do DeleteFileW((game + L"\\" + d.cFileName).c_str()); while (FindNextFileW(h, &d)); FindClose(h); }

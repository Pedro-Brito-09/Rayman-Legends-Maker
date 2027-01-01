#include "share.h"
#include <windows.h>
#include <algorithm>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include "catalog.h"
#include "mend.h"
#include "picture.h"
#include "scene.h"
#include "tune.h"

extern "C" const char layoutText[], layoutTextEnd[];
namespace {
constexpr const wchar_t* DULL[] = {L"world", L"sound", L"cache", L"itf_cooked", L"pc", L"data"};
bool ends(const std::wstring& s, const wchar_t* e) { const size_t n = wcslen(e); return s.size() > n && !_wcsicmp(s.c_str() + s.size() - n, e); }
std::string utf8(const std::wstring& s) { std::string r(size_t(WideCharToMultiByte(CP_UTF8, 0, s.c_str(), int(s.size()), nullptr, 0, nullptr, nullptr)), 0); WideCharToMultiByte(CP_UTF8, 0, s.c_str(), int(s.size()), r.data(), int(r.size()), nullptr, nullptr); return r; }
/** What a file is called like, ".tpl" for example, if it is one with a text form. */
std::string textForm(const std::wstring& n) { const size_t k = n.rfind(L'.'); if (k == n.npos || n.size() - k != 4) return ""; std::string e; for (size_t i = k; i < n.size(); i++) e += n[i] < 128 ? char(tolower(int(n[i]))) : '?'; return SceneCodec::hasText(e) ? e : ""; }
struct Part { std::wstring file, name; double size; Bytes own{}; };
bool isFolder(const std::wstring& f) { const DWORD a = GetFileAttributesW(f.c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
double sizeOf(const std::wstring& f) { WIN32_FILE_ATTRIBUTE_DATA d; return GetFileAttributesExW(f.c_str(), GetFileExInfoStandard, &d) ? double(d.nFileSizeHigh) * 4294967296. + d.nFileSizeLow : -1; }
void gather(const std::wstring& folder, const std::wstring& name, std::vector<Part>& out, int deep = 0) {
  WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((folder + L"\\*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return;
  do { const std::wstring n = d.cFileName; if (n[0] == L'.' || (d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue; if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (deep < 20) gather(folder + L"\\" + n, name + n + L"/", out, deep + 1); } else if (out.size() <= 4000 && (ends(n, L".ckd") || ends(n, L".ipk") || !textForm(n).empty() || picture::image(n) || tune::audio(n))) out.push_back({folder + L"\\" + n, name + n, double(d.nFileSizeHigh) * 4294967296. + d.nFileSizeLow, {}}); } while (FindNextFileW(h, &d)); FindClose(h);
}
bool read(const std::wstring& file, Bytes& b) { FILE* f = _wfopen(file.c_str(), L"rb"); if (!f) return false; fseek(f, 0, SEEK_END); const long n = ftell(f); fseek(f, 0, SEEK_SET); b.resize(size_t(std::max(0l, n))); const bool ok = n >= 0 && fread(b.data(), 1, b.size(), f) == b.size(); fclose(f); return ok; }
bool save(const std::wstring& file, const Bytes& b) { FILE* f = _wfopen(file.c_str(), L"wb"); if (!f) return false; bool ok = fwrite(b.data(), 1, b.size(), f) == b.size(); ok &= fclose(f) == 0; return ok; }
uint32_t sum(const Bytes& b) { static const auto TABLE = [] { std::vector<uint32_t> t(256); for (uint32_t k = 0; k < 256; k++) { uint32_t c = k; for (int j = 0; j < 8; j++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; t[k] = c; } return t; }(); uint32_t c = ~0u; for (uint8_t x : b) c = TABLE[(c ^ x) & 255] ^ (c >> 8); return ~c; }
/** A .zip that holds the files as they are. */
std::string zip(const std::vector<Part>& all, Bytes& out) {
  Bytes dir; out.clear(); auto put = [](Bytes& b, uint32_t v, int n) { for (int k = 0; k < n; k++) b.push_back(uint8_t(v >> (8 * k))); };
  for (auto& p : all) {
    Bytes b = p.own; if (b.empty() && !read(p.file, b)) return "\"" + utf8(p.name) + "\" cannot be read. Is it open in another program?"; const std::string n = utf8(p.name); const uint32_t at = uint32_t(out.size()), crc = sum(b);
    auto head = [&](Bytes& o) { put(o, 20, 2); put(o, 0x800, 2); put(o, 0, 2); put(o, 0, 2); put(o, 0x21, 2); put(o, crc, 4); put(o, uint32_t(b.size()), 4); put(o, uint32_t(b.size()), 4); put(o, uint32_t(n.size()), 2); put(o, 0, 2); }; // 0x800: names are UTF-8. 0x21: 1 January 1980
    put(out, 0x04034b50, 4); head(out); out.insert(out.end(), n.begin(), n.end()); out.insert(out.end(), b.begin(), b.end()); put(dir, 0x02014b50, 4); put(dir, 20, 2); head(dir); put(dir, 0, 2); put(dir, 0, 2); put(dir, 0, 2); put(dir, 0, 4); put(dir, at, 4); dir.insert(dir.end(), n.begin(), n.end());
  }
  const uint32_t at = uint32_t(out.size()); out.insert(out.end(), dir.begin(), dir.end()); put(out, 0x06054b50, 4); put(out, 0, 4); put(out, uint32_t(all.size()), 2); put(out, uint32_t(all.size()), 2); put(out, uint32_t(dir.size()), 4); put(out, at, 4); put(out, 0, 2); return "";
}
}

std::string share::shortName(const std::string& name) {
  std::string r; for (char c : name) { if (c == '\'') continue; c = char(tolower(uint8_t(c))); if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) r += c; else if (r.empty() || r.back() != '-') r += '-'; }
  r = r.substr(0, 32); while (!r.empty() && r[0] == '-') r.erase(0, 1); while (!r.empty() && r.back() == '-') r.pop_back(); return r;
}
namespace {
/** The name of a file inside an asset. The folder may be one inside of world. */
std::pair<std::string, std::string> placed(const std::wstring& folder, const std::wstring& name) {
  std::wstring own = folder.substr(folder.rfind(L'\\') + 1) + L"/" + name; std::replace(own.begin(), own.end(), L'\\', L'/'); if (ends(own, L"/atlascontainer.ckd")) return {"atlascontainer", "atlascontainer"}; if (const std::string n = mend::goodName(own); !n.empty()) return {n, mend::wasName(own)};
  std::wstring low = folder + L"\\"; CharLowerBuffW(low.data(), DWORD(low.size())); size_t at = low.npos; for (const wchar_t* w : {L"\\world\\", L"\\sound\\"}) if (const size_t k = low.rfind(w); k != low.npos && (at == low.npos || k > at)) at = k; if (at == low.npos) return {}; const std::wstring all = (folder + L"\\").substr(at + 1) + name; return {mend::goodName(all), mend::wasName(all)};
}
}
std::string share::cooked(const std::wstring& folder, std::vector<std::pair<std::string, Bytes>>& out, std::map<std::string, std::wstring>* from) {
  std::vector<Part> all; gather(folder, L"", all); double size = 0; std::map<std::string, Bytes> mine; std::map<std::string, std::string> names; std::set<std::string> set; bool odd = false; Bytes outline; std::unique_ptr<SceneCodec> codec; std::map<std::string, std::string> seen; std::set<std::string> made; std::vector<std::string> shots;
  for (auto& p : all) { // what is not cooked yet goes first: it is newer than the cooked file next to it
    const std::string form = textForm(p.name); const bool shot = form.empty() && picture::image(p.name), loud = form.empty() && !shot && tune::audio(p.name); if (form.empty() && !shot && !loud) continue; auto [n, was] = placed(folder, p.name + L".ckd"); if (n.empty()) continue; if ((size += p.size) > 512. * 1048576) return "The folder is larger than 512 MB";
    const std::string called = "\"" + utf8(p.name) + "\""; if (loud) { n.replace(n.rfind('.'), n.npos, ".wav"); was.replace(was.rfind('.'), was.npos, ".wav"); } if (auto i = seen.find(n); i != seen.end()) return called + " and \"" + i->second + "\" are the same file for the game. Take one of them out"; seen[n] = utf8(p.name); Bytes b; std::string bad;
    if (shot) bad = picture::texture(p.file, b); else if (loud) bad = tune::convert(p.file, b); else { Bytes t; if (!read(p.file, t)) bad = "it cannot be read"; else { if (!codec) codec = std::make_unique<SceneCodec>(std::string(layoutText, layoutTextEnd - 1)); if (t.size() > 4 && !t[0] && !t[1] && !t[2] && t[3] == 1) b = std::move(t); /* cooked, only without .ckd */ else if (!codec->cook(std::string(t.begin(), t.end()), form, b)) bad = codec->error(); } }
    if (!bad.empty()) return called + ": " + bad; if (was != n) names[was] = n; odd |= was != n; set.insert(n); mine[n] = std::move(b); made.insert(n); if (shot) shots.push_back(n); if (from) (*from)[n] = p.file;
  }
  for (auto& n : shots) if (!n.ends_with(".tga")) { // files call their pictures .tga, whatever somebody saved them as
    const std::string tga = n.substr(0, n.rfind('.')) + ".tga", file = tga.substr(tga.rfind('/') + 1); auto has = [&](const Bytes& b, const std::string& t) { return std::search(b.begin(), b.end(), t.begin(), t.end(), [](uint8_t x, char y) { return tolower(x) == uint8_t(y); }) != b.end(); }; bool as = false; for (auto& [o, b] : mine) as |= !o.ends_with(".tga") && !o.ends_with(".png") && !o.ends_with(".wav") && has(b, file);
    if (!as) for (auto& p : all) { Bytes b; if (as || !ends(p.name, L".ckd") || ends(p.name, L".tga.ckd") || ends(p.name, L".png.ckd") || ends(p.name, L".wav.ckd") || !read(p.file, b)) continue; as = has(b, file); }
    if (!as) continue; if (mine.count(tga)) return "\"" + seen[n] + "\" and \"" + seen[tga] + "\" are the same file for the game. Take one of them out"; mine[tga] = std::move(mine[n]); mine.erase(n); set.erase(n); set.insert(tga); made.erase(n); made.insert(tga); if (from) { (*from)[tga] = (*from)[n]; from->erase(n); } }
  for (auto& p : all) {
    if (!ends(p.name, L".ckd")) continue; const auto [n, was] = placed(folder, p.name); if (n.empty()) continue; if ((size += p.size) > 512. * 1048576) return "The folder is larger than 512 MB"; Bytes b; if (!read(p.file, b)) return "\"" + utf8(p.name) + "\" cannot be read"; if (n == "atlascontainer") { outline = std::move(b); continue; } if (made.count(n)) { if (was != n) names[was] = n; continue; }
    if (auto i = mine.find(n); i != mine.end()) { if (i->second == b) continue; return "Two files in the folder are both called " + n; } if (was != n) names[was] = n; odd |= was != n || utf8(p.name).find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ") != std::string::npos; set.insert(n); mine[n] = std::move(b);
  }
  if (mine.empty()) return "There are no files of an asset in this folder, like .tpl or .tpl.ckd. They belong into world\\ and the name of your asset"; const std::string ROOT = "cache/itf_cooked/pc/"; if (!outline.empty()) out.push_back({ROOT + "atlascontainer.ckd", std::move(outline)});
  for (auto& [n, b] : mine) { const bool raw = n.ends_with(".tga") || n.ends_with(".png") || n.ends_with(".wav"); out.push_back({ROOT + n + ".ckd", odd && !raw ? mend::renamed(b, names, set) : std::move(b)}); } return "";
}
bool share::hasCooked(const std::wstring& folder) {
  int left = 4000; auto dull = [](const std::wstring& n) { return std::any_of(std::begin(DULL), std::end(DULL), [&](const wchar_t* d) { return !_wcsicmp(n.c_str(), d); }); }; auto world = [](const std::wstring& n) { return !_wcsicmp(n.c_str(), L"world") || !_wcsicmp(n.c_str(), L"sound"); };
  std::function<bool(const std::wstring&, int, bool)> look = [&](const std::wstring& in, int deep, bool inside) {
    WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((folder + L"\\" + in + L"*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return false; std::vector<std::wstring> more; bool is = false;
    do { const std::wstring n = d.cFileName; if (n[0] == L'.' || (d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue; if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) more.push_back(n); else if (ends(n, L".ckd") || !textForm(n).empty()) { const std::string g = placed(folder, in + n + (ends(n, L".ckd") ? L"" : L".ckd")).first; is = !g.empty() && g != "atlascontainer"; } } while (!is && --left > 0 && FindNextFileW(h, &d)); FindClose(h);
    for (auto& n : more) { if (is || left <= 0 || deep > 12) break; if (inside || dull(n)) is = look(in + n + L"\\", deep + 1, inside || world(n)); } return is; }; // not in a folder that only has the folder of an asset somewhere in it, like Downloads
  std::wstring low = folder + L"\\"; CharLowerBuffW(low.data(), DWORD(low.size())); return look(L"", 0, low.find(L"\\world\\") != low.npos || low.find(L"\\sound\\") != low.npos);
}
std::string share::bring(const std::wstring& folder, const std::wstring& to, std::wstring& name) {
  if (folder.size() > to.size() + 1 && folder[to.size()] == L'\\' && !_wcsnicmp(folder.c_str(), to.c_str(), to.size())) { name = folder.substr(to.size() + 1); name = name.substr(0, name.find(L'\\')); return ""; } // it is there already
  std::vector<std::pair<std::string, Bytes>> parts; std::map<std::string, std::wstring> texts; if (const std::string bad = cooked(folder, parts, &texts); !bad.empty()) return bad; const std::string full = "Cannot write into the game's folder. Is the disk full?"; std::wstring from = folder, low = folder + L"\\"; CharLowerBuffW(low.data(), DWORD(low.size())); // named after the first folder that says something, above world
  size_t up = low.npos; for (const wchar_t* w : {L"\\world\\", L"\\sound\\"}) if (const size_t k = low.rfind(w); k != low.npos && (up == low.npos || k > up)) up = k; if (up != low.npos && up > 3) from.resize(up);
  for (;;) { while (!from.empty() && from.back() == L'\\') from.pop_back(); const size_t cut = from.rfind(L'\\'); name = cut == from.npos ? L"" : from.substr(cut + 1); if (cut == from.npos || !std::any_of(std::begin(DULL), std::end(DULL), [&](const wchar_t* d) { return !_wcsicmp(name.c_str(), d); })) break; from.resize(cut); } if (name.empty()) name = L"Asset";
  const std::wstring base = name; for (int k = 2; GetFileAttributesW((to + L"\\" + name).c_str()) != INVALID_FILE_ATTRIBUTES; k++) { // the same again is not brought twice
    std::vector<std::pair<std::string, Bytes>> there; if (cooked(to + L"\\" + name, there).empty() && there == parts) return ""; if (k > 99) return "There are too many folders of this name"; name = base + L" " + std::to_wstring(k); }
  const std::wstring part = to + L"\\.new folder"; std::error_code e; std::filesystem::remove_all(part, e); for (auto& [c, b] : parts) { std::string n = c; const auto own = c.size() > 24 ? texts.find(c.substr(20, c.size() - 24)) : texts.end(); if (own != texts.end()) { /* stays as it was, so that it can still be changed */ n = own->first; const size_t end = own->second.rfind(L'.'); n.resize(n.rfind('.')); for (size_t k = end; k < own->second.size(); k++) n += char(towlower(own->second[k])); if (!read(own->second, b)) { std::filesystem::remove_all(part, e); return "\"" + n + "\" cannot be read"; } } const std::filesystem::path f = std::filesystem::path(part) / n; std::filesystem::create_directories(f.parent_path(), e); if (!save(f.wstring(), b)) { std::filesystem::remove_all(part, e); return full; } }
  if (!MoveFileW(part.c_str(), (to + L"\\" + name).c_str())) { std::filesystem::remove_all(part, e); return full; } return "";
}
std::string share::make(const std::wstring& from, const std::string& id, const std::wstring& folder, std::wstring& file) {
  std::vector<Part> all; bool texts = false; if (isFolder(from)) { gather(from, L"", all); for (auto& p : all) if (!textForm(p.name).empty() && !placed(from, p.name + L".ckd").first.empty()) texts = true; std::erase_if(all, [](auto& p) { return !textForm(p.name).empty(); });
    if (texts) { std::vector<std::pair<std::string, Bytes>> parts; if (const std::string bad = cooked(from, parts); !bad.empty()) return bad; std::erase_if(all, [&](auto& p) { return ends(p.name, L".ckd") || !placed(from, p.name + L".ckd").first.empty(); }); for (auto& p : all) p.name = from.substr(from.rfind(L'\\') + 1) + L"/" + p.name; for (auto& [n, b] : parts) { const double size = double(b.size()); all.push_back({L"", std::wstring(n.begin(), n.end()), size, std::move(b)}); } }
    else if (std::any_of(all.begin(), all.end(), [](auto& p) { return ends(p.name, L".ckd"); })) for (auto& p : all) p.name = from.substr(from.rfind(L'\\') + 1) + L"/" + p.name; } else all.push_back({from, from.substr(from.rfind(L'\\') + 1), sizeOf(from), {}}); // the folder itself may be the one called world
  if (all.empty()) return "There is nothing in this folder an asset can be made of: pictures (.png), sounds (.mp3, .wav), files of the game (.tpl, .tpl.ckd) or .ipk files"; if (all.size() > 4000) return "There are more than 4000 files in this folder"; double size = 0; for (auto& p : all) { if (p.size < 0) return "The file is no longer there"; size += p.size; }
  CreateDirectoryW(folder.c_str(), nullptr); const std::wstring to = folder + L"\\" + std::wstring(id.begin(), id.end()); const std::string full = "Cannot write into the game's folder. Is the disk full?"; for (const wchar_t* e : {L".png", L".mp3", L".wav", L".zip"}) DeleteFileW((to + e).c_str());
  if (all.size() == 1 && all[0].own.empty()) {
    const std::wstring& f = all[0].file; for (const wchar_t* e : {L".png", L".mp3", L".wav"}) if (ends(f, e) && size <= double(*(e + 1) == L'p' ? MOST_PICTURE : MOST)) { file = to + e; return CopyFileW(f.c_str(), file.c_str(), FALSE) && SetFileAttributesW(file.c_str(), FILE_ATTRIBUTE_NORMAL) ? "" : full; }
    if (size > double(MOST - 1000) && tune::audio(f)) { file = to + L".mp3"; if (const std::string bad = tune::shrink(f, file); !bad.empty()) return bad; if (const double n = sizeOf(file); n <= 0 || n > double(MOST)) return "GitHub takes files up to 25 MB, and this one is larger. Save it as .mp3"; return ""; }
    if (picture::image(f) && size > double(MOST - 1000)) return "GitHub takes files up to 25 MB, and this picture is larger. 2048 x 2048 is enough: larger ones are made smaller anyway";
  }
  const std::string large = "GitHub takes files up to 25 MB, and this would be " + std::to_string(int(size / 1048576) + 1) + " MB. Share it in several parts"; if (size > double(MOST)) return large;
  Bytes z; if (const std::string bad = zip(all, z); !bad.empty()) return bad; if (z.size() > MOST) return large; file = to + L".zip"; return save(file, z) ? "" : full;
}
std::string share::asText(Catalog& c, const std::string& ref, const std::wstring& to, std::wstring& folder) {
  const Entry* e = c.find(ref); const size_t dot = e ? e->file.rfind('.') : std::string::npos; if (dot == std::string::npos || textForm(std::wstring(e->file.begin(), e->file.end())).empty()) return "This object has no files of its own"; const std::string form = e->file.substr(dot); Bytes b; if (!c.read(e->file, b)) return "The game's files cannot be read"; const std::string text = c.codec().text(b, form); if (text.empty()) return "The mod cannot read the files of this object yet";
  if (Value v; form == ".fcg" && c.codec().readTemplate(b, v) && v["actor"]["textureConfigs"].items().empty()) return "This one has no pictures, so there is nothing to change in it";
  std::string id; for (char x : shortName(e->title())) id += x == '-' ? '_' : x; if (id.empty()) id = "object"; folder = L"My " + std::wstring(id.begin(), id.end()); const std::wstring base = folder; for (int k = 2; isFolder(to + L"\\" + folder); k++) folder = base + L" " + std::to_wstring(k); if (folder != base) id += "_" + std::string(folder.begin() + long(base.size()) + 1, folder.end()); // two copies are two objects
  const std::string at = "world/my_objects/" + id + "/", main = at + id + form; const std::string head = "-- " + e->title() + ", from " + e->file + "\n-- Change what you like, then press Add on the page Assets, On this PC. Files next to this one are found as \"" + at + "...\".\n-- A picture of your own: put a .png here and write its name where the game's picture is, with .tga at the end.\n";
  std::vector<std::pair<std::string, std::string>> files{{main, head + text}}; if (const Value* v = form == ".tpl" ? c.example(ref) : nullptr; v && (*v)["$class"].str() == "97ca628b") { Value a = *v; a.at("LUA") = Value::object({{"dir", at}, {"file", id + form}}); Bytes d; if (c.codec().write(a, "actor", d)) if (const std::string t = c.codec().text(d, ".act"); !t.empty()) files.push_back({at + id + ".act", "-- How " + e->title() + " is placed in a level, and what is different for each one of them.\n" + t}); }
  std::error_code bad; for (auto& [n, t] : files) { const std::filesystem::path f = std::filesystem::path(to + L"\\" + folder) / n; std::filesystem::create_directories(f.parent_path(), bad); std::string crlf; for (char x : t) { if (x == '\n') crlf += '\r'; crlf += x; } if (!save(f.wstring(), Bytes(crlf.begin(), crlf.end()))) { std::filesystem::remove_all(to + L"\\" + folder, bad); return "Cannot write into the game's folder. Is the disk full?"; } } return "";
}

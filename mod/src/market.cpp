#include "market.h"
#include "picture.h"
#include <windows.h>
#include <algorithm>
#include <thread>
#include "release.h"
#include "share.h"
#include "tune.h"
#include "value.h"

namespace {
const std::string INDEX = "https://raw.githubusercontent.com/Pedro-Brito-09/Rayman-Legends-Maker/main/assets/index.json", FILES = "https://github.com/Pedro-Brito-09/Rayman-Legends-Maker/releases/download/assets/";
constexpr size_t MOST = 256u << 20;
int bring(const std::string& url, size_t most, Bytes& out, const std::function<void(size_t)>& came = {}) {
#if defined(EDITOR_TEST) || defined(PANELS) // a pretend GitHub: the folder LevelEditor\market
  if (GetFileAttributesW(L"LevelEditor\\market") != INVALID_FILE_ATTRIBUTES) { std::string n = url.substr(url.rfind('/') + 1); FILE* f = _wfopen((L"LevelEditor\\market\\" + std::wstring(n.begin(), n.end())).c_str(), L"rb"); if (!f) return 404; fseek(f, 0, SEEK_END); out.resize(std::min(most, size_t(ftell(f)))); fseek(f, 0, SEEK_SET); fread(out.data(), 1, out.size(), f); fclose(f); if (came) came(out.size()); return 200; }
#endif
  return release::fetch(url, most, out, came);
}
const char* const OFFLINE = "GitHub cannot be reached. Check your internet connection";
/** Only what the game's font can write. */
std::string plain(const std::string& s, size_t most) { std::string r; for (char c : s) if (c >= 32 && c < 127) r += c; return r.substr(0, most); }
}

bool Market::parse(const std::string& text, std::vector<Offer>& out) {
  Value v; if (!Value::parse(text, v) || !v["packs"].isArray()) return false;
  for (const char* list : {"packs", "sounds"}) for (auto& p : v[list].items()) { // sounds are apart, as version 2.0.0 does not know them
    Offer o; o.id = p["id"].str(); o.name = plain(p["name"].str(), 40); o.author = plain(p["author"].str(), 40); o.about = plain(p["about"].str(), 200); o.sha256 = p["sha256"].str(); o.url = p["url"].str(); o.picture = p["picture"].str(); o.version = std::max(1, p["version"].i(1)); o.scene = p["scene"].str(); const std::string& kind = p["kind"].str(); if (kind.size() == 1) o.kind = kind[0]; if (*list == 's' && o.scene != pack::soundFile("@" + o.id)) continue; o.size = p["size"].num();
    if (!o.picture.starts_with(FILES)) o.picture.clear(); if (pack::goodId(o.id) && !o.id.starts_with("my-") && !o.name.empty() && o.url.starts_with(FILES) && o.sha256.size() == 64 && o.size > 0 && o.size <= double(MOST) && out.size() < 5000) out.push_back(std::move(o));
  }
  return true;
}
void Market::look(unsigned long long age) {
  { std::lock_guard<std::mutex> hold(s_->lock); if (s_->looking || (s_->known && GetTickCount64() - s_->when < age)) return; s_->looking = true; s_->bad.clear(); }
  std::thread([s = s_] {
    Bytes b; const int status = bring(INDEX, 8u << 20, b); std::vector<Offer> all; std::string bad = !status ? OFFLINE : status == 404 ? "" : status != 200 ? "GitHub answered with error " + std::to_string(status) : parse(std::string(b.begin(), b.end()), all) ? "" : "The list of assets makes no sense";
    std::lock_guard<std::mutex> hold(s->lock); s->looking = false; s->bad = bad; if (bad.empty()) { s->offers = std::move(all); s->known = true; s->when = GetTickCount64(); }
  }).detach();
}
bool Market::begin(const std::vector<std::string>& doing) { std::lock_guard<std::mutex> hold(s_->lock); if (s_->working || s_->made) return false; s_->working = true; s_->part = 0; s_->doing = doing; s_->failed.clear(); s_->report = {}; return true; }
static void end(Market::State& s, const std::string& bad, const PackReport& r) { std::lock_guard<std::mutex> hold(s.lock); s.working = false; s.failed = bad; s.made = bad.empty(); s.report = r; }
void Market::get(const std::vector<Offer>& all) {
  std::vector<std::string> ids; for (auto& o : all) ids.push_back(o.id); if (all.empty() || !begin(ids)) return;
  std::thread([s = s_, all, game = game_] {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); PackReport r; std::vector<PackSource> add; double total = 0, before = 0; for (auto& o : all) total += o.size; std::string bad;
    for (size_t k = 0; k < all.size() && bad.empty(); k++) {
      const Offer& o = all[k]; Bytes b; const int status = bring(o.url, size_t(o.size), b, [&](size_t n) { std::lock_guard<std::mutex> hold(s->lock); s->part = std::min(1.f, float((before + double(n)) / total)); }); before += o.size;
      if (status != 200) { bad = !status ? OFFLINE : "GitHub answered with error " + std::to_string(status); break; } if (b.size() != size_t(o.size) || release::sha256(b) != o.sha256) { bad = "The download of \"" + o.name + "\" was damaged. Try again"; break; }
      const std::wstring file = game + L"\\LevelEditor\\asset" + std::to_wstring(k) + L".tmp"; Pack p; p.id = o.id; p.name = o.name; p.author = o.author; p.about = o.about; p.sha256 = o.sha256; add.push_back({file, p});
      FILE* f = _wfopen(file.c_str(), L"wb"); bool ok = f && fwrite(b.data(), 1, b.size(), f) == b.size(); if (f) ok &= fclose(f) == 0; if (!ok) bad = "Cannot write into the game's folder. Is the disk full?";
    }
    if (bad.empty()) bad = pack::make(game, add, "", r); for (auto& a : add) DeleteFileW(a.from.c_str()); end(*s, bad, r);
  }).detach();
}
void Market::add(const std::wstring& file, const std::string& id, const std::string& name, char kind, const std::string& hitbox, const Strip& film, const Moving& moves, const Deed& does, const Edge& edge) {
  if (!begin({id})) return; std::thread([s = s_, file, id, name, kind, hitbox, film, moves, does, edge, game = game_] {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); PackReport r; Pack p; p.id = id; p.name = name; p.own = true; const DWORD is = GetFileAttributesW(file.c_str()); const bool dir = is != INVALID_FILE_ATTRIBUTES && (is & FILE_ATTRIBUTE_DIRECTORY); if (!dir && !tune::audio(file) && !picture::image(file)) { const std::string bad = pack::make(game, {{file, p}}, "", r); end(*s, bad, r); return; }
    Bytes b; std::vector<pack::Blob> all; const bool seen = dir || picture::image(file); std::vector<std::pair<std::string, Bytes>> parts; std::string bad = dir ? share::cooked(file, parts) : picture::image(file) ? picture::convert(file, id, all, kind, hitbox, film, moves.kind || does.kind, edge) : tune::convert(file, b); const std::wstring to = game + L"\\LevelEditor\\own.tmp"; if (bad.empty()) { for (auto& [path, data] : parts) { const uint32_t n = uint32_t(data.size()); all.push_back({path, n, 0, nullptr, {}, std::move(data)}); } if (!seen) all.push_back({"cache/itf_cooked/pc/" + pack::soundFile("@" + id) + ".ckd", uint32_t(b.size()), 0, nullptr, {}, std::move(b)}); if (picture::image(file) && (film.on() || moves.kind || does.kind)) { const std::string t = Value::object({{"id", id}, {"name", name}, {"film", film.text()}, {"moves", moves.text()}, {"does", does.text()}}).dump(); all.push_back({"pack.json", uint32_t(t.size()), 0, nullptr, {}, Bytes(t.begin(), t.end())}); } if (!pack::write(to, all)) bad = "Cannot write into the game's folder. Is the disk full?"; } if (bad.empty()) bad = pack::make(game, {{to, p}}, "", r); DeleteFileW(to.c_str()); end(*s, bad, r); }).detach();
}
void Market::drop(const std::string& id) { if (!begin({id})) return; std::thread([s = s_, id, game = game_] { PackReport r; const std::string bad = pack::make(game, {}, id, r); end(*s, bad, r); }).detach(); }
std::string plainLetters(const std::wstring& t) { std::string s(t.size() * 2 + 1, 0); s.resize(size_t(std::max(0, WideCharToMultiByte(20127, 0, t.c_str(), int(t.size()), s.data(), int(s.size()), nullptr, nullptr)))); return s; }
std::string plainName(const std::wstring& w) { std::string s(w.size() * 3, 0); s.resize(size_t(std::max(0, WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr)))); return s; }
std::wstring wideName(const std::string& s) { std::wstring w(s.size(), 0); w.resize(size_t(std::max(0, MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), w.data(), int(w.size()))))); return w; }
void Market::picture(const std::string& url) { std::thread([s = s_, url] { Bytes b; if (url.starts_with("file:")) { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); b = picture::thumb(wideName(url.substr(5))); } else if (bring(url, 1u << 20, b) != 200) b.clear(); std::lock_guard<std::mutex> hold(s->lock); s->pictures.push_back({url, std::string(b.begin(), b.end())}); }).detach(); }
std::vector<std::wstring> Market::mine() const { std::vector<std::wstring> all; WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((folder() + L"\\*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return all; do { const std::wstring n = d.cFileName; if (all.size() < 200 && n[0] != L'.' && ((d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || tune::audio(n) || picture::image(n) || (n.size() > 4 && !_wcsicmp(n.c_str() + n.size() - 4, L".ipk")))) all.push_back(n); } while (FindNextFileW(h, &d)); FindClose(h); std::sort(all.begin(), all.end()); return all; }
bool Market::isFolder(const std::wstring& name) const { const DWORD a = GetFileAttributesW((folder() + L"\\" + name).c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
std::string Market::ownId(const std::wstring& file) { std::string id = "my-"; for (wchar_t c : file.substr(0, file.rfind(L'.'))) { c = wchar_t(towlower(c)); id += (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ? char(c) : '-'; } return id.substr(0, 32); }

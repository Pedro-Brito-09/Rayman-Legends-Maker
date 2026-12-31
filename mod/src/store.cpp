#include "store.h"
#include <windows.h>
#include <shellapi.h>
#include <algorithm>

Store::Store(const std::wstring& game) : folder_(game + L"\\LevelEditor\\levels\\"), own_(game + L"\\LevelEditor\\"), presets_(own_ + L"presets\\") { CreateDirectoryW(own_.c_str(), nullptr); CreateDirectoryW(folder_.c_str(), nullptr); }

bool Store::read(const std::wstring& file, std::string& text) {
  FILE* f = _wfopen(file.c_str(), L"rb"); if (!f) return false;
  text.clear(); char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f)) && text.size() < (9u << 20)) text.append(b, n);
  fclose(f); return true;
}
bool Store::write(const std::wstring& file, const std::string& text) {
  std::wstring fresh = file + L".new"; FILE* f = _wfopen(fresh.c_str(), L"wb"); if (!f) return false;
  bool ok = fwrite(text.data(), 1, text.size(), f) == text.size(); ok &= fclose(f) == 0;
  return ok && MoveFileExW(fresh.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
/** What a list says about a level, from the beginning of its file: its objects come last. */
static void glance(Store::Entry& e) {
  FILE* f = _wfopen(e.file.c_str(), L"rb"); if (!f) return; char b[6000]; std::string t(b, fread(b, 1, sizeof b, f)); fclose(f); if (size_t end = t.find("\"items\":"); end != t.npos) t.resize(end);
  auto get = [&](const char* key) { size_t at = t.find(std::string("\"") + key + "\":"); if (at == t.npos || (at && t[at - 1] == '\\')) return std::string(); at = t.find('"', at + strlen(key) + 3); const size_t end = at == t.npos ? at : t.find('"', at + 1); return end == t.npos || end - at > 41 ? std::string() : t.substr(at + 1, end - at - 1); };
  e.hub = get("hub"); e.under = get("under"); e.online = get("online"); if (e.hub.size() != 8) e.hub.clear(); if (e.under.size() != 8 || !e.hub.empty()) e.under.clear();
}
std::vector<Store::Entry> Store::list(bool presets) const {
  const std::wstring& folder = presets ? presets_ : folder_; std::vector<Entry> out; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((folder + L"*.json").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return out;
  do { std::wstring n = f.cFileName; std::string name; for (wchar_t c : n.substr(0, n.size() - 5)) name += c < 127 ? char(c) : '?'; out.push_back({folder + n, name, uint64_t(f.ftLastWriteTime.dwHighDateTime) << 32 | f.ftLastWriteTime.dwLowDateTime, {}, {}, {}}); if (!presets) glance(out.back()); } while (FindNextFileW(h, &f));
  FindClose(h); std::sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.time > b.time; }); return out;
}
bool Store::open(const std::wstring& file, Level& out, std::string& error) const { std::string t; if (!read(file, t)) { error = "the file cannot be opened"; return false; } return out.load(t, error); }
bool Store::save(const Level& l, std::wstring& file, bool preset, bool aside) const {
  if (file.empty()) {
    const std::wstring& folder = preset ? presets_ : folder_; CreateDirectoryW(folder.c_str(), nullptr);
    std::wstring base; for (char c : l.name) base += isalnum(uint8_t(c)) || c == ' ' || c == '-' || c == '_' ? wchar_t(c) : L'_';
    while (!base.empty() && base.back() == L' ') base.pop_back(); if (base.empty()) base = L"level";
    file = folder + base + L".json"; for (int n = 2; GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES; n++) file = folder + base + L" " + std::to_wstring(n) + L".json";
  }
  std::string t = l.save(); if (!preset && aside) keepOlder(file, t); return write(file, t);
}
static std::wstring stem(const std::wstring& file) { size_t a = file.find_last_of(L'\\') + 1, b = file.rfind(L".json"); return file.substr(a, b > a && b != std::wstring::npos ? b - a : std::wstring::npos); }
static uint64_t written(const std::wstring& file) { WIN32_FILE_ATTRIBUTE_DATA d; return GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &d) ? uint64_t(d.ftLastWriteTime.dwHighDateTime) << 32 | d.ftLastWriteTime.dwLowDateTime : 0; }
std::vector<Store::Entry> Store::older(const std::wstring& file) const {
  std::vector<Entry> v; if (file.empty()) return v; for (int n = 1; n <= 8; n++) { std::wstring f = own_ + L"older\\" + stem(file) + L"~" + std::to_wstring(n) + L".json"; if (uint64_t t = written(f)) v.push_back({f, "", t, {}, {}, {}}); }
  std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.time > b.time; }); return v;
}
void Store::keepOlder(const std::wstring& file, const std::string& fresh) const {
  std::string was; if (!read(file, was) || was == fresh) return; auto v = older(file); constexpr uint64_t MINUTE = 600000000ull; uint64_t time = written(file);
  if (!v.empty() && time < v[0].time + 2 * MINUTE) return; // saving again and again should not push out what is truly older
  CreateDirectoryW((own_ + L"older").c_str(), nullptr); std::wstring to; for (int n = 1; n <= 8 && to.empty(); n++) { std::wstring f = own_ + L"older\\" + stem(file) + L"~" + std::to_wstring(n) + L".json"; if (!written(f)) to = f; } if (to.empty()) to = v.back().file;
  CopyFileW(file.c_str(), to.c_str(), FALSE); // keeps its time
}
void Store::autosave(const Level& l) const { write(own_ + L"autosave.json", l.save()); }
bool Store::hasAutosave() const { return GetFileAttributesW((own_ + L"autosave.json").c_str()) != INVALID_FILE_ATTRIBUTES; }
bool Store::openAutosave(Level& out) const { std::string t, e; return read(own_ + L"autosave.json", t) && out.load(t, e); }
void Store::clearAutosave() const { DeleteFileW((own_ + L"autosave.json").c_str()); }
bool Store::remove(const std::wstring& file) const {
  std::wstring twice = file + L'\0'; SHFILEOPSTRUCTW op{}; op.wFunc = FO_DELETE; op.pFrom = twice.c_str(); op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
  return SHFileOperationW(&op) == 0;
}
Value Store::settings(bool keep) const {
  const std::wstring file = own_ + L"settings.json"; std::string t; Value v; bool got = false; if (keep) known_ = false;
  for (int k = 0; k < 20; k++, ::Sleep(25)) { // another program may hold it for a moment
    if (!read(file, t)) { const DWORD e = GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES ? GetLastError() : 0; if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) continue; known_ |= keep; return Value(); } got = true;
    if (Value::parse(t, v)) { known_ |= keep; return v; }
  }
  if (keep && got && CopyFileW(file.c_str(), (own_ + L"settings.broken.json").c_str(), FALSE)) known_ = true; // nothing to be read from it: begin anew, but keep it
  return Value();
}
/** Never over settings that were not read, or the player's account and times would be gone. */
void Store::saveSettings(const Value& v) const { if (known_) write(own_ + L"settings.json", v.dump(true)); }

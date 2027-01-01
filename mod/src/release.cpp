#include "release.h"
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
#include <algorithm>
#include <cstring>
#include "value.h"

namespace {
#ifdef RELEASE_TEST // a pretend GitHub on this PC
const std::string HOME = getenv("RELEASE_TEST_AT") ? getenv("RELEASE_TEST_AT") : "http://127.0.0.1:47123", LATEST = HOME + "/latest", FILES = HOME + "/download/";
#else
const std::string LATEST = "https://api.github.com/repos/Pedro-Brito-09/Rayman-Legends-Maker/releases/latest", FILES = "https://github.com/Pedro-Brito-09/Rayman-Legends-Maker/releases/download/";
#endif
constexpr size_t MOST = 64u << 20;
constexpr const char* OFFLINE = "GitHub cannot be reached. Check your internet connection";
struct Handle { HINTERNET h; ~Handle() { if (h) WinHttpCloseHandle(h); } operator HINTERNET() const { return h; } };
}
/** The status, or 0 without an answer. WinHTTP follows redirects, but never from https to http. */
int release::fetch(const std::string& url, size_t most, Bytes& out, const std::function<void(size_t)>& came) {
  std::wstring u(url.begin(), url.end()), host(256, 0), path(2048, 0); URL_COMPONENTS c{}; c.dwStructSize = sizeof c; c.lpszHostName = host.data(); c.dwHostNameLength = 256; c.lpszUrlPath = path.data(); c.dwUrlPathLength = 2048;
  if (!WinHttpCrackUrl(u.c_str(), 0, 0, &c)) return 0;
  Handle s{WinHttpOpen(L"RaymanLevelEditor/1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0)}; if (!s) return 0; WinHttpSetTimeouts(s, 8000, 8000, 15000, 30000);
  Handle o{WinHttpConnect(s, host.c_str(), c.nPort, 0)}; if (!o) return 0;
  Handle r{WinHttpOpenRequest(o, L"GET", path.c_str(), nullptr, nullptr, nullptr, c.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)}; if (!r) return 0;
  if (!WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) || !WinHttpReceiveResponse(r, nullptr)) return 0;
  DWORD status = 0, n = sizeof status; if (!WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &n, nullptr)) return 0;
  Bytes b(65536); for (;;) { if (!WinHttpReadData(r, b.data(), DWORD(b.size()), &n)) return 0; if (!n) break; if (out.size() + n > most) return 0; out.insert(out.end(), b.begin(), b.begin() + n); if (came) came(out.size()); }
  return int(status);
}
std::string release::sha256(const Bytes& b) {
  uint8_t h[32]; BCRYPT_ALG_HANDLE a = nullptr; if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0)) return "";
  const bool ok = !BCryptHash(a, nullptr, 0, const_cast<PUCHAR>(b.data()), ULONG(b.size()), h, 32); BCryptCloseAlgorithmProvider(a, 0); std::string s; if (ok) for (uint8_t x : h) { s += "0123456789abcdef"[x >> 4]; s += "0123456789abcdef"[x & 15]; } return s;
}
namespace {
uint32_t number(const Bytes& b, size_t at, int size) { uint32_t v = 0; for (int k = 0; k < size; k++) v |= at + size_t(k) < b.size() ? uint32_t(b[at + size_t(k)]) << 8 * k : 0; return v; }
/** One file out of a zip, found through the list at its end. */
bool unzip(const Bytes& z, const std::string& name, Bytes& out) {
  if (z.size() < 22) return false; size_t end = z.size() - 22; while (number(z, end, 4) != 0x06054b50) if (!end-- || z.size() - end > 70000) return false;
  size_t at = number(z, end + 16, 4); for (uint32_t left = number(z, end + 10, 2); left; left--) {
    if (at + 46 > z.size() || number(z, at, 4) != 0x02014b50) return false; const uint32_t how = number(z, at + 10, 2), packed = number(z, at + 20, 4), size = number(z, at + 24, 4), n = number(z, at + 28, 2); size_t from = number(z, at + 42, 4);
    if (at + 46 + n > z.size()) return false; const bool it = name == std::string(z.begin() + long(at) + 46, z.begin() + long(at) + 46 + long(n)); at += 46 + n + number(z, at + 30, 2) + number(z, at + 32, 2); if (!it) continue;
    if (size > MOST || from > z.size() || z.size() - from < 30 || number(z, from, 4) != 0x04034b50) return false; from += 30 + number(z, from + 26, 2) + number(z, from + 28, 2); if (from > z.size() || packed > z.size() - from) return false;
    if (how == 8) return inflate(z.data() + from, packed, size, out); if (how || packed != size) return false; out.assign(z.begin() + long(from), z.begin() + long(from + size)); return true;
  }
  return false;
}
bool load(const std::wstring& file, Bytes& out) {
  FILE* f = _wfopen(file.c_str(), L"rb"); if (!f) return false; fseek(f, 0, SEEK_END); const long n = ftell(f); fseek(f, 0, SEEK_SET); out.resize(n > 0 && size_t(n) <= MOST ? size_t(n) : 0);
  const bool ok = !out.empty() && fread(out.data(), 1, out.size(), f) == out.size(); fclose(f); return ok;
}
bool has(const Bytes& b, const void* what, size_t n) { auto w = static_cast<const uint8_t*>(what); return std::search(b.begin(), b.end(), w, w + n) != b.end(); }
/** What the mod writes first into its log says which version it is. */
std::string versionOf(const Bytes& b) { static const char SAID[] = "level editor "; auto at = b.begin(); while ((at = std::search(at, b.end(), SAID, SAID + sizeof SAID - 1)) != b.end()) { at += sizeof SAID - 1; std::string v; while (at != b.end() && v.size() < 20 && ((*at >= '0' && *at <= '9') || *at == '.')) v += char(*at++); if (!v.empty()) return v; } return ""; }
std::wstring spare(const std::wstring& game, const wchar_t* name) { return game + L"\\LevelEditor\\" + name; }
}

bool release::newer(const std::string& a, const std::string& b) {
  const char *p = a.c_str(), *q = b.c_str(); while (*p || *q) { char *pe, *qe; const long x = strtol(p, &pe, 10), y = strtol(q, &qe, 10); if (x != y) return x > y; if (pe == p && qe == q) return false; p = *pe == '.' ? pe + 1 : pe; q = *qe == '.' ? qe + 1 : qe; } return false;
}
bool release::ours(const Bytes& d) {
  const uint32_t pe = number(d, 0x3c, 4); if (d.size() < 1024 || d[0] != 'M' || d[1] != 'Z' || number(d, pe, 4) != 0x4550 || number(d, pe + 4, 2) != 0x14c) return false; // a 32-bit program, as the game is
  return has(d, L"LevelEditor", 24); // with the zero at its end
}
std::string release::newest(Found& f) {
  Bytes b; const int status = fetch(LATEST, 1u << 20, b); if (!status) return OFFLINE; if (status == 403 || status == 429) return "GitHub was asked too often from here. Try again in an hour"; if (status != 200) return "GitHub answered with error " + std::to_string(status);
  Value v; if (!Value::parse(std::string(b.begin(), b.end()), v)) return "GitHub's answer makes no sense";
  f = {}; const std::string& tag = v["tag_name"].str(); f.version = tag.substr(!tag.empty() && tag[0] == 'v'); if (f.version.empty() || f.version.size() > 20 || f.version.find_first_not_of("0123456789.") != std::string::npos) return "The newest release has no version number";
  for (auto& a : v["assets"].items()) if (a["name"].str() == "rayman-legends-level-editor-" + f.version + ".zip") { f.url = a["browser_download_url"].str(); f.sha256 = a["digest"].str(); f.size = size_t(std::max(0., a["size"].num())); }
  if (!f.url.starts_with(FILES) || !f.sha256.starts_with("sha256:") || !f.size || f.size > MOST) return "The newest release has no download of the mod"; f.sha256.erase(0, 7); return "";
}
std::string release::get(const Found& f, Bytes& dll, const std::function<void(float)>& progress) {
  Bytes z; const int status = fetch(f.url, MOST, z, [&](size_t n) { if (progress) progress(std::min(1.f, float(n) / float(f.size))); }); if (!status) return OFFLINE; if (status != 200) return "GitHub answered with error " + std::to_string(status);
  if (z.size() != f.size || sha256(z) != f.sha256) return "The download was damaged. Try again";
  if (!unzip(z, "dinput8.dll", dll) || !ours(dll) || versionOf(dll) != f.version) return "The download does not hold the mod"; return ""; // with another version inside, the mod would update itself for ever
}
std::string release::installed(const std::wstring& game) { Bytes b; if (!load(game + L"\\dinput8.dll", b)) return GetFileAttributesW((game + L"\\dinput8.dll").c_str()) == INVALID_FILE_ATTRIBUTES ? "" : "?"; if (!ours(b)) return "?"; std::string v = versionOf(b); return v.empty() ? "0" : v; }
std::string release::put(const std::wstring& game, const Bytes& dll) {
  const std::wstring to = game + L"\\dinput8.dll", fresh = spare(game, L"dinput8.new"), old = spare(game, L"dinput8.old"); if (installed(game) == "?") return "Another mod uses dinput8.dll. The two cannot be used together";
  CreateDirectoryW((game + L"\\LevelEditor").c_str(), nullptr); FILE* f = _wfopen(fresh.c_str(), L"wb"); if (!f) return "Cannot write into the game's folder"; bool ok = fwrite(dll.data(), 1, dll.size(), f) == dll.size(); ok &= fflush(f) == 0; ok &= fclose(f) == 0;
  Bytes back; if (!ok || !load(fresh, back) || back != dll) { DeleteFileW(fresh.c_str()); return "Cannot write into the game's folder. Is the disk full, or did your antivirus step in?"; }
  std::wstring aside = old; for (int k = 2; !DeleteFileW(aside.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND && k < 9; k++) aside = old + std::to_wstring(k); // a running game may still use that one
  const bool had = GetFileAttributesW(to.c_str()) != INVALID_FILE_ATTRIBUTES; if (had && !MoveFileExW(to.c_str(), aside.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(fresh.c_str()); return "Cannot replace the old version. Close the game and try again"; }
  if (!MoveFileExW(fresh.c_str(), to.c_str(), 0)) { if (had) MoveFileExW(aside.c_str(), to.c_str(), 0); DeleteFileW(fresh.c_str()); return "Cannot write into the game's folder"; }
  tidy(game); return "";
}
void release::tidy(const std::wstring& game) { WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW(spare(game, L"dinput8.old*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return; do DeleteFileW(spare(game, d.cFileName).c_str()); while (FindNextFileW(h, &d)); FindClose(h); }

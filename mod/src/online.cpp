#include "online.h"
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <mutex>
#include <thread>
#include <vector>

namespace {
struct Handle { HINTERNET h; ~Handle() { if (h) WinHttpCloseHandle(h); } operator HINTERNET() const { return h; } };
std::wstring wide(const std::string& s) { return {s.begin(), s.end()}; }
/** Returns the status, or 0 if the server cannot be reached. */
int request(const std::string& url, const std::string& method, const std::string& who, const std::string& body, bool picture, bool slow, std::string& out) {
  std::wstring u = wide(url), host(256, 0), path(2048, 0); URL_COMPONENTS c{}; c.dwStructSize = sizeof c; c.lpszHostName = host.data(); c.dwHostNameLength = 256; c.lpszUrlPath = path.data(); c.dwUrlPathLength = 2048;
  if (!WinHttpCrackUrl(u.c_str(), 0, 0, &c)) return 0;
  Handle s{WinHttpOpen(L"RaymanLevelEditor/1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0)}; if (!s) return 0;
  WinHttpSetTimeouts(s, 5000, 5000, slow ? 120000 : 15000, slow ? 180000 : 30000);
  Handle o{WinHttpConnect(s, host.c_str(), c.nPort, 0)}; if (!o) return 0;
  Handle r{WinHttpOpenRequest(o, wide(method).c_str(), path.c_str(), nullptr, nullptr, nullptr, c.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)}; if (!r) return 0;
  std::wstring head = std::wstring(L"Content-Type: ") + (!picture ? L"application/json" : body.starts_with("RG") ? L"application/octet-stream" : L"image/jpeg") + L"\r\n" + wide(who);
  if (!WinHttpSendRequest(r, head.c_str(), DWORD(-1), const_cast<char*>(body.data()), DWORD(body.size()), DWORD(body.size()), 0) || !WinHttpReceiveResponse(r, nullptr)) return 0;
  DWORD status = 0, n = sizeof status; if (!WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &n, nullptr)) return 0;
  std::vector<char> b(65536); while (WinHttpReadData(r, b.data(), DWORD(b.size()), &n) && n) { out.append(b.data(), n); if (out.size() > (9u << 20)) return 0; }
  return int(status);
}
}

struct Online::Box { std::mutex lock; struct Answer { int status; std::string text; Done done; bool picture; std::string token; }; std::vector<Answer> ready; };
Online::Online() : box_(std::make_shared<Box>()) {}

void Online::ask(const std::string& method, const std::string& path, const std::string& body, Done done, bool picture) {
  waiting_++; bool login = path == "/login"; std::string who = login && !ticket.empty() ? "X-Ticket: " + ticket : !token_.empty() && !login ? "Authorization: Bearer " + token_ : "X-Editor-Id: " + me_;
  bool slow = body.size() > 100000 || (method == "GET" && path.rfind("/levels/", 0) == 0 && path.find('/', 8) == path.npos); // the server packs or unpacks a whole level, which can take a while
  std::thread([box = box_, slow, method, url = server_ + path, who, token = login ? "" : token_, body, picture, done = std::move(done)]() mutable {
    std::string text; int status = request(url, method, who, body, picture, slow, text);
    std::lock_guard<std::mutex> hold(box->lock); box->ready.push_back({status, std::move(text), std::move(done), picture, token});
  }).detach();
}
void Online::poll() {
  std::vector<Box::Answer> now; { std::lock_guard<std::mutex> hold(box_->lock); now.swap(box_->ready); }
  for (auto& a : now) {
    waiting_--; Value v; if (a.picture && a.status == 200 && (a.text.starts_with("\xff\xd8") || a.text.starts_with("RG"))) { a.done(200, v, a.text); continue; } bool good = Value::parse(a.text, v) && v.isObject();
    if (!good || (a.status != 200 && v["error"].str().empty())) { v = Value::object({{"error", a.status ? "That is not a level server" : "The level server cannot be reached"}}); if (a.status == 200) a.status = 502; }
    if (a.status == 401 && !a.token.empty() && a.token == token_) { token_.clear(); if (refused) refused(); }
    a.done(a.status, v, a.text);
  }
}
std::string Online::lock(const std::string& s) {
  DATA_BLOB in{DWORD(s.size()), reinterpret_cast<BYTE*>(const_cast<char*>(s.data()))}, out{}; std::string hex; if (!CryptProtectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return hex;
  for (DWORD k = 0; k < out.cbData; k++) { hex += "0123456789abcdef"[out.pbData[k] >> 4]; hex += "0123456789abcdef"[out.pbData[k] & 15]; } LocalFree(out.pbData); return hex;
}
std::string Online::unlock(const std::string& s) {
  if (s.empty() || s.size() % 2 || s.size() > 8192 || s.find_first_not_of("0123456789abcdef") != std::string::npos) return "";
  std::vector<BYTE> b; for (size_t k = 0; k < s.size(); k += 2) b.push_back(BYTE(std::stoi(s.substr(k, 2), nullptr, 16)));
  DATA_BLOB in{DWORD(b.size()), b.data()}, out{}; if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return "";
  std::string t(reinterpret_cast<char*>(out.pbData), out.cbData); LocalFree(out.pbData); return t.find_first_not_of("0123456789abcdef.") == std::string::npos ? t : "";
}
std::string Online::newId() { uint8_t b[16]; BCryptGenRandom(nullptr, b, 16, BCRYPT_USE_SYSTEM_PREFERRED_RNG); std::string s; for (uint8_t x : b) { s += "0123456789abcdef"[x >> 4]; s += "0123456789abcdef"[x & 15]; } return s; }
std::string Online::escape(const std::string& s) { std::string o; for (char c : s) if (isalnum(uint8_t(c))) o += c; else { char b[4]; snprintf(b, 4, "%%%02X", uint8_t(c)); o += b; } return o; }
